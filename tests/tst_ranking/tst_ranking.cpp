// SPDX-License-Identifier: GPL-3.0-or-later
#include "ranking.h"

#include <QtTest>

using namespace ranking;

namespace {

Entry entry(const QString &id, const QString &name, int rating, int start = 1200, int rated = 0)
{
    Entry e;
    e.id = id;
    e.name = name;
    e.rating = rating;
    e.startRating = start;
    e.ratedGames = rated;
    return e;
}

Results results(int w, int d, int l)
{
    Results r;
    r.wins = w;
    r.draws = d;
    r.losses = l;
    return r;
}

QStringList ids(const QVector<Row> &rows)
{
    QStringList out;
    for (const Row &r : rows)
        out << r.entry.id;
    return out;
}

} // namespace

class TestRanking : public QObject
{
    Q_OBJECT
private slots:
    void ratingOrderAndSharedRanks()
    {
        const QVector<Entry> list = { entry("p1", "Bert", 1300), entry("p2", "Anna", 1500), entry("p3", "Carl", 1300),
                                      entry("p4", "Dora", 1100) };
        const QVector<Row> rows = rank(list, Criterion::Rating);
        QCOMPARE(ids(rows), (QStringList{ "p2", "p1", "p3", "p4" })); // equal: by name
        QCOMPARE(rows[0].rank, 1);
        QCOMPARE(rows[1].rank, 2);
        QCOMPARE(rows[2].rank, 2);
        QCOMPARE(rows[3].rank, 4);
        QVERIFY(rows[3].ranked);
    }

    void officialWithoutEloAtTheEnd()
    {
        Entry a = entry("p1", "Anna", 1200), b = entry("p2", "Bert", 1200), c = entry("p3", "Carl", 1200);
        a.officialElo = 0;
        b.officialElo = 1700;
        c.officialElo = 1800;
        const QVector<Row> rows = rank({ a, b, c }, Criterion::Official);
        QCOMPARE(ids(rows), (QStringList{ "p3", "p2", "p1" }));
        QVERIFY(!rows[2].ranked);
        QCOMPARE(rows[2].rank, 0);
    }

    void progressCanBeNegative()
    {
        const QVector<Entry> list = { entry("p1", "Anna", 1150, 1200, 5), entry("p2", "Bert", 1260, 1200, 4),
                                      entry("p3", "Carl", 1200, 1200, 0) };
        const QVector<Row> rows = rank(list, Criterion::Progress);
        QCOMPARE(ids(rows), (QStringList{ "p2", "p1", "p3" }));
        QCOMPARE(rows[1].value, -50.0);
        QVERIFY(!rows[2].ranked); // no rated game
        QCOMPARE(valueText(Criterion::Progress, 60), QStringLiteral("+60"));
        QCOMPARE(valueText(Criterion::Progress, 0), QStringLiteral("±0"));
    }

    void pointsPercentAndMinimum()
    {
        Entry a = entry("p1", "Anna", 1200), b = entry("p2", "Bert", 1200), c = entry("p3", "Carl", 1200);
        a.vsPlayers = results(3, 1, 0); // 3.5 of 4
        b.vsPlayers = results(5, 2, 5); // 6 of 12
        c.vsPlayers = results(1, 0, 0); // 1 of 1
        QCOMPARE(ids(rank({ a, b, c }, Criterion::Points)), (QStringList{ "p2", "p1", "p3" }));
        QCOMPARE(ids(rank({ a, b, c }, Criterion::Percent)), (QStringList{ "p3", "p1", "p2" }));
        const QVector<Row> min4 = rank({ a, b, c }, Criterion::Percent, 4);
        QCOMPARE(ids(min4), (QStringList{ "p1", "p2", "p3" }));
        QVERIFY(!min4[2].ranked);
        QCOMPARE(valueText(Criterion::Points, 3.5), QStringLiteral("3½"));
        QCOMPARE(valueText(Criterion::Points, 0.5), QStringLiteral("½"));
        QCOMPARE(valueText(Criterion::Percent, 87.5), QStringLiteral("88 %"));
    }

    void clubs()
    {
        Entry a = entry("p1", "Anna", 1200), b = entry("p2", "Bert", 1200), c = entry("p3", "Carl", 1200);
        a.club = QStringLiteral("SK Nord");
        b.club = QStringLiteral(" sk nord ");
        c.club = QString();
        const QVector<Entry> list = { a, b, c };
        QCOMPARE(ranking::clubs(list), QStringList{ "SK Nord" });
        QCOMPARE(filterClub(list, QStringLiteral("SK Nord")).size(), 2);
        QCOMPARE(filterClub(list, noClubKey()).size(), 1);
        QCOMPARE(filterClub(list, QString()).size(), 3);
    }

    void mergeKeepsTheFresherEntry()
    {
        Entry here = entry("p1", "Anna", 1300, 1200, 5);
        here.active = true;
        Entry newer = entry("p1", "Anna", 1350, 1200, 8);
        Entry other = entry("p1", "Bert", 1250, 1200, 2);
        other.origin = QStringLiteral("PC-2"); // same id on another computer: another player
        const QVector<Entry> merged = merge({ here }, { newer, other });
        QCOMPARE(merged.size(), 2);
        QCOMPARE(merged[0].rating, 1350);
        QVERIFY(merged[0].active);
        QCOMPARE(merged[1].key(), QStringLiteral("PC-2/p1"));
        // an older copy does not replace the entry
        QCOMPARE(merge(merged, { here })[0].rating, 1350);
    }

    void providers()
    {
        QCOMPARE(ranking::providers().size(), 0);
        const int n = addProvider([] { return QVector<Entry>{ entry("x1", "Xaver", 1400) }; });
        QCOMPARE(ranking::providers().size(), 1);
        QCOMPARE(ranking::providers().first()().first().name, QStringLiteral("Xaver"));
        removeProvider(n);
        QCOMPARE(ranking::providers().size(), 0);
    }
};

QTEST_GUILESS_MAIN(TestRanking)
#include "tst_ranking.moc"
