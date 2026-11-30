// SPDX-License-Identifier: GPL-3.0-or-later
#include "gameanalyzer.h"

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
#include <QThread>
#include <QVBoxLayout>

#include <cmath>

using namespace mbc;
using namespace mbc::engine;

namespace {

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

bool GameAnalyzer::isAnalysisComment(const QString &comment)
{
    static const QRegularExpression re(QStringLiteral("^(Besser war|Better was|Gewinn verschenkt|"
                                                      "Win thrown away|Partie verloren|Game thrown away) "));
    return re.match(comment).hasMatch();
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
    set("MultiPV", QStringLiteral("1"));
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
    GoParameters p;
    p.moveTime = m_settings.msPerMove;
    const QString startFen = m_start.toFen() == QLatin1String(Position::StartFen) ? QString() : m_start.toFen();
    m_engine->go(startFen, m_moves.mid(0, m_index), p);
}

void GameAnalyzer::onInfo(const SearchInfo &info)
{
    if (!m_running || info.multiPv != 1 || !info.hasScore || info.pv.isEmpty() || info.lowerBound || info.upperBound)
        return;
    m_lastInfo = info;
    m_haveInfo = true;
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

void GameAnalyzer::apply(Game *game, const QString &letters, SideSummary summary[2]) const
{
    summary[0] = SideSummary();
    summary[1] = SideSummary();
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
        QString comment = game->comment(node);
        if (m_settings.replaceMarks) {
            nags.erase(std::remove_if(nags.begin(), nags.end(), isErrorNag), nags.end());
            QStringList keep;
            for (const QString &line : comment.split(QLatin1Char('\n')))
                if (!isAnalysisComment(line.trimmed()))
                    keep << line;
            comment = keep.join(QLatin1Char('\n')).trimmed();
        }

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
            const int drop = level(wBefore) - level(wAfter);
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

        if (nag) {
            nags.prepend(nag);
            // the better move
            if (!before.pv.isEmpty()) {
                const Move bestMove = parseUci(pos, before.pv.constFirst());
                if (!bestMove.isNull()) {
                    QString text = verdict.isEmpty() ? QString() : verdict + QLatin1Char(' ');
                    const QString san = localizeSan(toSan(pos, bestMove), letters);
                    text += before.eval.valid ? tr("Better was %1 (%2).").arg(san, before.eval.toString())
                                              : tr("Better was %1.").arg(san);
                    if (!verdict.isEmpty())
                        text = verdict + QLatin1Char(' ') + tr("Better was %1.").arg(san);
                    comment = comment.isEmpty() ? text : comment + QLatin1Char('\n') + text;
                    if (m_settings.variations) {
                        game->goToNode(m_nodes.at(k));
                        Position p = pos;
                        for (int i = 0; i < before.pv.size() && i < 8; ++i) {
                            const Move m = parseUci(p, before.pv.at(i));
                            if (m.isNull() || !game->addMove(m))
                                break;
                            p.makeMove(m);
                        }
                    }
                }
            }
        }
        game->setNags(node, nags);
        game->setComment(node, comment);
    }
    for (int side = 0; side < 2; ++side) {
        if (summary[side].moves > 0) {
            summary[side].averageLoss = lossSum[side] / summary[side].moves;
            summary[side].accuracy = accuracySum[side] / summary[side].moves;
        }
    }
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
                                "mistakes (?) and blunders (?\?), adds the better move and draws the "
                                "evaluation graph. Positions in the Syzygy tablebases are judged exactly."));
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
    return s;
}
