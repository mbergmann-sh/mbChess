// SPDX-License-Identifier: GPL-3.0-or-later
#include <book/bookbuilder.h>
#include <book/ctgbook.h>
#include <book/openings.h>
#include <book/openingtree.h>
#include <book/polyglot.h>
#include <chesscore/notation.h>

#include <QtTest>

using namespace mbc;
using namespace mbc::book;

class TestBook : public QObject
{
    Q_OBJECT
private slots:
    void keys_data();
    void keys();
    void bookMoves();
    void castlingEncoding();
    void openings();
    void builder();
    void openingTree();
    void ctgEncoding();
};

void TestBook::keys_data()
{
    // the example keys from the PolyGlot book format description
    QTest::addColumn<QString>("moves");
    QTest::addColumn<quint64>("key");
    QTest::newRow("start") << "" << Q_UINT64_C(0x463b96181691fc9c);
    QTest::newRow("e4") << "e4" << Q_UINT64_C(0x823c9b50fd114196);
    QTest::newRow("e4 d5") << "e4 d5" << Q_UINT64_C(0x0756b94461c50fb0);
    QTest::newRow("e4 d5 e5") << "e4 d5 e5" << Q_UINT64_C(0x662fafb965db29d4);
    QTest::newRow("e4 d5 e5 f5") << "e4 d5 e5 f5" << Q_UINT64_C(0x22a48b5a8e47ff78);
    QTest::newRow("... Ke2") << "e4 d5 e5 f5 Ke2" << Q_UINT64_C(0x652a607ca3f242c1);
    QTest::newRow("... Kf7") << "e4 d5 e5 f5 Ke2 Kf7" << Q_UINT64_C(0x00fdd303c946bdd9);
    QTest::newRow("a4 b5 h4 b4 c4") << "a4 b5 h4 b4 c4" << Q_UINT64_C(0x3c8123ea7b067637);
    QTest::newRow("... bxc3 Ra3") << "a4 b5 h4 b4 c4 bxc3 Ra3" << Q_UINT64_C(0x5c3f9b829b279560);
}

static Position play(const QString &moves)
{
    Position pos = Position::startPosition();
    for (const QString &san : moves.split(QLatin1Char(' '), Qt::SkipEmptyParts))
        pos.makeMove(parseSan(pos, san));
    return pos;
}

void TestBook::keys()
{
    QFETCH(QString, moves);
    QFETCH(quint64, key);
    QCOMPARE(polyglotKey(play(moves)), key);
}

void TestBook::bookMoves()
{
    const Position start = Position::startPosition();
    const Move e4 = parseSan(start, QStringLiteral("e4"));
    const Move d4 = parseSan(start, QStringLiteral("d4"));
    QByteArray data = PolyglotBook::entry(polyglotKey(start), encodeMove(start, e4), 30)
        + PolyglotBook::entry(polyglotKey(start), encodeMove(start, d4), 10);
    PolyglotBook book;
    QVERIFY(book.setData(data));
    const QVector<BookMove> list = book.moves(start);
    QCOMPARE(list.size(), 2);
    QCOMPARE(list.at(0).move, e4);
    QCOMPARE(list.at(0).weight, 30);
    QCOMPARE(book.pick(start, 0), e4);
    QCOMPARE(book.pick(start, 35), d4);
    QVERIFY(book.moves(play(QStringLiteral("e4"))).isEmpty());
    QVERIFY(!book.setData(QByteArray(15, '\0')));
}

void TestBook::castlingEncoding()
{
    const Position pos = play(QStringLiteral("e4 e5 Nf3 Nc6 Bc4 Bc5"));
    const Move castle = parseSan(pos, QStringLiteral("O-O"));
    // e1h1: from e1 (file 4, rank 0), to h1 (file 7, rank 0)
    QCOMPARE(int(encodeMove(pos, castle)), 7 | 4 << 6);
}

void TestBook::openings()
{
    OpeningIndex index;
    const QString tsv = QStringLiteral(
        "eco\tname\tpgn\n"
        "C60\tRuy Lopez\t1. e4 e5 2. Nf3 Nc6 3. Bb5\n"
        "C65\tRuy Lopez: Berlin Defense\t1. e4 e5 2. Nf3 Nc6 3. Bb5 Nf6\n"
        "XXX\tbroken\t1. e4 e9\n");
    QCOMPARE(index.addTsv(tsv), 2);
    QCOMPARE(index.find(play(QStringLiteral("e4 e5 Nf3 Nc6 Bb5"))).eco, QStringLiteral("C60"));
    // a transposition reaches the same position
    QCOMPARE(index.find(play(QStringLiteral("e4 Nc6 Nf3 e5 Bb5 Nf6"))).name, QStringLiteral("Ruy Lopez: Berlin Defense"));
    QVERIFY(!index.find(Position::startPosition()).isValid());
}

void TestBook::builder()
{
    // e4 wins twice, d4 loses twice, c4 is played once only
    const QByteArray pgn =
        "[Event \"a\"]\n[Result \"1-0\"]\n\n1. e4 {comment} e5 (1... c5 2. Nf3) 2. Nf3 $1 Nc6 1-0\n\n"
        "[Event \"b\"]\n[Result \"1-0\"]\n\n1.e4 e5 2.Nf3 d6 1-0\n\n"
        "[Event \"c\"]\n[Result \"0-1\"]\n\n1. d4 d5 0-1\n"
        "[Event \"d\"]\n[Result \"0-1\"]\n\n1. d4 Nf6 0-1\n"
        "[Event \"e\"]\n[Result \"1/2-1/2\"]\n\n1. c4 e5 1/2-1/2\n";
    BookBuilder builder;
    builder.setMinGames(2);
    builder.addPgnText(pgn);
    QCOMPARE(builder.gameCount(), 5);
    QVERIFY2(builder.positionCount() > 0, "no positions");
    PolyglotBook book;
    QVERIFY(book.setData(builder.polyglotData()));
    const Position start = Position::startPosition();
    const QVector<BookMove> moves = book.moves(start);
    QCOMPARE(moves.size(), 1); // d4 scored badly, c4 too rare
    QCOMPARE(toSan(start, moves.at(0).move), QStringLiteral("e4"));
    QCOMPARE(statsFromLearn(moves.at(0).learn).games, 2);
    QCOMPARE(statsFromLearn(moves.at(0).learn).perMille, 1000);
    // Black's reply after 1. e4: e5 (2 games, lost both) is the only one played twice
    const Position afterE4 = play(QStringLiteral("e4"));
    QVERIFY(book.moves(afterE4).isEmpty()); // scored 0 %: left out
    QCOMPARE(book.moves(play(QStringLiteral("e4 e5"))).size(), 1); // Nf3
}

void TestBook::openingTree()
{
    OpeningTree tree;
    tree.addPgnText(QByteArrayLiteral(
        "[White \"A\"]\n[Black \"B\"]\n[WhiteElo \"2000\"]\n[BlackElo \"1800\"]\n[Date \"2020.01.01\"]\n[Result \"1-0\"]\n\n"
        "1. e4 e5 2. Nf3 {comment} Nc6 (2... d6) 3. Bb5 1-0\n\n"
        "[White \"C\"]\n[Black \"D\"]\n[WhiteElo \"2200\"]\n[Date \"2023.05.05\"]\n[Result \"1/2-1/2\"]\n\n"
        "1. e4 c5 1/2-1/2\n\n"
        "[Result \"0-1\"]\n\n1. d4 d5 0-1\n\n"
        "[Result \"*\"]\n\n1. c4 *\n\n"
        "[FEN \"8/8/8/8/8/2k5/8/KQ6 w - - 0 1\"]\n[Result \"1-0\"]\n\n1. Qb2+ 1-0\n"));
    QCOMPARE(tree.gameCount(), 4); // games from a FEN do not count, unfinished ones without result
    const Position start = Position::startPosition();
    const QVector<TreeMove> first = tree.moves(start);
    QCOMPARE(first.size(), 3);
    QCOMPARE(toSan(start, first.at(0).move), QStringLiteral("e4"));
    QCOMPARE(first.at(0).games, 2);
    QCOMPARE(first.at(0).whiteWins, 1);
    QCOMPARE(first.at(0).draws, 1);
    QCOMPARE(first.at(0).averageElo, 2100);
    QCOMPARE(first.at(0).lastYear, 2023);
    QCOMPARE(first.at(1).blackWins + first.at(2).blackWins, 1); // d4 (0-1) and c4 (*), one game each
    const Position afterE4 = start.after(parseSan(start, QStringLiteral("e4")));
    const QVector<TreeMove> replies = tree.moves(afterE4);
    QCOMPARE(replies.size(), 2);
    QCOMPARE(replies.at(0).averageElo + replies.at(1).averageElo, 1800); // e5 by the player with 1800; c5 without rating
    // variations are not counted
    Position p = afterE4.after(parseSan(afterE4, QStringLiteral("e5")));
    p.makeMove(parseSan(p, QStringLiteral("Nf3")));
    QCOMPARE(tree.moves(p).size(), 1);
    QCOMPARE(tree.gamesThrough(p), 1);
}

void TestBook::ctgEncoding()
{
    // ChessBase books store a position with Black to move as the colour-flipped one
    // with White to move: 1. e4 (Black) is the same as 1. Nf3 e6 2. Ng1 e5 (White).
    const QByteArray a = CtgBook::encode(play(QStringLiteral("e4")));
    const QByteArray b = CtgBook::encode(play(QStringLiteral("Nf3 e6 Ng1 e5")));
    QCOMPARE(a, b);
    QCOMPARE(int(uchar(a.at(0)) & 0x1f), a.size());
    QVERIFY(uchar(a.at(0)) & 0x40);              // castling rights present
    QCOMPARE(CtgBook::hash(a), CtgBook::hash(b));
    const QByteArray start = CtgBook::encode(Position::startPosition());
    QVERIFY(start != a);
    QVERIFY(CtgBook::hash(start) != CtgBook::hash(a));
    CtgBook book;
    QString error;
    QVERIFY(!book.open(QStringLiteral("/nonexistent/book.ctg"), &error));
    QVERIFY(!error.isEmpty());
}

QTEST_APPLESS_MAIN(TestBook)
#include "tst_book.moc"
