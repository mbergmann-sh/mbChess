// SPDX-License-Identifier: GPL-3.0-or-later
#include "notationexplain.h"

#include <chesscore/notation.h>
#include <pgn/pgn.h>

#include <QFile>
#include <QtTest>

using namespace mbc;
using namespace notationexplain;

namespace {

Game readGame(const QString &movetext)
{
    const QVector<Game> games = pgn::read(QStringLiteral("[Event \"t\"]\n\n") + movetext + QStringLiteral(" *\n"));
    return games.isEmpty() ? Game() : games.first();
}

QStringList sans(const Game &g, const QVector<Game::NodeId> &ids)
{
    QStringList out;
    for (Game::NodeId id : ids)
        out << g.nodeSan(id);
    return out;
}

} // namespace

class TestNotation : public QObject
{
    Q_OBJECT
private slots:
    void readingOrderFollowsTheBook()
    {
        const Game g = readGame(QStringLiteral("1. e4 e5 (1... c5 2. Nf3 (2. c3) d6) 2. Nf3 Nc6"));
        QCOMPARE(sans(g, readingOrder(g)).join(QLatin1Char(' ')),
                 QStringLiteral("e4 e5 c5 Nf3 c3 d6 Nf3 Nc6"));
    }

    void brackets()
    {
        const Game g = readGame(QStringLiteral("1. e4 e5 (1... c5 2. Nf3 (2. c3)) 2. Nf3 (2. f4 exf4) Nc6"));
        const QVector<Game::NodeId> order = readingOrder(g);
        // e4 e5 c5 Nf3 c3 Nf3 f4 exf4 Nc6
        QCOMPARE(order.size(), 9);
        QVERIFY(!startsVariation(g, order.at(1)));
        QVERIFY(startsVariation(g, order.at(2)));  // (1... c5
        QVERIFY(startsVariation(g, order.at(4)));  // (2. c3
        QCOMPARE(variationsEndingAfter(g, order.at(3)), 0);  // Nf3: c3 still follows
        QCOMPARE(variationsEndingAfter(g, order.at(4)), 2);  // c3))
        QCOMPARE(variationsEndingAfter(g, order.at(7)), 1);  // exf4)
        QCOMPARE(variationsEndingAfter(g, order.at(8)), 0);  // main line
    }

    void writtenMoves()
    {
        Position p = Position::startPosition();
        QCOMPARE(writtenMove(p, QStringLiteral("Nf3"), {}, QStringLiteral("KDTLS")), QStringLiteral("1.Sf3"));
        QCOMPARE(writtenMove(p, QStringLiteral("Nf3"), { 6 }, QString()), QStringLiteral("1.♘f3?!"));
        p.makeMove(parseSan(p, QStringLiteral("e4")));
        QCOMPARE(writtenMove(p, QStringLiteral("e5"), { 1 }, QStringLiteral("KQRBN")), QStringLiteral("1...e5!"));
    }

    void explainsTheParts()
    {
        Position p;
        QVERIFY(p.setFromFen(QStringLiteral("rnbqkb1r/ppp2ppp/4pn2/3p2B1/2PP4/2N5/PP2PPPP/R2QKBNR b KQkq - 3 4")));
        const QString de = explainSan(p, QStringLiteral("Nbd7"), QStringLiteral("KDTLS"), QStringLiteral("de"));
        QVERIFY2(de.contains(QStringLiteral("4...")), qPrintable(de));
        QVERIFY(de.contains(QStringLiteral("Springer")));
        QVERIFY(de.contains(QStringLiteral("b-Linie")));
        QVERIFY(de.contains(QStringLiteral("<b>S</b>")));
        const QString en = explainSan(p, QStringLiteral("Nbd7"), QStringLiteral("KQRBN"), QStringLiteral("en"));
        QVERIFY(en.contains(QStringLiteral("b-file")));

        QVERIFY(p.setFromFen(QStringLiteral("rnbqkb1r/ppp1pppp/5n2/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 3")));
        const QString ep = explainSan(p, QStringLiteral("exd6"), QStringLiteral("KDTLS"), QStringLiteral("de"));
        QVERIFY2(ep.contains(QStringLiteral("en passant")) && ep.contains(QStringLiteral("d5")), qPrintable(ep));
        QVERIFY(ep.contains(QStringLiteral("e-Linie")));

        QVERIFY(p.setFromFen(QStringLiteral("8/4P1k1/8/8/8/8/5K2/8 w - - 0 1")));
        const QString promo = explainSan(p, QStringLiteral("e8=N+"), QStringLiteral("KDTLS"), QStringLiteral("de"));
        QVERIFY2(promo.contains(QStringLiteral("=S")) && promo.contains(QStringLiteral("Springer"))
                     && promo.contains(QStringLiteral("Schach")),
                 qPrintable(promo));

        QVERIFY(p.setFromFen(QStringLiteral("r3k2r/pppq1ppp/2npbn2/2b1p3/2B1P3/2NPBN2/PPPQ1PPP/R3K2R w KQkq - 0 1")));
        QVERIFY(explainSan(p, QStringLiteral("O-O-O"), QStringLiteral("KQRBN"), QStringLiteral("en")).contains(QStringLiteral("long castling")));
    }

    void evaluations()
    {
        Evaluation e;
        e.valid = true;
        e.value = -70;
        QVERIFY(evaluationMeaning(e, QStringLiteral("de")).contains(QStringLiteral("Schwarz steht etwas besser")));
        e.value = 150;
        QVERIFY(evaluationMeaning(e, QStringLiteral("en")).contains(QStringLiteral("White is clearly better")));
        e.value = 10;
        QVERIFY(evaluationMeaning(e, QStringLiteral("en")).contains(QStringLiteral("equal")));
        e.mate = true;
        e.value = -2;
        QVERIFY(evaluationMeaning(e, QStringLiteral("de")).contains(QStringLiteral("Schwarz setzt in 2 Zügen matt")));
        QCOMPARE(nagMeaning(17, QStringLiteral("en")), QStringLiteral("Black is clearly better"));
    }

    void builtInExamples()
    {
        QFile f(QStringLiteral(":/examples.pgn"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QStringList errors;
        const QVector<Game> games = pgn::read(QString::fromUtf8(f.readAll()), &errors);
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QLatin1Char('\n'))));
        QCOMPARE(games.size(), 5);
        for (Game g : games) {
            QVERIFY(!g.tag(QStringLiteral("Name_de")).isEmpty());
            QVERIFY(!g.tag(QStringLiteral("Name_en")).isEmpty());
            localizeComments(&g, QStringLiteral("de"));
            const QVector<Game::NodeId> order = readingOrder(g);
            QVERIFY(order.size() >= 9);
            for (Game::NodeId id : order) {
                QVERIFY(!g.comment(id).contains(QLatin1String("[%en]")));
                const QString html = explainNode(g, id, QStringLiteral("KDTLS"), QStringLiteral("de"));
                QVERIFY(html.contains(QStringLiteral("<li>")));
            }
        }
        // Legal's mate: 5...Bxd1?? has the evaluation #2 and a variation after it
        Game legal = games.at(1);
        localizeComments(&legal, QStringLiteral("en"));
        const QVector<Game::NodeId> order = readingOrder(legal);
        const QStringList s = sans(legal, order);
        const int bxd1 = s.indexOf(QStringLiteral("Bxd1"));
        QVERIFY(bxd1 > 0);
        QCOMPARE(legal.nags(order.at(bxd1)), QVector<int>({ 4 }));
        QVERIFY(legal.evaluation(order.at(bxd1)).mate);
        QCOMPARE(s.at(bxd1 + 1), QStringLiteral("dxe5"));
        const QString html = explainNode(legal, order.at(bxd1 + 1), QStringLiteral("KQRBN"), QStringLiteral("en"));
        QVERIFY2(html.contains(QStringLiteral("variation")), qPrintable(html));
    }
};

QTEST_MAIN(TestNotation)
#include "tst_notation.moc"
