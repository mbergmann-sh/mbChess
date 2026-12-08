// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - release candidate smoke test: engine matches.
//
// Which engines: MBCHESS_MATCH_ENGINES (paths, separated like PATH), otherwise all
// engines in MBCHESS_ENGINES_DIR or the build's bin/engines (including Crafty in
// engines/crafty, which speaks XBoard instead of UCI), otherwise Stockfish, Fruit,
// Glaurung, GNU Chess and Crafty from PATH. Without any engine the tests are skipped.
//
// Other settings (environment):
//   MBCHESS_MATCH_MOVETIME  ms per move (default 60)
//   MBCHESS_MATCH_GAMES     games per pairing, colours alternate (default 2)
//   MBCHESS_MATCH_MAXPLIES  plies until a game is scored as a draw (default 200)
//   MBCHESS_MATCH_PGN       file that receives all games as PGN
//   MBCHESS_MATCH_ONLY      only engines whose name contains this text (e.g. "Stockfish")
//   MBCHESS_MATCH_FULL=1    full round robin (every engine against every other); by
//                           default each engine only meets its neighbour in the list
//                           (A-B, B-C, ..., last-A), which keeps "make check" short

#include <chesscore/game.h>
#include <chesscore/notation.h>
#include <engine/uciengine.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QSignalSpy>
#include <QTest>
#include <QTextStream>
#include <QTimer>

#ifndef MBCHESS_TEST_ENGINE_DIR
#define MBCHESS_TEST_ENGINE_DIR ""
#endif

using namespace mbc;
using namespace mbc::engine;

namespace {

int envInt(const char *name, int def)
{
    bool ok = false;
    const int v = qEnvironmentVariableIntValue(name, &ok);
    return ok && v > 0 ? v : def;
}

QVector<EngineInfo> collectEngines()
{
    QVector<EngineInfo> result;
    QSet<QString> seen;
    auto add = [&](const EngineInfo &e) {
        const QString key = QFileInfo(e.path).canonicalFilePath();
        if (key.isEmpty() || seen.contains(key))
            return;
        seen.insert(key);
        result.append(e);
    };

    const QString list = qEnvironmentVariable("MBCHESS_MATCH_ENGINES");
    if (!list.isEmpty()) {
        for (const QString &p : list.split(QDir::listSeparator(), Qt::SkipEmptyParts))
            add(engineInfo(p));
    } else {
        QString dir = qEnvironmentVariable("MBCHESS_ENGINES_DIR");
        if (dir.isEmpty())
            dir = QStringLiteral(MBCHESS_TEST_ENGINE_DIR);
        if (!dir.isEmpty() && QDir(dir).exists())
            for (const EngineInfo &e : findEngines(dir))
                add(e);
        if (result.isEmpty()) {
            for (const char *n : { "stockfish", "fruit", "glaurung", "gnuchess", "crafty" }) {
                const QString exe = findEngineExecutable(QString::fromLatin1(n));
                if (!exe.isEmpty())
                    add(engineInfo(exe));
            }
        }
    }
    const QString only = qEnvironmentVariable("MBCHESS_MATCH_ONLY");
    if (!only.isEmpty()) {
        QVector<EngineInfo> filtered;
        for (const EngineInfo &e : result)
            if (e.name.contains(only, Qt::CaseInsensitive) || e.path.contains(only, Qt::CaseInsensitive))
                filtered.append(e);
        result = filtered;
    }
    return result;
}

// Starts an engine and waits for "readyok". Empty string on success, else the error.
QString startEngine(UciEngine &e, const EngineInfo &info, int timeoutMs = 30000)
{
    if (info.protocol == Protocol::Uci) {
        e.setOption(QStringLiteral("Threads"), QStringLiteral("1"));
        e.setOption(QStringLiteral("Hash"), QStringLiteral("16"));
        e.setOption(QStringLiteral("OwnBook"), QStringLiteral("false"));
        e.setOption(QStringLiteral("Ponder"), QStringLiteral("false"));
    }
    QSignalSpy ready(&e, &UciEngine::ready);
    QSignalSpy error(&e, &UciEngine::errorOccurred);
    e.start(info.path, info.arguments, info.protocol);
    QElapsedTimer t;
    t.start();
    while (ready.isEmpty() && error.isEmpty() && t.elapsed() < timeoutMs)
        ready.wait(200);
    if (!error.isEmpty())
        return error.first().at(0).toString();
    if (ready.isEmpty())
        return QStringLiteral("no readyok after %1 s").arg(timeoutMs / 1000);
    return QString();
}

// One search; returns the best move (UCI) or an empty string; *error gets the reason.
QString askMove(UciEngine &e, const QString &fen, const QStringList &moves, const GoParameters &p,
                int timeoutMs, QString *error)
{
    QString best;
    QString err;
    QEventLoop loop;
    auto c1 = QObject::connect(&e, &UciEngine::bestMove, &loop, [&](const QString &m, const QString &) {
        best = m;
        loop.quit();
    });
    auto c2 = QObject::connect(&e, &UciEngine::errorOccurred, &loop, [&](const QString &m) {
        err = m;
        loop.quit();
    });
    QTimer::singleShot(timeoutMs, &loop, [&] {
        err = QStringLiteral("no bestmove within %1 ms").arg(timeoutMs);
        loop.quit();
    });
    e.go(fen, moves, p);
    loop.exec();
    QObject::disconnect(c1);
    QObject::disconnect(c2);
    if (best.isEmpty() && err.isEmpty())
        err = QStringLiteral("empty bestmove");
    if (error)
        *error = err;
    return best;
}

// Short openings (UCI) so that the games differ.
const QList<QStringList> &openings()
{
    static const QList<QStringList> list = {
        { "e2e4", "e7e5", "g1f3", "b8c6" },             // open game
        { "d2d4", "d7d5", "c2c4", "e7e6" },             // Queen's Gambit Declined
        { "e2e4", "c7c5", "g1f3", "d7d6" },             // Sicilian
        { "c2c4", "e7e5", "b1c3", "g8f6" },             // English
        { "e2e4", "e7e6", "d2d4", "d7d5" },             // French
        { "d2d4", "g8f6", "c2c4", "g7g6" },             // King's Indian
    };
    return list;
}

struct GameRecord
{
    QString white, black, result, reason;
    QStringList san;
};

QList<GameRecord> &pgnGames()
{
    static QList<GameRecord> games;
    return games;
}

void writePgn()
{
    const QString path = qEnvironmentVariable("MBCHESS_MATCH_PGN");
    if (path.isEmpty() || pgnGames().isEmpty())
        return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
        return;
    QTextStream out(&f);
    int round = 0;
    for (const GameRecord &g : pgnGames()) {
        out << "[Event \"mbChess RC smoke test\"]\n[Site \"tst_match\"]\n[Date \""
            << QDate::currentDate().toString(QStringLiteral("yyyy.MM.dd")) << "\"]\n[Round \"" << ++round
            << "\"]\n[White \"" << g.white << "\"]\n[Black \"" << g.black << "\"]\n[Result \"" << g.result
            << "\"]\n[Termination \"" << g.reason << "\"]\n\n";
        QString line;
        for (int i = 0; i < g.san.size(); ++i) {
            QString tok = (i % 2 == 0 ? QString::number(i / 2 + 1) + QLatin1String(". ") : QString()) + g.san.at(i);
            if (line.size() + tok.size() > 78) {
                out << line.trimmed() << '\n';
                line.clear();
            }
            line += tok + QLatin1Char(' ');
        }
        out << line << g.result << "\n\n";
    }
}

// Plays one game. Returns 1 (White wins), 0 (Black wins), 0.5 (draw), or -1 on a
// failure (illegal move, no answer, engine error) with *failure set.
double playGame(UciEngine &white, UciEngine &black, const QStringList &opening, int movetime, int maxPlies,
                const QString &whiteName, const QString &blackName, QString *failure)
{
    Game game;
    for (const QString &u : opening)
        game.addMove(parseUci(game.position(), u));
    white.newGame();
    black.newGame();

    GameRecord rec;
    rec.white = whiteName;
    rec.black = blackName;
    double score = 0.5;
    rec.reason = QStringLiteral("adjudicated draw after %1 plies").arg(maxPlies);
    while (game.plyCount() < maxPlies) {
        const GameStatus st = game.status();
        if (st != GameStatus::Ongoing) {
            if (st == GameStatus::Checkmate) {
                score = game.position().sideToMove() == White ? 0.0 : 1.0;
                rec.reason = QStringLiteral("checkmate");
            } else {
                score = 0.5;
                rec.reason = st == GameStatus::Stalemate ? QStringLiteral("stalemate")
                           : st == GameStatus::ThreefoldRepetition ? QStringLiteral("repetition")
                           : st == GameStatus::FiftyMoveRule ? QStringLiteral("50 moves")
                                                             : QStringLiteral("insufficient material");
            }
            break;
        }
        UciEngine &side = game.position().sideToMove() == White ? white : black;
        const QString sideName = game.position().sideToMove() == White ? whiteName : blackName;
        GoParameters p;
        p.moveTime = movetime;
        QString err;
        const QString uci = askMove(side, QString(), game.uciMoves(), p, movetime + 15000, &err);
        if (uci.isEmpty()) {
            *failure = QStringLiteral("%1: %2 (ply %3)").arg(sideName, err).arg(game.plyCount() + 1);
            return -1;
        }
        const Move m = parseUci(game.position(), uci);
        if (m.isNull() || !game.addMove(m)) {
            *failure = QStringLiteral("%1: illegal move %2 in %3")
                           .arg(sideName, uci, game.uciMoves().join(QLatin1Char(' ')));
            return -1;
        }
    }
    rec.san = game.sanMoves();
    rec.result = score == 1.0 ? QStringLiteral("1-0") : score == 0.0 ? QStringLiteral("0-1") : QStringLiteral("1/2-1/2");
    pgnGames().append(rec);
    return score;
}

} // namespace

class TestMatch : public QObject
{
    Q_OBJECT

    QVector<EngineInfo> m_engines;

private slots:
    void initTestCase()
    {
        m_engines = collectEngines();
        QStringList names;
        for (const EngineInfo &e : m_engines)
            names << QStringLiteral("%1 (%2)").arg(e.name, QDir::toNativeSeparators(e.path));
        qInfo().noquote() << "Engines:" << (names.isEmpty() ? QStringLiteral("none") : names.join(QStringLiteral(", ")));
    }

    void cleanupTestCase() { writePgn(); }

    // Every engine starts, answers a normal position and finds a mate in one.
    void engineBasics_data()
    {
        QTest::addColumn<int>("index");
        for (int i = 0; i < m_engines.size(); ++i)
            QTest::newRow(qPrintable(m_engines.at(i).name)) << i;
    }
    void engineBasics()
    {
        if (m_engines.isEmpty())
            QSKIP("no engine found (set MBCHESS_ENGINES_DIR or MBCHESS_MATCH_ENGINES)");
        QFETCH(int, index);
        const EngineInfo info = m_engines.at(index);
        UciEngine e;
        const QString err = startEngine(e, info);
        QVERIFY2(err.isEmpty(), qPrintable(err));

        GoParameters p;
        p.moveTime = 300;
        QString why;
        const QString first = askMove(e, QString(), {}, p, 20000, &why);
        QVERIFY2(!first.isEmpty(), qPrintable(why));
        QVERIFY2(!parseUci(Position::startPosition(), first).isNull(), qPrintable(first));

        const QString fen = QStringLiteral("6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1");
        p.moveTime = 500;
        const QString mate = askMove(e, fen, {}, p, 20000, &why);
        QCOMPARE(mate, QStringLiteral("a1a8"));

        // black to move after a white move, castling rights and en passant
        const QStringList line = { "e2e4", "d7d5", "e4e5", "f7f5" }; // e5xf6 e.p. is legal
        Position pos = Position::startPosition();
        for (const QString &u : line)
            pos.makeMove(parseUci(pos, u));
        const QString reply = askMove(e, QString(), line, p, 20000, &why);
        QVERIFY2(!parseUci(pos, reply).isNull(), qPrintable(QStringLiteral("illegal: ") + reply));
        e.quit();
    }

    // Engines against each other, colours alternating (see MBCHESS_MATCH_FULL).
    void roundRobin()
    {
        if (m_engines.size() < 2)
            QSKIP("fewer than two engines");
        const int movetime = envInt("MBCHESS_MATCH_MOVETIME", 60);
        const int games = envInt("MBCHESS_MATCH_GAMES", 2);
        const int maxPlies = envInt("MBCHESS_MATCH_MAXPLIES", 200);
        QVector<double> points(m_engines.size(), 0.0);
        QStringList failures;
        int opening = 0;
        QList<QPair<int, int>> pairings;
        const int n = m_engines.size();
        if (qEnvironmentVariableIntValue("MBCHESS_MATCH_FULL") > 0) {
            for (int a = 0; a < n; ++a)
                for (int b = a + 1; b < n; ++b)
                    pairings.append({ a, b });
        } else {
            for (int a = 0; a < n; ++a)
                if (n > 2 || a == 0)
                    pairings.append({ a, (a + 1) % n });
        }
        for (const auto &pairing : pairings) {
            {
                const int a = pairing.first;
                const int b = pairing.second;
                UciEngine ea, eb;
                QString err = startEngine(ea, m_engines.at(a));
                if (err.isEmpty())
                    err = startEngine(eb, m_engines.at(b));
                if (!err.isEmpty()) {
                    failures << QStringLiteral("%1 - %2: %3").arg(m_engines.at(a).name, m_engines.at(b).name, err);
                    continue;
                }
                for (int g = 0; g < games; ++g) {
                    const bool aWhite = g % 2 == 0;
                    const QStringList &op = openings().at((opening + g / 2) % openings().size());
                    QString failure;
                    const double s = aWhite
                        ? playGame(ea, eb, op, movetime, maxPlies, m_engines.at(a).name, m_engines.at(b).name, &failure)
                        : playGame(eb, ea, op, movetime, maxPlies, m_engines.at(b).name, m_engines.at(a).name, &failure);
                    if (s < 0) {
                        failures << failure;
                        // a broken engine process is restarted for the next game
                        ea.quit();
                        eb.quit();
                        startEngine(ea, m_engines.at(a));
                        startEngine(eb, m_engines.at(b));
                        continue;
                    }
                    points[a] += aWhite ? s : 1.0 - s;
                    points[b] += aWhite ? 1.0 - s : s;
                }
                ++opening;
                ea.quit();
                eb.quit();
            }
        }
        QVector<int> order(m_engines.size());
        for (int i = 0; i < order.size(); ++i)
            order[i] = i;
        std::sort(order.begin(), order.end(), [&](int x, int y) { return points[x] > points[y]; });
        qInfo().noquote() << "Standings:";
        for (int i : order)
            qInfo().noquote() << QStringLiteral("  %1  %2").arg(points[i], 5, 'f', 1).arg(m_engines.at(i).name);
        QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QStringLiteral("\n"))));
    }

    // UCI_LimitStrength must make an engine clearly weaker (the 1.0.0-beta10 bug: a
    // limit set on one engine only). Full strength must win the mini match.
    // One engine object, another program: as in "New game" when the engine of Black
    // changes (e.g. Glaurung -> Crafty, UCI -> XBoard). Every engine must answer after
    // the switch, in both directions.
    void engineSwitch()
    {
        if (m_engines.size() < 2)
            QSKIP("fewer than two engines");
        GoParameters p;
        p.moveTime = 200;
        UciEngine e;
        for (int i = 0; i < m_engines.size(); ++i) {
            for (const EngineInfo &info : { m_engines.at(i), m_engines.at((i + 1) % m_engines.size()) }) {
                const QString err = startEngine(e, info);
                QVERIFY2(err.isEmpty(), qPrintable(info.name + QStringLiteral(": ") + err));
                e.newGame();
                QString why;
                const QStringList line = { "e2e4" };
                const QString reply = askMove(e, QString(), line, p, 20000, &why);
                Position pos = Position::startPosition();
                pos.makeMove(parseUci(pos, line.first()));
                QVERIFY2(!reply.isEmpty() && !parseUci(pos, reply).isNull(),
                         qPrintable(info.name + QStringLiteral(" after the switch: ") + (reply.isEmpty() ? why : reply)));
            }
        }
        e.quit();
    }

    void strengthLimit_data()
    {
        QTest::addColumn<int>("index");
        for (int i = 0; i < m_engines.size(); ++i)
            QTest::newRow(qPrintable(m_engines.at(i).name)) << i;
    }
    void strengthLimit()
    {
        if (m_engines.isEmpty())
            QSKIP("no engine found");
        QFETCH(int, index);
        const EngineInfo info = m_engines.at(index);
        if (info.protocol != Protocol::Uci)
            QSKIP("XBoard engine");
        UciEngine full, weak;
        QString err = startEngine(full, info);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        if (!full.hasOption(QStringLiteral("UCI_LimitStrength")) || !full.hasOption(QStringLiteral("UCI_Elo")))
            QSKIP("engine has no UCI_LimitStrength/UCI_Elo");
        const EngineOption elo = full.option(QStringLiteral("UCI_Elo"));
        const int minElo = elo.min.toInt();
        weak.setOption(QStringLiteral("UCI_LimitStrength"), QStringLiteral("true"));
        weak.setOption(QStringLiteral("UCI_Elo"), QString::number(minElo));
        err = startEngine(weak, info);
        QVERIFY2(err.isEmpty(), qPrintable(err));

        const int movetime = envInt("MBCHESS_MATCH_MOVETIME", 60);
        const int maxPlies = envInt("MBCHESS_MATCH_MAXPLIES", 200);
        const QString fullName = info.name + QStringLiteral(" (full)");
        const QString weakName = info.name + QStringLiteral(" (Elo %1)").arg(minElo);
        double fullPoints = 0;
        const int games = 4;
        for (int g = 0; g < games; ++g) {
            QString failure;
            const QStringList &op = openings().at(g % openings().size());
            const double s = g % 2 == 0 ? playGame(full, weak, op, movetime, maxPlies, fullName, weakName, &failure)
                                        : playGame(weak, full, op, movetime, maxPlies, weakName, fullName, &failure);
            QVERIFY2(s >= 0, qPrintable(failure));
            fullPoints += g % 2 == 0 ? s : 1.0 - s;
        }
        qInfo().noquote() << QStringLiteral("%1 vs %2: %3 of %4").arg(fullName, weakName).arg(fullPoints).arg(games);
        QVERIFY2(fullPoints >= 3.0, "the limited engine was not clearly weaker");
        full.quit();
        weak.quit();
    }
};

// The round robin of all built engines (13 and more since beta27) takes longer than the
// 5 minutes QtTest allows a test function by default, so the watchdog aborted it (RC1).
int main(int argc, char **argv)
{
    if (qEnvironmentVariableIsEmpty("QTEST_FUNCTION_TIMEOUT"))
        qputenv("QTEST_FUNCTION_TIMEOUT", QByteArray::number(6 * 3600 * 1000)); // 6 hours
    QCoreApplication app(argc, argv);
    TestMatch tc;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&tc, argc, argv);
}
#include "tst_match.moc"
