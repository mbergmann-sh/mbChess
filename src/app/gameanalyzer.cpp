// SPDX-License-Identifier: GPL-3.0-or-later
#include "gameanalyzer.h"

#include "analysiscomment.h"
#include "mobile.h"
#include "notationwidget.h"
#include "tablebases.h"

#include <chesscore/notation.h>
#include <syzygy/syzygytb.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSpinBox>
#include <QTextBrowser>
#include <QUrl>
#include <QThread>
#include <QVBoxLayout>

#include <cmath>

using namespace mbc;
using namespace mbc::engine;

namespace {

constexpr int NagGood = 1;         // !
constexpr int NagInaccuracy = 6;   // ?!
constexpr int NagMistake = 2;      // ?
constexpr int NagBlunder = 4;      // ??

bool isErrorNag(int n)
{
    return n == NagInaccuracy || n == NagMistake || n == NagBlunder;
}

// centipawns from White's view, mate as +-10000 (for the average loss)
int centipawns(const Evaluation &e)
{
    if (!e.valid)
        return 0;
    if (e.mate)
        return e.value >= 0 ? 10000 : -10000;
    return e.value;
}

double winPercent(double chances)
{
    return 50.0 + 50.0 * chances;
}

} // namespace

// ---------------------------------------------------------------------------

GameAnalysisSettings GameAnalysisSettings::load()
{
    QSettings s;
    GameAnalysisSettings g;
    g.enginePath = s.value(QStringLiteral("gameAnalysis/engine")).toString();
    g.msPerMove = qBound(200, s.value(QStringLiteral("gameAnalysis/msPerMove"), 1000).toInt(), 60000);
    g.threads = qMax(1, s.value(QStringLiteral("gameAnalysis/threads"), qMax(1, QThread::idealThreadCount() - 1)).toInt());
    g.white = s.value(QStringLiteral("gameAnalysis/white"), true).toBool();
    g.black = s.value(QStringLiteral("gameAnalysis/black"), true).toBool();
    g.variations = s.value(QStringLiteral("gameAnalysis/variations"), true).toBool();
    g.replaceMarks = s.value(QStringLiteral("gameAnalysis/replace"), true).toBool();
    g.explain = s.value(QStringLiteral("gameAnalysis/explain"), true).toBool();
    g.goodMoves = s.value(QStringLiteral("gameAnalysis/goodMoves"), true).toBool();
    return g;
}

void GameAnalysisSettings::save() const
{
    QSettings s;
    s.setValue(QStringLiteral("gameAnalysis/engine"), enginePath);
    s.setValue(QStringLiteral("gameAnalysis/msPerMove"), msPerMove);
    s.setValue(QStringLiteral("gameAnalysis/threads"), threads);
    s.setValue(QStringLiteral("gameAnalysis/white"), white);
    s.setValue(QStringLiteral("gameAnalysis/black"), black);
    s.setValue(QStringLiteral("gameAnalysis/variations"), variations);
    s.setValue(QStringLiteral("gameAnalysis/replace"), replaceMarks);
    s.setValue(QStringLiteral("gameAnalysis/explain"), explain);
    s.setValue(QStringLiteral("gameAnalysis/goodMoves"), goodMoves);
}

// ---------------------------------------------------------------------------

GameAnalyzer::GameAnalyzer(QObject *parent)
    : QObject(parent)
{
}

GameAnalyzer::~GameAnalyzer()
{
    if (m_engine) {
        m_engine->disconnect(this);
        m_engine->quit();
    }
}

double GameAnalyzer::chances(const Evaluation &e)
{
    if (!e.valid)
        return 0;
    if (e.mate)
        return e.value >= 0 ? 1.0 : -1.0;
    const double cp = qBound(-1000, e.value, 1000);
    return 2.0 / (1.0 + std::exp(-0.00368208 * cp)) - 1.0;
}

void GameAnalyzer::start(const Game &game, const GameAnalysisSettings &settings)
{
    cancel();
    m_settings = settings;
    m_entry = enginemanager::entry(settings.enginePath);
    m_start = game.startPosition();
    m_moves.clear();
    m_nodes.clear();
    m_positions.clear();
    m_nodes << Game::RootNode;
    m_positions << m_start;
    for (const Game::NodeId id : game.mainLine()) {
        if (id == Game::RootNode)
            continue;
        m_moves << toUci(game.nodeMove(id));
        m_nodes << id;
        m_positions << game.nodePosition(id);
    }
    m_results = QVector<PositionResult>(m_positions.size());
    m_index = -1;
    m_running = true;
    m_ready = false;
    if (!m_entry.isValid()) {
        m_running = false;
        emit errorOccurred(tr("The analysis engine was not found."));
        return;
    }
    m_engine = new UciEngine(this);
    connect(m_engine, &UciEngine::optionsKnown, this, &GameAnalyzer::onOptionsKnown);
    connect(m_engine, &UciEngine::ready, this, &GameAnalyzer::onReady);
    connect(m_engine, &UciEngine::infoReceived, this, &GameAnalyzer::onInfo);
    connect(m_engine, &UciEngine::bestMove, this, [this](const QString &move, const QString &) { onBestMove(move); });
    connect(m_engine, &UciEngine::errorOccurred, this, [this](const QString &message) {
        finish(true);
        emit errorOccurred(message);
    });
    m_engine->start(m_entry.path, m_entry.arguments, m_entry.protocol);
}

void GameAnalyzer::cancel()
{
    if (m_running)
        finish(true);
}

void GameAnalyzer::onOptionsKnown()
{
    UciEngine *e = m_engine;
    if (!e)
        return;
    for (auto it = m_entry.options.cbegin(); it != m_entry.options.cend(); ++it)
        if (e->hasOption(it.key()) && !enginemanager::isManagedOption(it.key()))
            e->setOption(it.key(), it.value());
    auto set = [e](const char *name, const QString &value) {
        if (e->hasOption(QLatin1String(name)))
            e->setOption(QLatin1String(name), value);
    };
    set("Threads", QString::number(m_settings.threads));
    set("Cores", QString::number(m_settings.threads));
    set("Hash", QString::number(m_settings.hashMb));
    // the second line shows whether the best move was the only good one ("!")
    set("MultiPV", m_settings.goodMoves ? QStringLiteral("2") : QStringLiteral("1"));
    set("UCI_AnalyseMode", QStringLiteral("true"));
    set("UCI_LimitStrength", QStringLiteral("false"));
    set("OwnBook", QStringLiteral("false"));
    set("Ponder", QStringLiteral("false"));
    if (e->hasOption(QStringLiteral("Skill Level"))) {
        const EngineOption o = e->option(QStringLiteral("Skill Level"));
        e->setOption(QStringLiteral("Skill Level"), o.max.isEmpty() ? QStringLiteral("20") : o.max);
    }
    if (m_start.isChess960() && e->hasOption(QStringLiteral("UCI_Chess960")))
        e->setOption(QStringLiteral("UCI_Chess960"), QStringLiteral("true"));
    tablebases::applyToEngine(e, tablebases::activePath());
}

void GameAnalyzer::onReady()
{
    if (m_ready || !m_running)
        return;
    m_ready = true;
    m_engine->newGame();
    next();
}

void GameAnalyzer::next()
{
    if (!m_running)
        return;
    ++m_index;
    // game end positions and positions in the tables need no engine
    while (m_index < m_positions.size()) {
        const Position &pos = m_positions.at(m_index);
        PositionResult &r = m_results[m_index];
        int wdl = 0;
        if (syzygy::probeWdl(pos, &wdl))
            r.tbWdl = wdl;
        if (pos.legalMoves().empty()) {
            r.done = true;
            r.chances = pos.inCheck() ? (pos.sideToMove() == White ? -1.0 : 1.0) : 0.0;
            ++m_index;
            continue;
        }
        break;
    }
    if (m_index >= m_positions.size()) {
        finish(false);
        return;
    }
    emit progress(m_index, m_positions.size(), m_nodes.at(m_index));
    m_haveInfo = false;
    m_lastInfo = SearchInfo();
    m_haveInfo2 = false;
    m_lastInfo2 = SearchInfo();
    GoParameters p;
    p.moveTime = m_settings.msPerMove;
    const QString startFen = m_start.toFen() == QLatin1String(Position::StartFen) ? QString() : m_start.toFen();
    m_engine->go(startFen, m_moves.mid(0, m_index), p);
}

void GameAnalyzer::onInfo(const SearchInfo &info)
{
    if (!m_running || !info.hasScore || info.pv.isEmpty() || info.lowerBound || info.upperBound)
        return;
    if (info.multiPv == 1) {
        m_lastInfo = info;
        m_haveInfo = true;
    } else if (info.multiPv == 2) {
        m_lastInfo2 = info;
        m_haveInfo2 = true;
    }
}

void GameAnalyzer::onBestMove(const QString &move)
{
    if (!m_running || m_index < 0 || m_index >= m_positions.size())
        return;
    const Position &pos = m_positions.at(m_index);
    PositionResult &r = m_results[m_index];
    r.done = true;
    if (m_haveInfo) {
        const int sign = pos.sideToMove() == White ? 1 : -1;
        r.eval.valid = true;
        r.eval.mate = m_lastInfo.isMate;
        r.eval.value = m_lastInfo.score * sign;
        r.eval.depth = m_lastInfo.depth;
        r.pv = m_lastInfo.pv;
        // the second line only counts if it is about as deep as the first
        if (m_haveInfo2 && m_lastInfo2.depth + 2 >= m_lastInfo.depth) {
            r.eval2.valid = true;
            r.eval2.mate = m_lastInfo2.isMate;
            r.eval2.value = m_lastInfo2.score * sign;
            r.eval2.depth = m_lastInfo2.depth;
            r.pv2 = m_lastInfo2.pv;
        }
    }
    if (!move.isEmpty() && (r.pv.isEmpty() || r.pv.constFirst() != move))
        r.pv = QStringList{ move };
    // the tables are exact: a won/lost/drawn position gets that score
    if (r.tbWdl != 99) {
        const int whiteWdl = pos.sideToMove() == White ? r.tbWdl : -r.tbWdl;
        if (whiteWdl == 0 || qAbs(whiteWdl) == 1) {
            if (!r.eval.valid || r.eval.mate || qAbs(r.eval.value) > 150) {
                r.eval.valid = true;
                r.eval.mate = false;
                r.eval.value = 0;
            }
        }
    }
    r.chances = chances(r.eval);
    next();
}

void GameAnalyzer::finish(bool cancelled)
{
    if (!m_running)
        return;
    m_running = false;
    if (m_engine) {
        m_engine->disconnect(this);
        m_engine->quit();
        m_engine->deleteLater();
        m_engine = nullptr;
    }
    emit finished(cancelled);
}

namespace {

int pieceValue(int type)
{
    static const int values[5] = { 1, 3, 3, 5, 9 };
    return values[type];
}

// Pieces (without kings) of both sides
struct Material
{
    int count[2][5] = {};
    int value(Color c) const
    {
        int sum = 0;
        for (int t = 0; t < 5; ++t)
            sum += count[c][t] * pieceValue(t);
        return sum;
    }
    int balance(Color c) const { return value(c) - value(c == White ? Black : White); }
};

Material materialOf(const Position &pos)
{
    Material m;
    for (int c = 0; c < 2; ++c)
        for (int t = 0; t < 5; ++t)
            m.count[c][t] = popCount(pos.pieces(Color(c), PieceType(t)));
    return m;
}

// Follows an engine line for at most maxPlies half moves and gives the material at the
// last position where no capture is pending (an exchange in progress is not a loss).
struct LineEnd
{
    Material material;
    int plies = 0;
};

LineEnd followLine(Position p, const QStringList &pv, int maxPlies)
{
    // the quiet positions along the line
    QVector<LineEnd> quiet;
    LineEnd e;
    e.material = materialOf(p);
    quiet << e;
    const int n = qMin(int(pv.size()), maxPlies);
    for (int i = 0; i < n; ++i) {
        const Move m = parseUci(p, pv.at(i));
        if (m.isNull())
            break;
        p.makeMove(m);
        bool pending = false;
        if (i + 1 < pv.size()) {
            const Move next = parseUci(p, pv.at(i + 1));
            pending = !next.isNull() && p.isCapture(next);
        }
        if (!pending) {
            e.material = materialOf(p);
            e.plies = i + 1;
            quiet << e;
        }
    }
    // the shortest part of the line that already ends with the final material
    const int balance = quiet.constLast().material.balance(White);
    for (const LineEnd &q : std::as_const(quiet))
        if (q.material.balance(White) == balance)
            return q;
    return quiet.constLast();
}

// "17.Sxe5 dxe5 18.Lxf7+" or "17...Sxe5 18.d4"
QString lineSan(Position p, const QStringList &pv, int maxPlies, const QString &letters)
{
    QStringList out;
    const int n = qMin(int(pv.size()), maxPlies);
    for (int i = 0; i < n; ++i) {
        const Move m = parseUci(p, pv.at(i));
        if (m.isNull())
            break;
        QString number;
        if (p.sideToMove() == White)
            number = QString::number(p.fullmoveNumber()) + QLatin1Char('.');
        else if (i == 0)
            number = QString::number(p.fullmoveNumber()) + QStringLiteral("...");
        out << number + localizeSan(toSan(p, m), letters);
        p.makeMove(m);
    }
    return out.join(QLatin1Char(' '));
}

QString sideName(Color c)
{
    return c == White ? GameAnalyzer::tr("White") : GameAnalyzer::tr("Black");
}

// What side lost against the opponent between the two positions ("the queen", "a pawn")
QString materialText(const Material &from, const Material &to, Color side)
{
    const Color opp = side == White ? Black : White;
    int d[5];
    for (int t = 0; t < 5; ++t)
        d[t] = (from.count[side][t] - from.count[opp][t]) - (to.count[side][t] - to.count[opp][t]);
    const int minors = d[Knight] + d[Bishop];
    if (d[Queen] >= 1)
        return GameAnalyzer::tr("the queen");
    if (d[Rook] >= 1 && minors <= -1)
        return GameAnalyzer::tr("the exchange");
    if (d[Rook] >= 2)
        return GameAnalyzer::tr("both rooks");
    if (d[Rook] >= 1)
        return GameAnalyzer::tr("a rook");
    if (minors >= 2)
        return GameAnalyzer::tr("two pieces");
    if (minors >= 1) {
        if (d[Knight] >= 1 && d[Bishop] <= 0)
            return GameAnalyzer::tr("a knight");
        if (d[Bishop] >= 1 && d[Knight] <= 0)
            return GameAnalyzer::tr("a bishop");
        return GameAnalyzer::tr("a piece");
    }
    if (d[Pawn] >= 1)
        return GameAnalyzer::tr("%n pawn(s)", nullptr, d[Pawn]);
    return GameAnalyzer::tr("material");
}

// "clear advantage for White" (score from White's view)
QString positionText(const Evaluation &e)
{
    if (e.mate)
        return GameAnalyzer::tr("mate in %n for %1", nullptr, qAbs(e.value)).arg(sideName(e.value >= 0 ? White : Black));
    const int v = qAbs(e.value);
    const QString side = sideName(e.value >= 0 ? White : Black);
    if (v <= 30)
        return GameAnalyzer::tr("equal");
    if (v <= 90)
        return GameAnalyzer::tr("slight advantage for %1").arg(side);
    if (v <= 200)
        return GameAnalyzer::tr("clear advantage for %1").arg(side);
    return GameAnalyzer::tr("winning for %1").arg(side);
}

// NAG for the position at the end of a variation: = (10), += (14), +/- (16), +- (18)
int assessmentNag(const Evaluation &e)
{
    if (!e.valid)
        return 0;
    const bool white = e.value >= 0;
    if (e.mate)
        return white ? 18 : 19;
    const int v = qAbs(e.value);
    if (v <= 30)
        return 10;
    if (v <= 90)
        return white ? 14 : 15;
    if (v <= 200)
        return white ? 16 : 17;
    return white ? 18 : 19;
}

QString squareArrow(QChar color, Move m)
{
    return color + squareName(m.from()) + squareName(m.to());
}

QString nagText(int nag)
{
    switch (nag) {
    case NagGood: return QStringLiteral("!");
    case NagInaccuracy: return QStringLiteral("?!");
    case NagMistake: return QStringLiteral("?");
    case NagBlunder: return QStringLiteral("??");
    default: break;
    }
    return QString();
}

} // namespace

QString GameAnalyzer::explainError(const Position &pos, Move played, const PositionResult &before,
                                   const PositionResult &after, int nag, const QString &verdict,
                                   const QString &letters, QString *arrows) const
{
    const Color mover = pos.sideToMove();
    const Color opp = mover == White ? Black : White;
    const int sign = mover == White ? 1 : -1;
    const Position posAfter = pos.after(played);
    QStringList parts;
    parts << (nag == NagBlunder ? tr("Blunder:") : (nag == NagMistake ? tr("Mistake:") : tr("Inaccuracy:")));
    if (!verdict.isEmpty())
        parts << verdict;

    const Move bestMove = before.pv.isEmpty() ? Move::null() : parseUci(pos, before.pv.constFirst());
    const QString bestSan = bestMove.isNull() ? QString() : lineSan(pos, before.pv, 1, letters);

    if (m_settings.explain) {
        bool explained = false;
        if (after.eval.valid && after.eval.mate && after.eval.value * sign < 0) {
            // the opponent mates now
            const int n = qAbs(after.eval.value);
            const QString line = lineSan(posAfter, after.pv, 2 * n - 1, letters);
            parts << (line.isEmpty() ? tr("This allows mate in %n.", nullptr, n)
                                     : tr("This allows mate in %n: %1.", nullptr, n).arg(line));
            explained = true;
        } else if (before.eval.valid && before.eval.mate && before.eval.value * sign > 0
                   && !(after.eval.valid && after.eval.mate && after.eval.value * sign > 0)) {
            const int n = before.eval.value * sign;
            parts << tr("Misses mate in %n: %1.", nullptr, n).arg(lineSan(pos, before.pv, 2 * n - 1, letters));
            explained = true;
        }
        if (!explained && !after.pv.isEmpty() && !before.pv.isEmpty()) {
            // material: what the refutation wins, or what the better move would have won
            const Material now = materialOf(pos);
            const LineEnd afterPlayed = followLine(posAfter, after.pv, 6);
            const LineEnd afterBest = followLine(pos, before.pv, 6);
            const int balNow = now.balance(mover);
            const int balPlayed = afterPlayed.material.balance(mover);
            const int balBest = afterBest.material.balance(mover);
            if (balBest - balPlayed >= 1 && balPlayed < balNow && afterPlayed.plies > 0) {
                explained = true;
                parts << tr("%1 loses %2: %3.")
                             .arg(sideName(mover), materialText(now, afterPlayed.material, mover),
                                  lineSan(posAfter, after.pv, afterPlayed.plies, letters));
            } else if (balBest - balPlayed >= 1 && balBest > balNow && afterBest.plies > 0) {
                explained = true;
                parts << tr("%1 misses winning %2: %3.")
                             .arg(sideName(mover), materialText(now, afterBest.material, opp),
                                  lineSan(pos, before.pv, afterBest.plies, letters));
            }
        }
        if (after.eval.valid && verdict.isEmpty() && !explained)
            parts << tr("Position afterwards: %1 (%2).").arg(positionText(after.eval), after.eval.toString());
    }
    if (!bestSan.isEmpty()) {
        parts << (before.eval.valid && verdict.isEmpty() ? tr("Better was %1 (%2).").arg(bestSan, before.eval.toString())
                                                         : tr("Better was %1.").arg(bestSan));
        if (m_settings.explain && !m_settings.variations && before.pv.size() > 1)
            parts << tr("For example: %1.").arg(lineSan(pos, before.pv, 8, letters));
    }
    if (arrows) {
        arrows->clear();
        if (m_settings.explain) {
            // green: the better move; red: the answer the move allows
            QStringList cal;
            if (!bestMove.isNull())
                cal << squareArrow(QLatin1Char('G'), bestMove);
            const Move refutation = after.pv.isEmpty() ? Move::null() : parseUci(posAfter, after.pv.constFirst());
            if (!refutation.isNull())
                cal << squareArrow(QLatin1Char('R'), refutation);
            if (!cal.isEmpty())
                *arrows = QStringLiteral("[%cal %1]").arg(cal.join(QLatin1Char(',')));
        }
    }
    return parts.join(QLatin1Char(' '));
}

QString GameAnalyzer::explainGood(const Position &pos, const PositionResult &before, const QString &letters) const
{
    const double sign = pos.sideToMove() == White ? 1.0 : -1.0;
    const double c1 = before.chances * sign;
    QString text;
    if (c1 >= 0.5)
        text = tr("Strong move: the only move that keeps the advantage.");
    else if (c1 > -0.3)
        text = tr("Strong move: the only move that holds the balance.");
    else
        text = tr("Strong move: the only defence that keeps the game going.");
    if (m_settings.explain && !before.pv2.isEmpty() && before.eval2.valid) {
        const QString second = lineSan(pos, before.pv2, 1, letters);
        if (!second.isEmpty())
            text += QLatin1Char(' ') + tr("Second best was %1 (%2).").arg(second, before.eval2.toString());
    }
    return text;
}

void GameAnalyzer::apply(Game *game, const QString &letters, SideSummary summary[2], QVector<Finding> *findings) const
{
    using namespace analysiscomment;
    summary[0] = SideSummary();
    summary[1] = SideSummary();
    if (findings)
        findings->clear();
    double lossSum[2] = { 0, 0 };
    double accuracySum[2] = { 0, 0 };
    const Game::NodeId current = game->currentNode();
    const int n = m_positions.size();

    for (int k = 0; k + 1 < n; ++k) {
        const PositionResult &before = m_results.at(k);
        const PositionResult &after = m_results.at(k + 1);
        const Game::NodeId node = m_nodes.at(k + 1);
        if (!game->isValidNode(node))
            continue;
        // the score after the move belongs to the move (evaluation graph, PGN [%eval])
        if (after.done && after.eval.valid)
            game->setEvaluation(node, after.eval);
        if (!before.done || !after.done)
            continue;
        const Position &pos = m_positions.at(k);
        const Color mover = pos.sideToMove();
        const int side = mover == White ? 0 : 1;
        if ((mover == White && !m_settings.white) || (mover == Black && !m_settings.black))
            continue;

        QVector<int> nags = game->nags(node);
        const Parts oldParts = split(game->comment(node));
        if (m_settings.replaceMarks) {
            const bool ownGood = oldParts.kind == Kind::Good;
            nags.erase(std::remove_if(nags.begin(), nags.end(),
                                      [ownGood](int v) { return isErrorNag(v) || (ownGood && v == NagGood); }),
                       nags.end());
        }
        // an earlier analysis remark is always replaced, else there would be two
        QString comment = m_settings.replaceMarks ? withoutAnalysis(game->comment(node)) : oldParts.user;

        const double sign = mover == White ? 1.0 : -1.0;
        const double cBefore = before.chances * sign;   // mover's view
        const double cAfter = after.chances * sign;
        double delta = qMax(0.0, cBefore - cAfter);
        const Move played = game->nodeMove(node);
        const bool best = !before.pv.isEmpty() && before.pv.constFirst() == toUci(played);
        if (best)
            delta = 0;

        int nag = 0;
        QString verdict;
        // exact verdict of the tables
        if (before.tbWdl != 99 && after.tbWdl != 99) {
            const int wBefore = before.tbWdl;          // mover's view
            const int wAfter = -after.tbWdl;           // the opponent moves next
            auto level = [](int w) { return w >= 2 ? 1 : (w <= -2 ? -1 : 0); };
            const int drop = best ? 0 : level(wBefore) - level(wAfter);
            if (drop >= 2)
                nag = NagBlunder;
            else if (drop == 1)
                nag = NagMistake;
            if (drop > 0)
                verdict = level(wBefore) == 1 ? tr("Win thrown away (tablebase).") : tr("Game thrown away (tablebase).");
            delta = drop > 0 ? qMax(delta, 0.3) : 0;
        } else if (delta >= 0.3) {
            nag = NagBlunder;
        } else if (delta >= 0.2) {
            nag = NagMistake;
        } else if (delta >= 0.1) {
            nag = NagInaccuracy;
        }
        // Allowing a forced mate is a mistake even in a lost position, a short mate a blunder.
        if (!best && verdict.isEmpty() && after.eval.valid && after.eval.mate && after.eval.value * sign < 0
            && !(before.eval.valid && before.eval.mate && before.eval.value * sign < 0)) {
            const int wanted = qAbs(after.eval.value) <= 3 ? NagBlunder : NagMistake;
            auto rank = [](int v) { return v == NagBlunder ? 3 : (v == NagMistake ? 2 : (v == NagInaccuracy ? 1 : 0)); };
            if (rank(wanted) > rank(nag))
                nag = wanted;
        }

        // summary
        SideSummary &s = summary[side];
        ++s.moves;
        const int cpBefore = qBound(-1000, centipawns(before.eval), 1000) * int(sign);
        const int cpAfter = qBound(-1000, centipawns(after.eval), 1000) * int(sign);
        lossSum[side] += best ? 0 : qMax(0, cpBefore - cpAfter);
        const double wpLoss = best ? 0.0 : qMax(0.0, winPercent(cBefore) - winPercent(cAfter));
        accuracySum[side] += qBound(0.0, 103.1668 * std::exp(-0.04354 * wpLoss) - 3.1669, 100.0);
        if (nag == NagInaccuracy)
            ++s.inaccuracies;
        else if (nag == NagMistake)
            ++s.mistakes;
        else if (nag == NagBlunder)
            ++s.blunders;

        // a strong only-move: the best move, and the second best is much worse
        bool good = false;
        if (!nag && best && m_settings.goodMoves && before.eval2.valid && !pos.inCheck()
            && pos.legalMoves().size() > 1) {
            const double c2 = chances(before.eval2) * sign;
            const Game::NodeId prev = game->parent(node);
            const bool recapture = pos.isCapture(played) && prev != Game::RootNode
                                   && game->nodeMove(prev).to() == played.to();
            good = !recapture && cBefore - c2 >= 0.25 && c2 < 0.5 && cBefore > -0.6;
        }

        Finding f;
        f.node = node;
        f.side = mover;
        QString remark;
        if (nag) {
            nags.removeAll(nag);
            nags.prepend(nag);
            QString arrows;
            remark = explainError(pos, played, before, after, nag, verdict, letters, &arrows);
            f.text = remark;
            if (!arrows.isEmpty())
                remark += QLatin1Char(' ') + arrows;
            remark = make(nag == NagBlunder ? Kind::Blunder : (nag == NagMistake ? Kind::Mistake : Kind::Inaccuracy),
                          remark);
            // the better line as a variation
            if (m_settings.variations && !best && !before.pv.isEmpty()) {
                game->goToNode(m_nodes.at(k));
                Position p = pos;
                Game::NodeId last = -1;
                for (int i = 0; i < before.pv.size() && i < 8; ++i) {
                    const Move m = parseUci(p, before.pv.at(i));
                    if (m.isNull() || !game->addMove(m))
                        break;
                    p.makeMove(m);
                    last = game->currentNode();
                    if (i == 0)
                        f.variation = last;
                }
                if (last >= 0 && m_settings.explain) {
                    QVector<int> end = game->nags(last);
                    end.erase(std::remove_if(end.begin(), end.end(), [](int v) { return v >= 10 && v <= 19; }),
                              end.end());
                    if (const int a = assessmentNag(before.eval))
                        end << a;
                    game->setNags(last, end);
                }
            }
        } else if (good) {
            if (!nags.contains(NagGood))
                nags.prepend(NagGood);
            nag = NagGood;
            f.text = explainGood(pos, before, letters);
            remark = make(Kind::Good, f.text);
        }
        if (nag && findings) {
            f.nag = nag;
            f.move = (mover == White ? QStringLiteral("%1.").arg(pos.fullmoveNumber())
                                     : QStringLiteral("%1...").arg(pos.fullmoveNumber()))
                     + localizeSan(game->nodeSan(node), letters) + nagText(nag);
            findings->append(f);
        }
        game->setNags(node, nags);
        game->setComment(node, append(comment, remark));
    }
    for (int side = 0; side < 2; ++side) {
        if (summary[side].moves > 0) {
            summary[side].averageLoss = lossSum[side] / summary[side].moves;
            summary[side].accuracy = accuracySum[side] / summary[side].moves;
        }
    }

    // summary at the start of the game
    QStringList text;
    text << tr("Analysis by %1, %n second(s) per move.", nullptr, qMax(1, m_settings.msPerMove / 1000))
                .arg(m_entry.name.isEmpty() ? tr("an engine") : m_entry.name);
    for (int side = 0; side < 2; ++side) {
        const SideSummary &s = summary[side];
        if (s.moves == 0)
            continue;
        text << tr("%1: %2 ?!, %3 ?, %4 ??, accuracy %5 %.")
                    .arg(sideName(side == 0 ? White : Black))
                    .arg(s.inaccuracies)
                    .arg(s.mistakes)
                    .arg(s.blunders)
                    .arg(s.accuracy, 0, 'f', 1);
    }
    game->setComment(Game::RootNode,
                     append(split(game->comment(Game::RootNode)).user, make(Kind::Summary, text.join(QLatin1Char(' ')))));
    if (game->isValidNode(current))
        game->goToNode(current);
}

// ---------------------------------------------------------------------------

GameAnalysisDialog::GameAnalysisDialog(const QString &defaultEngine, int plies, QWidget *parent)
    : QDialog(parent)
    , m_plies(plies)
{
    setWindowTitle(tr("Analyse game"));
    const GameAnalysisSettings s = GameAnalysisSettings::load();
    auto *layout = new QVBoxLayout(this);
    auto *intro = new QLabel(tr("The engine checks every move of the main line, marks inaccuracies (?!), "
                                "mistakes (?) and blunders (?\?) in colour, explains them, adds the better move "
                                "and draws the evaluation graph. Positions in the Syzygy tablebases are judged "
                                "exactly. Afterwards you can replay every alternative on a board of its own."));
    intro->setWordWrap(true);
    layout->addWidget(intro);
    auto *form = new QFormLayout;
    layout->addLayout(form);

    m_engine = new QComboBox;
    m_engines = enginemanager::engines();
    const QString wanted = s.enginePath.isEmpty() ? defaultEngine : s.enginePath;
    for (const EngineEntry &e : std::as_const(m_engines)) {
        m_engine->addItem(e.name, e.path);
        if (e.path == wanted)
            m_engine->setCurrentIndex(m_engine->count() - 1);
    }
    form->addRow(tr("&Engine:"), m_engine);

    m_seconds = new QSpinBox;
    m_seconds->setRange(1, 60);
    m_seconds->setValue(qMax(1, s.msPerMove / 1000));
    m_seconds->setSuffix(tr(" s"));
    form->addRow(tr("&Time per move:"), m_seconds);

    m_threads = new QSpinBox;
    m_threads->setRange(1, qMax(1, QThread::idealThreadCount()));
    m_threads->setValue(qMin(s.threads, m_threads->maximum()));
    form->addRow(tr("&Cores:"), m_threads);

    m_sides = new QComboBox;
    m_sides->addItem(tr("Both sides"));
    m_sides->addItem(tr("Only White"));
    m_sides->addItem(tr("Only Black"));
    m_sides->setCurrentIndex(s.white && s.black ? 0 : (s.white ? 1 : 2));
    form->addRow(tr("&Mark moves of:"), m_sides);

    m_variations = new QCheckBox(tr("Add the better move as a &variation"));
    m_variations->setChecked(s.variations);
    layout->addWidget(m_variations);
    m_explain = new QCheckBox(tr("&Explain the mistakes (consequences, refutation, arrows on the board)"));
    m_explain->setChecked(s.explain);
    layout->addWidget(m_explain);
    m_good = new QCheckBox(tr("Mark strong only-moves with \"&!\""));
    m_good->setChecked(s.goodMoves);
    layout->addWidget(m_good);
    m_replace = new QCheckBox(tr("&Remove earlier marks of the game analysis"));
    m_replace->setChecked(s.replaceMarks);
    layout->addWidget(m_replace);

    m_estimate = new QLabel;
    layout->addWidget(m_estimate);
    connect(m_seconds, qOverload<int>(&QSpinBox::valueChanged), this, &GameAnalysisDialog::updateEstimate);
    updateEstimate();

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("&Start analysis"));
    buttons->button(QDialogButtonBox::Ok)->setEnabled(!m_engines.isEmpty());
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

void GameAnalysisDialog::updateEstimate()
{
    const int seconds = (m_plies + 1) * m_seconds->value();
    m_estimate->setText(tr("%n half move(s), takes about %1.", nullptr, m_plies)
                            .arg(seconds < 120 ? tr("%n second(s)", nullptr, seconds)
                                               : tr("%n minute(s)", nullptr, (seconds + 59) / 60)));
}

GameAnalysisSettings GameAnalysisDialog::settings() const
{
    GameAnalysisSettings s = GameAnalysisSettings::load();
    s.enginePath = m_engine->currentData().toString();
    s.msPerMove = m_seconds->value() * 1000;
    s.threads = m_threads->value();
    s.white = m_sides->currentIndex() != 2;
    s.black = m_sides->currentIndex() != 1;
    s.variations = m_variations->isChecked();
    s.replaceMarks = m_replace->isChecked();
    s.explain = m_explain->isChecked();
    s.goodMoves = m_good->isChecked();
    return s;
}

// ---------------------------------------------------------------------------

GameAnalysisReport::GameAnalysisReport(const QString &title, const QString &summaryHtml,
                                       const QVector<GameAnalyzer::Finding> &findings, QWidget *parent)
    : QDialog(parent, Qt::Window)
    , m_findings(findings)
{
    setWindowTitle(tr("Game analysis"));
    auto *layout = new QVBoxLayout(this);
    auto *head = new QLabel(QStringLiteral("<b>%1</b>").arg(title.toHtmlEscaped()));
    head->setWordWrap(true);
    layout->addWidget(head);
    auto *summary = new QLabel(summaryHtml);
    summary->setTextFormat(Qt::RichText);
    summary->setWordWrap(true);
    layout->addWidget(summary);

    auto *row = new QHBoxLayout;
    auto *filterLabel = new QLabel(tr("&Show:"));
    m_filter = new QComboBox;
    m_filter->addItem(tr("All marked moves"));
    m_filter->addItem(tr("Only mistakes and blunders"));
    m_filter->addItem(tr("Only White"));
    m_filter->addItem(tr("Only Black"));
    filterLabel->setBuddy(m_filter);
    row->addWidget(filterLabel);
    row->addWidget(m_filter, 1);
    layout->addLayout(row);

    m_list = new QTextBrowser;
    m_list->setOpenLinks(false);
    m_list->setOpenExternalLinks(false);
    layout->addWidget(m_list, 1);
    connect(m_list, &QTextBrowser::anchorClicked, this, [this](const QUrl &url) {
        const QString s = url.toString();
        bool ok = false;
        const int i = s.mid(1).toInt(&ok);
        if (!ok || i < 0 || i >= m_findings.size())
            return;
        if (s.startsWith(QLatin1Char('g'))) {
            emit nodeRequested(m_findings.at(i).node);
            if (mobile::isMobile())
                hide(); // the board is under this window
        } else if (s.startsWith(QLatin1Char('r'))) {
            emit replayRequested(m_findings.at(i).node);
        }
    });
    connect(m_filter, qOverload<int>(&QComboBox::currentIndexChanged), this, &GameAnalysisReport::fill);

    auto *hint = new QLabel(tr("Click a move to see it on the main board, or \"Replay\" to play the better line "
                               "through on a board of its own. Save the game (File > Save) to keep the analysis."));
    hint->setWordWrap(true);
    layout->addWidget(hint);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    resize(640, 560);
    fill();
}

void GameAnalysisReport::fill()
{
    const int filter = m_filter->currentIndex();
    QString html;
    int shown = 0;
    for (int i = 0; i < m_findings.size(); ++i) {
        const GameAnalyzer::Finding &f = m_findings.at(i);
        if (filter == 1 && f.nag != NagMistake && f.nag != NagBlunder)
            continue;
        if ((filter == 2 && f.side != White) || (filter == 3 && f.side != Black))
            continue;
        ++shown;
        const QColor c = NotationWidget::nagColor(f.nag, palette());
        html += QStringLiteral("<p style=\"margin-top:0; margin-bottom:8px;\">"
                               "<a href=\"g%1\" style=\"color:%2; text-decoration:none;\"><b>%3</b></a> "
                               "<span style=\"color:%2;\">%4</span>")
                    .arg(i)
                    .arg(c.name(QColor::HexRgb), f.move.toHtmlEscaped(), f.text.toHtmlEscaped());
        html += QStringLiteral(" &nbsp;<a href=\"r%1\">%2</a></p>").arg(i).arg(tr("Replay").toHtmlEscaped());
    }
    if (shown == 0)
        html = QStringLiteral("<p>%1</p>").arg(tr("No marked moves.").toHtmlEscaped());
    m_list->setHtml(html);
}
