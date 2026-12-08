// SPDX-License-Identifier: GPL-3.0-or-later
#include "eventexport.h"
#include "events.h"

#include <QRandomGenerator>
#include <QSet>
#include <QtTest>

using namespace events;

namespace {

QVector<Participant> guests(int n, bool withRatings = true)
{
    QVector<Participant> list;
    for (int i = 0; i < n; ++i) {
        Participant p;
        p.name = QStringLiteral("Player %1").arg(i + 1);
        p.club = i % 2 ? QStringLiteral("SK Nord") : QStringLiteral("SV Süd");
        if (withRatings)
            p.elo = 2200 - i * 50;
        list << p;
    }
    return list;
}

QStringList ids(int n)
{
    QStringList l;
    for (int i = 0; i < n; ++i)
        l << QStringLiteral("g-%1").arg(i + 1);
    return l;
}

// plays all open games of the current round: the higher start number wins, every
// third game a draw
void playRound(Event &e, QRandomGenerator *rng = nullptr)
{
    const int round = e.currentRound();
    for (int i = 0; i < e.pairings.size(); ++i) {
        const Pairing &p = e.pairings.at(i);
        if (p.round != round || p.played() || p.isBye())
            continue;
        double s;
        if (rng) {
            const int r = int(rng->bounded(3));
            s = r == 0 ? 1 : r == 1 ? 0.5 : 0;
        } else {
            s = (i % 3 == 2) ? 0.5 : (e.indexOf(p.white) < e.indexOf(p.black) ? 1 : 0);
        }
        QVERIFY(applyResult(e, i, s, true));
        if (e.pairedRounds > round)
            break; // the next round was paired: indexes stay valid, but this round is done
    }
}

} // namespace

class TestEvents : public QObject
{
    Q_OBJECT

private slots:
    void roundRobin_data();
    void roundRobin();
    void swissNoRepeats();
    void swissByes();
    void forfeits();
    void withdrawRoundRobin();
    void withdrawSwiss();
    void pauseSwiss();
    void tiebreaks();
    void performance();
    void editPairings();
    void lateEntry();
    void mergeTwoComputers();
    void mergePgnGames();
    void jsonRoundTrip();
    void trfFormat();
    void csvImport();
    void reportHtml();
};

void TestEvents::roundRobin_data()
{
    QTest::addColumn<int>("players");
    QTest::addColumn<bool>("twice");
    QTest::addColumn<int>("rounds");
    QTest::addColumn<int>("games");
    QTest::newRow("4") << 4 << false << 3 << 6;
    QTest::newRow("5") << 5 << false << 5 << 10;
    QTest::newRow("6 double") << 6 << true << 10 << 30;
    QTest::newRow("9") << 9 << false << 9 << 36;
}

void TestEvents::roundRobin()
{
    QFETCH(int, players);
    QFETCH(bool, twice);
    QFETCH(int, rounds);
    QFETCH(int, games);
    const Event e = createWith(QStringLiteral("RR"), Type::RoundRobin, ids(players), guests(players), false, 1, twice, 0, 0);
    QCOMPARE(e.rounds, rounds);
    QCOMPARE(int(e.pairings.size()), games);
    QHash<QString, int> met;
    for (int r = 1; r <= rounds; ++r) {
        QSet<QString> busy;
        for (const Pairing &p : e.pairings) {
            if (p.round != r)
                continue;
            QVERIFY(!busy.contains(p.white));
            QVERIFY(!busy.contains(p.black));
            busy << p.white << p.black;
            const QString key = p.white < p.black ? p.white + p.black : p.black + p.white;
            met[key]++;
        }
    }
    for (int v : std::as_const(met))
        QCOMPARE(v, twice ? 2 : 1);
    QCOMPARE(int(met.size()), players * (players - 1) / 2);
}

void TestEvents::swissNoRepeats()
{
    QRandomGenerator rng(4711);
    Event e = createWith(QStringLiteral("Swiss"), Type::Swiss, ids(12), guests(12), false, 7, false, 0, 0);
    QCOMPARE(e.rounds, 7);
    // start list by Elo; round 1: top half against bottom half (1-7, 2-8, ...), colours alternate
    QCOMPARE(e.players.first(), QStringLiteral("g-1"));
    for (int b = 0; b < 6; ++b) {
        const Pairing &p = e.pairings.at(b);
        const int w = e.indexOf(p.white) + 1, s = e.indexOf(p.black) + 1;
        QCOMPARE(qMin(w, s), b + 1);
        QCOMPARE(qMax(w, s), b + 7);
        QCOMPARE(w == b + 1, b % 2 == 0);
    }
    int guard = 0;
    while (!e.finished() && ++guard < 100)
        playRound(e, &rng);
    QVERIFY(e.finished());
    QCOMPARE(e.pairedRounds, 7);
    QSet<QString> pairs;
    QHash<QString, QString> colours;
    for (const Pairing &p : e.pairings) {
        QVERIFY(!p.isBye());
        const QString key = p.white < p.black ? p.white + p.black : p.black + p.white;
        QVERIFY2(!pairs.contains(key), qPrintable(QStringLiteral("repeat in round %1").arg(p.round)));
        pairs << key;
        colours[p.white] += QLatin1Char('w');
        colours[p.black] += QLatin1Char('b');
    }
    for (auto it = colours.constBegin(); it != colours.constEnd(); ++it) {
        QVERIFY2(!it.value().contains(QStringLiteral("www")) && !it.value().contains(QStringLiteral("bbb")),
                 qPrintable(it.key() + QLatin1Char(' ') + it.value()));
        const int w = int(it.value().count(QLatin1Char('w')));
        QVERIFY(qAbs(w - (int(it.value().size()) - w)) <= 2);
    }
}

void TestEvents::swissByes()
{
    QRandomGenerator rng(12);
    Event e = createWith(QStringLiteral("Swiss"), Type::Swiss, ids(7), guests(7), false, 5, false, 0, 0);
    e.byePoints = 0.5;
    // the first round was paired with the default bye points: pair again
    QVERIFY(repairRound(e));
    int guard = 0;
    while (!e.finished() && ++guard < 100)
        playRound(e, &rng);
    QSet<QString> hadBye;
    int byes = 0;
    for (const Pairing &p : e.pairings) {
        if (!p.isBye())
            continue;
        ++byes;
        QCOMPARE(p.whiteScore, 0.5);
        QVERIFY(!hadBye.contains(p.white));
        hadBye << p.white;
    }
    QCOMPARE(byes, 5);
}

void TestEvents::forfeits()
{
    Event e = createWith(QStringLiteral("RR"), Type::RoundRobin, ids(4), guests(4), false, 1, false, 0, 0);
    int idx = -1;
    for (int i = 0; i < e.pairings.size(); ++i)
        if (e.pairings.at(i).round == 1) {
            idx = i;
            break;
        }
    const Pairing p = e.pairings.at(idx);
    QVERIFY(applyResult(e, idx, 0, true, Forfeit::WhiteWins));
    QCOMPARE(e.pairings.at(idx).whiteScore, 1.0);
    QCOMPARE(resultText(e.pairings.at(idx)), QStringLiteral("+:-"));
    QCOMPARE(crossCell(e, p.white, p.black), QStringLiteral("+"));
    QCOMPARE(crossCell(e, p.black, p.white), QStringLiteral("-"));
    const QVector<Standing> t = standings(e);
    for (const Standing &s : t) {
        QCOMPARE(s.games, 0); // a forfeit is no game
        if (s.id == p.white)
            QCOMPARE(s.points, 1.0);
    }
    // double forfeit: nobody gets a point
    int other = -1;
    for (int i = 0; i < e.pairings.size(); ++i)
        if (e.pairings.at(i).round == 1 && i != idx)
            other = i;
    QVERIFY(applyResult(e, other, 0, true, Forfeit::Both));
    double sum = 0;
    for (const Standing &s : standings(e))
        sum += s.points;
    QCOMPARE(sum, 1.0);
    QCOMPARE(resultText(e.pairings.at(other)), QStringLiteral("-:-"));
}

void TestEvents::withdrawRoundRobin()
{
    Event e = createWith(QStringLiteral("RR"), Type::RoundRobin, ids(4), guests(4), false, 1, false, 0, 0);
    playRound(e);
    QVERIFY(withdraw(e, QStringLiteral("g-2")));
    QVERIFY(e.participant(QStringLiteral("g-2")).withdrawn());
    for (const Pairing &p : e.pairings) {
        if (p.white != QLatin1String("g-2") && p.black != QLatin1String("g-2"))
            continue;
        QVERIFY(p.played());
        if (p.round > 1)
            QVERIFY(p.isForfeit());
    }
    QVERIFY(!withdraw(e, QStringLiteral("g-2")));
}

void TestEvents::withdrawSwiss()
{
    Event e = createWith(QStringLiteral("Swiss"), Type::Swiss, ids(8), guests(8), false, 4, false, 0, 0);
    playRound(e);
    QCOMPARE(e.pairedRounds, 2);
    QVERIFY(withdraw(e, QStringLiteral("g-3")));
    // the open game of round 2 was lost by forfeit
    for (const Pairing &p : e.pairings)
        if (p.round == 2 && (p.white == QLatin1String("g-3") || p.black == QLatin1String("g-3")))
            QVERIFY(p.isForfeit());
    playRound(e);
    QCOMPARE(e.pairedRounds, 3);
    int byes = 0;
    for (const Pairing &p : e.pairings) {
        if (p.round != 3)
            continue;
        QVERIFY(p.white != QLatin1String("g-3") && p.black != QLatin1String("g-3"));
        if (p.isBye())
            ++byes;
    }
    QCOMPARE(byes, 1); // 7 players left
}

void TestEvents::pauseSwiss()
{
    Event e = createWith(QStringLiteral("Swiss"), Type::Swiss, ids(6), guests(6), false, 4, false, 0, 0);
    e.pausePoints = 0.5;
    QVERIFY(setPause(e, QStringLiteral("g-4"), 2, true));
    // round 1 is paired and has no result yet: a pause there pairs it again
    QVERIFY(setPause(e, QStringLiteral("g-5"), 1, true));
    bool found = false;
    for (const Pairing &p : e.pairings)
        if (p.round == 1 && p.white == QLatin1String("g-5")) {
            QVERIFY(p.isBye() && p.absent);
            QCOMPARE(p.whiteScore, 0.5);
            found = true;
        }
    QVERIFY(found);
    playRound(e);
    QCOMPARE(e.pairedRounds, 2);
    found = false;
    int byes = 0;
    for (const Pairing &p : e.pairings) {
        if (p.round != 2 || !p.isBye())
            continue;
        ++byes;
        if (p.white == QLatin1String("g-4")) {
            QVERIFY(p.absent);
            found = true;
        }
    }
    QVERIFY(found);
    QCOMPARE(byes, 2); // the pause and the pairing bye (5 players)
    // a played round cannot get a pause any more
    QVERIFY(!setPause(e, QStringLiteral("g-1"), 1, true));
}

void TestEvents::tiebreaks()
{
    // 4 players round robin: A beats B and C, draws D; B beats C and D; C beats D
    Event e = createWith(QStringLiteral("RR"), Type::RoundRobin, { QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C"),
                                                                  QStringLiteral("D") },
                         guests(4), false, 1, false, 0, 0);
    e.tiebreaks = QStringList{ QStringLiteral("sb"), QStringLiteral("bh"), QStringLiteral("win"), QStringLiteral("de") };
    auto result = [&](const QString &winner, const QString &other, double score) {
        for (int i = 0; i < e.pairings.size(); ++i) {
            const Pairing &p = e.pairings.at(i);
            if (p.white == winner && p.black == other)
                return applyResult(e, i, score, true);
            if (p.black == winner && p.white == other)
                return applyResult(e, i, 1 - score, true);
        }
        return false;
    };
    QVERIFY(result(QStringLiteral("A"), QStringLiteral("B"), 1));
    QVERIFY(result(QStringLiteral("A"), QStringLiteral("C"), 1));
    QVERIFY(result(QStringLiteral("A"), QStringLiteral("D"), 0.5));
    QVERIFY(result(QStringLiteral("B"), QStringLiteral("C"), 1));
    QVERIFY(result(QStringLiteral("B"), QStringLiteral("D"), 1));
    QVERIFY(result(QStringLiteral("C"), QStringLiteral("D"), 1));
    QVERIFY(e.finished());
    const QVector<Standing> t = standings(e);
    QCOMPARE(t.at(0).id, QStringLiteral("A"));
    QCOMPARE(t.at(0).points, 2.5);
    // SB of A: B (2) + C (1) + half of D (0.5) = 3.25
    QCOMPARE(t.at(0).tiebreaks.at(0), 3.25);
    // BH of A: 2 + 1 + 0.5
    QCOMPARE(t.at(0).tiebreaks.at(1), 3.5);
    QCOMPARE(t.at(0).tiebreaks.at(2), 2.0);
    QCOMPARE(t.at(3).id, QStringLiteral("D"));
    QCOMPARE(t.at(3).rank, 4);

    // direct encounter decides between two players with the same points
    Event f = createWith(QStringLiteral("RR"), Type::RoundRobin, { QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C") },
                         guests(3), false, 1, false, 0, 0);
    f.tiebreaks = QStringList{ QStringLiteral("de") };
    e = f;
    QVERIFY(result(QStringLiteral("B"), QStringLiteral("A"), 1));
    QVERIFY(result(QStringLiteral("A"), QStringLiteral("C"), 1));
    QVERIFY(result(QStringLiteral("C"), QStringLiteral("B"), 0.5));
    const QVector<Standing> u = standings(e);
    QCOMPARE(u.at(0).id, QStringLiteral("B"));
    QCOMPARE(u.at(0).points, 1.5);
    QCOMPARE(u.at(1).id, QStringLiteral("A"));
    QCOMPARE(u.at(1).rank, 2);
}

void TestEvents::performance()
{
    QVector<Participant> parts = guests(3, false);
    parts[0].elo = 1800;
    parts[1].elo = 2000;
    parts[2].elo = 2000;
    Event e = createWith(QStringLiteral("RR"), Type::RoundRobin, { QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C") },
                         parts, false, 1, false, 0, 0);
    e.tiebreaks = QStringList{ QStringLiteral("aro"), QStringLiteral("tpr") };
    for (int i = 0; i < e.pairings.size(); ++i) {
        const Pairing &p = e.pairings.at(i);
        const bool aWhite = p.white == QLatin1String("A");
        const bool aBlack = p.black == QLatin1String("A");
        applyResult(e, i, aWhite ? 1 : aBlack ? 0 : 0.5, true);
    }
    const QVector<Standing> t = standings(e);
    QCOMPARE(t.at(0).id, QStringLiteral("A"));
    QCOMPARE(t.at(0).tiebreaks.at(0), 2000.0);
    QCOMPARE(t.at(0).tiebreaks.at(1), 2800.0); // 100 %: + 800
    // B: one draw (C, 2000) and one loss (A, 1800): 25 % against 1900 -> 1900 - 193
    for (const Standing &s : t)
        if (s.id == QLatin1String("B"))
            QCOMPARE(s.tiebreaks.at(1), 1707.0);
}

void TestEvents::editPairings()
{
    Event e = createWith(QStringLiteral("Swiss"), Type::Swiss, ids(8), guests(8), false, 3, false, 0, 0);
    const Pairing a = e.pairings.at(0), b = e.pairings.at(1);
    QVERIFY(swapColours(e, 0));
    QCOMPARE(e.pairings.at(0).white, a.black);
    QVERIFY(swapOpponents(e, 0, 1));
    QCOMPARE(e.pairings.at(0).black, b.black);
    QCOMPARE(e.pairings.at(1).black, a.white);
    QVERIFY(applyResult(e, 2, 1, true));
    QVERIFY(!swapColours(e, 0)); // the round has started
    QVERIFY(!canRepairRound(e));
}

void TestEvents::lateEntry()
{
    Event e = createWith(QStringLiteral("Swiss"), Type::Swiss, ids(6), guests(6), false, 4, false, 0, 0);
    Participant late;
    late.name = QStringLiteral("Late Comer");
    late.elo = 2500;
    QVERIFY(addParticipant(e, QStringLiteral("g-99"), late));
    // round 1 had no result: paired again with 7 players -> a bye
    int byes = 0;
    for (const Pairing &p : e.pairings)
        if (p.round == 1 && p.isBye())
            ++byes;
    QCOMPARE(byes, 1);
    playRound(e);
    Participant later;
    later.name = QStringLiteral("Very Late");
    QVERIFY(addParticipant(e, QStringLiteral("g-100"), later));
    QCOMPARE(int(e.players.size()), 8);
    QCOMPARE(e.playerName(QStringLiteral("g-100")), QStringLiteral("Very Late"));

    Event rr = createWith(QStringLiteral("RR"), Type::RoundRobin, ids(4), guests(4), false, 1, false, 0, 0);
    QVERIFY(addParticipant(rr, QStringLiteral("g-5"), late));
    QCOMPARE(rr.rounds, 5);
    QVERIFY(removeParticipant(rr, QStringLiteral("g-1")));
    QCOMPARE(rr.rounds, 3);
    playRound(rr);
    QVERIFY(!addParticipant(rr, QStringLiteral("g-6"), late));
}

void TestEvents::mergeTwoComputers()
{
    Event base = createWith(QStringLiteral("Swiss"), Type::Swiss, ids(6), guests(6), false, 3, false, 0, 0);
    Event pc1 = base, pc2 = base;
    // board 1 on computer 1, boards 2 and 3 on computer 2
    QVERIFY(applyResult(pc1, 0, 1, false));
    pc2.pairings[2].playingOn = QStringLiteral("PC-2");
    QVERIFY(applyResult(pc2, 1, 0.5, false));
    QVERIFY(mergeResults(pc1, pc2));
    QCOMPARE(pc1.pairings.at(1).whiteScore, 0.5);
    QCOMPARE(pc1.pairings.at(2).playingOn, QStringLiteral("PC-2"));
    QVERIFY(applyResult(pc2, 2, 0, false));
    // computer 1 gets the last result: round 1 complete, round 2 is paired there
    QVERIFY(mergeResults(pc1, pc2));
    QCOMPARE(pc1.pairedRounds, 2);
    // computer 2 gets the others and pairs the same round 2
    QVERIFY(mergeResults(pc2, pc1));
    QCOMPARE(pc2.pairedRounds, 2);
    QCOMPARE(pc1.pairings.size(), pc2.pairings.size());
    for (int i = 0; i < pc1.pairings.size(); ++i) {
        QCOMPARE(pc1.pairings.at(i).white, pc2.pairings.at(i).white);
        QCOMPARE(pc1.pairings.at(i).black, pc2.pairings.at(i).black);
        QCOMPARE(pc1.pairings.at(i).whiteScore, pc2.pairings.at(i).whiteScore);
    }
    QVERIFY(!mergeResults(pc1, pc2)); // nothing new
}

void TestEvents::mergePgnGames()
{
    const QString g1 = QStringLiteral("[Event \"T\"]\n[Round \"1.1\"]\n\n1. e4 e5 1-0\n");
    const QString g2 = QStringLiteral("[Event \"T\"]\n[Round \"1.2\"]\n\n1. d4 d5 0-1\n");
    const QString g3 = QStringLiteral("[Event \"T\"]\n[Round \"1.3\"]\n\n1. c4 1/2-1/2\n");
    const QString merged = mergePgn(g1 + QLatin1Char('\n') + g2, g2 + QLatin1Char('\n') + g3);
    QCOMPARE(int(merged.count(QStringLiteral("[Event "))), 3);
    QVERIFY(merged.contains(QStringLiteral("1.3")));
}

void TestEvents::jsonRoundTrip()
{
    Event e = createWith(QStringLiteral("Swiss"), Type::Swiss, ids(5), guests(5), true, 3, false, 600000, 5000);
    e.participants[1].title = QStringLiteral("FM");
    e.participants[1].dwz = 1987;
    e.participants[1].fideId = QStringLiteral("12345678");
    e.site = QStringLiteral("Hamburg");
    e.arbiter = QStringLiteral("M. Schiri");
    e.byePoints = 0.5;
    e.tiebreaks = QStringList{ QStringLiteral("bhm"), QStringLiteral("prog") };
    QVERIFY(applyResult(e, 0, 0, true, Forfeit::BlackWins));
    const Event f = fromJsonObject(e.id, toJsonObject(e));
    QCOMPARE(f.players, e.players);
    QCOMPARE(f.participants.at(1).title, QStringLiteral("FM"));
    QCOMPARE(f.participants.at(1).dwz, 1987);
    QCOMPARE(f.participants.at(1).fideId, QStringLiteral("12345678"));
    QCOMPARE(f.site, e.site);
    QCOMPARE(f.arbiter, e.arbiter);
    QCOMPARE(f.byePoints, 0.5);
    QCOMPARE(f.tiebreaks, e.tiebreaks);
    QCOMPARE(f.ratingBase, RatingBase::Elo);
    QCOMPARE(f.pairings.at(0).forfeit, Forfeit::BlackWins);

    // an event of an older version: no participants, start list by mbChess rating
    QJsonObject old = toJsonObject(e);
    old.remove(QStringLiteral("participants"));
    old.remove(QStringLiteral("ratingBase"));
    old.remove(QStringLiteral("tiebreaks"));
    const Event g = fromJsonObject(e.id, old);
    QCOMPARE(int(g.participants.size()), 5);
    QCOMPARE(g.participants.at(2).name, e.names.at(2));
    QCOMPARE(g.ratingBase, RatingBase::MbChess);
    QCOMPARE(g.tiebreaks, defaultTiebreaks(Type::Swiss));
}

void TestEvents::trfFormat()
{
    QVector<Participant> parts = guests(4);
    parts[0].title = QStringLiteral("IM");
    parts[0].federation = QStringLiteral("GER");
    parts[0].fideId = QStringLiteral("4612345");
    Event e = createWith(QStringLiteral("Club championship"), Type::Swiss, ids(4), parts, false, 3, false, 0, 0);
    playRound(e);
    const QStringList lines = trf(e).split(QStringLiteral("\r\n"), Qt::SkipEmptyParts);
    QCOMPARE(lines.first(), QStringLiteral("012 Club championship"));
    QStringList players;
    for (const QString &l : lines)
        if (l.startsWith(QLatin1String("001")))
            players << l;
    QCOMPARE(int(players.size()), 4);
    const QString &l = players.first();
    QCOMPARE(l.mid(4, 4), QStringLiteral("   1"));
    QCOMPARE(l.mid(10, 3), QStringLiteral("  i"));
    QCOMPARE(l.mid(14, 10), QStringLiteral("1, Player "));
    QCOMPARE(l.mid(48, 4), QStringLiteral("2200"));
    QCOMPARE(l.mid(53, 3), QStringLiteral("GER"));
    QCOMPARE(l.mid(57, 11).trimmed(), QStringLiteral("4612345"));
    QCOMPARE(l.mid(80, 4), QStringLiteral(" 1.0"));
    // round 1: opponent number, colour, result
    QVERIFY(l.size() >= 99);
    QCOMPARE(l.mid(91, 4).trimmed().toInt() > 0, true);
    QVERIFY(l.at(96) == QLatin1Char('w') || l.at(96) == QLatin1Char('b'));
    QCOMPARE(l.at(98), QLatin1Char('1'));
}

void TestEvents::csvImport()
{
    const QString german = QStringLiteral("\xfeffNachname;Vorname;Verein;DWZ;Elo;Titel\n"
                                          "Müller;Hans;SK Altona;1650;;\n"
                                          "\"Schmidt\";\"Eva\";\"SV \"\"Turm\"\" Bergedorf\";1890;1950;wfm\n");
    const QVector<Participant> a = parseParticipantsCsv(german);
    QCOMPARE(int(a.size()), 2);
    QCOMPARE(a.at(0).name, QStringLiteral("Hans Müller"));
    QCOMPARE(a.at(0).club, QStringLiteral("SK Altona"));
    QCOMPARE(a.at(0).dwz, 1650);
    QCOMPARE(a.at(0).elo, 0);
    QCOMPARE(a.at(1).club, QStringLiteral("SV \"Turm\" Bergedorf"));
    QCOMPARE(a.at(1).elo, 1950);
    QCOMPARE(a.at(1).title, QStringLiteral("WFM"));

    const QString plain = QStringLiteral("Meier, Karl,SC Ost,1720\nAnna Berg,SC West,1500,1450\n");
    // comma separated and "Last, First" in quotes is needed then; without quotes the
    // name splits: only check the second line
    const QVector<Participant> b = parseParticipantsCsv(QStringLiteral("Anna Berg\tSC West\t1500\t1450\n"));
    QCOMPARE(int(b.size()), 1);
    QCOMPARE(b.at(0).name, QStringLiteral("Anna Berg"));
    QCOMPARE(b.at(0).club, QStringLiteral("SC West"));
    QCOMPARE(b.at(0).elo, 1500);
    QCOMPARE(b.at(0).dwz, 1450);
    Q_UNUSED(plain)
    const QVector<Participant> c = parseParticipantsCsv(QStringLiteral("Name;Club\n\"Meier, Karl\";SC Ost\n"));
    QCOMPARE(c.at(0).name, QStringLiteral("Karl Meier"));
}

void TestEvents::reportHtml()
{
    Event e = createWith(QStringLiteral("Report <test>"), Type::Swiss, ids(5), guests(5), false, 3, false, 0, 0);
    playRound(e);
    const QString html = htmlReport(e);
    QVERIFY(html.contains(QStringLiteral("Report &lt;test&gt;")));
    QVERIFY(html.contains(QStringLiteral("Player 3")));
    const QString round = roundHtml(e, 2);
    QVERIFY(round.contains(QStringLiteral("Player 1")));
    const QString csv = standingsCsv(e);
    QCOMPARE(int(csv.count(QStringLiteral("\r\n"))), 6);
    const QString file = QDir::temp().filePath(QStringLiteral("tst_events_report.pdf"));
    QFile::remove(file);
    QVERIFY(writePdf(html, file));
    QVERIFY(QFileInfo(file).size() > 1000);
    QFile::remove(file);
}

QTEST_MAIN(TestEvents)
#include "tst_events.moc"
