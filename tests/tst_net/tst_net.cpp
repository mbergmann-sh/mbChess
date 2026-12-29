// SPDX-License-Identifier: GPL-3.0-or-later
// Tests of the net library: FICS lines and a whole FICS game against a fake server.
#include <chesscore/notation.h>
#include <net/club.h>
#include <net/fics.h>
#include <net/lan.h>
#include <net/lichess.h>

#include <QJsonDocument>
#include <QJsonObject>

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>

// Qt 5 needs this for QSignalSpy::value<Result>() (Qt 6 registers it by itself)
Q_DECLARE_METATYPE(mbc::Result)

using namespace mbc;
using namespace mbc::net;

namespace {
const char *const kStart12 =
    "<12> rnbqkbnr pppppppp -------- -------- -------- -------- PPPPPPPP RNBQKBNR W -1 1 1 1 1 0 7 GuestTEST GuestB 1 5 3 39 39 "
    "300000 300000 1 none (0:00.000) none 0 0 0";
const char *const kAfterE4 =
    "<12> rnbqkbnr pppppppp -------- -------- ----P--- -------- PPPP-PPP RNBQKBNR B 4 1 1 1 1 0 7 GuestTEST GuestB -1 5 3 39 39 "
    "300000 300000 1 P/e2-e4 (0:00.000) e4 0 1 0";
const char *const kAfterE5 =
    "<12> rnbqkbnr pppp-ppp -------- ----p--- ----P--- -------- PPPP-PPP RNBQKBNR W 4 1 1 1 1 0 7 GuestTEST GuestB 1 5 3 39 39 "
    "301000 298500 2 P/e7-e5 (0:01.500) e5 0 1 0";

// The server's side of a FICS connection
class FakeFics : public QObject
{
public:
    QTcpServer server;
    QTcpSocket *client = nullptr;
    QStringList received;
    FakeFics()
    {
        server.listen(QHostAddress::LocalHost);
        connect(&server, &QTcpServer::newConnection, this, [this] {
            client = server.nextPendingConnection();
            connect(client, &QTcpSocket::readyRead, this, [this] {
                while (client->canReadLine())
                    received << QString::fromLatin1(client->readLine()).trimmed();
            });
            // telnet "will echo" before the prompt, as FICS does it
            client->write("\xff\xfb\x01Welcome to the fake FICS\n\rlogin: ");
        });
    }
    void send(const QByteArray &text) { client->write(text + "\n\r"); }
    bool waitFor(const QString &line, int ms = 3000)
    {
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < ms) {
            if (received.contains(line))
                return true;
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        }
        return received.contains(line);
    }
};
} // namespace

class TestNet : public QObject
{
    Q_OBJECT
private slots:
    void style12();
    void style12EnPassantAndCastling();
    void seekInfo();
    void moveBetween();
    void ficsGame();
    void ndjson();
    void lichessResults();
    void lichessTournaments();
    void lanGame();
    void lanWrongCode();
    void lanVideo();
    void clubMerge();
    void clubServerClients();
    void clubTakeover();
};

void TestNet::style12()
{
    Style12 s;
    QVERIFY(parseStyle12(QLatin1String(kAfterE4), &s));
    QCOMPARE(s.gameNumber, 7);
    QCOMPARE(s.white, QStringLiteral("GuestTEST"));
    QCOMPARE(s.relation, -1);
    QCOMPARE(s.initialMinutes, 5);
    QCOMPARE(s.incrementSec, 3);
    QCOMPARE(s.whiteMs, 300000);
    QCOMPARE(s.position.toFen(), QStringLiteral("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1"));
    QCOMPARE(s.prettyMove, QStringLiteral("e4"));
    QVERIFY(!parseStyle12(QStringLiteral("<12> nonsense"), &s));
}

void TestNet::style12EnPassantAndCastling()
{
    // White may take e.p. on d6; only Black's king side castling is left
    Style12 s;
    QVERIFY(parseStyle12(QStringLiteral("<12> r---k--r ppp--ppp -------- ---pP--- -------- -------- PPPP-PPP R---K--R W 3 0 0 1 0 0 9 a b 1 5 0 30 30 "
                                        "1000 1000 10 P/d7-d5 (0:00) d5 0 1 0"),
                         &s));
    QCOMPARE(s.position.toFen(), QStringLiteral("r3k2r/ppp2ppp/8/3pP3/8/8/PPPP1PPP/R3K2R w k d6 0 10"));
}

void TestNet::seekInfo()
{
    Offer o;
    QVERIFY(parseSeekInfo(QStringLiteral("<s> 8 w=visar ti=02 rt=2194  t=4 i=2 r=r tp=blitz c=W rr=0-9999 a=t f=f"), &o));
    QCOMPARE(o.id, QStringLiteral("8"));
    QCOMPARE(o.player, QStringLiteral("visar"));
    QCOMPARE(o.rating, 2194);
    QCOMPARE(o.baseMs, 240000);
    QCOMPARE(o.incrementMs, 2000);
    QVERIFY(o.rated);
    QCOMPARE(o.color, QStringLiteral("white"));
    QVERIFY(parseSeekInfo(QStringLiteral("<s> 9 w=GuestX ti=01 rt=0P t=15 i=0 r=u tp=standard c=? rr=0-9999 a=t f=f"), &o));
    QVERIFY(!o.rated);
    QVERIFY(o.color.isEmpty());
    QVERIFY(!parseSeekInfo(QStringLiteral("<s> 10 w=x ti=00 rt=1500 t=3 i=0 r=r tp=suicide c=? rr=0-9999 a=t f=f"), &o));
}

void TestNet::moveBetween()
{
    Position a = Position::startPosition();
    Position b;
    QVERIFY(b.setFromFen(QStringLiteral("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1")));
    QCOMPARE(toUci(net::moveBetween(a, b)), QStringLiteral("e2e4"));
    QVERIFY(net::moveBetween(b, a).isNull());
    QCOMPARE(toUci(parseUciLenient(Position::startPosition(), QStringLiteral("e2e4"))), QStringLiteral("e2e4"));
    Position c;
    QVERIFY(c.setFromFen(QStringLiteral("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1")));
    QCOMPARE(toUci(parseUciLenient(c, QStringLiteral("e1h1"))), QStringLiteral("e1g1"));
}

void TestNet::ficsGame()
{
    FakeFics fake;
    FicsClient fics;
    qRegisterMetaType<mbc::Result>(); // Qt 5: for the spy of gameEnded
    QSignalSpy started(&fics, &Session::gameStarted);
    QSignalSpy moves(&fics, &Session::movesChanged);
    QSignalSpy ended(&fics, &Session::gameEnded);
    QSignalSpy clocks(&fics, &Session::clocksChanged);
    QSignalSpy offers(&fics, &Session::offersChanged);
    fics.connectToServer(QStringLiteral("127.0.0.1"), fake.server.serverPort(), QString(), QString());
    QVERIFY(fake.waitFor(QStringLiteral("guest")));
    fake.client->write("Press return to enter the server as \"GuestTEST\":");
    QVERIFY(fake.waitFor(QString()));
    fake.send("**** Starting FICS session as GuestTEST(U) ****");
    QVERIFY(fake.waitFor(QStringLiteral("set style 12")));
    QTRY_COMPARE(fics.state(), Session::State::Online);
    QCOMPARE(fics.userName(), QStringLiteral("GuestTEST"));
    QVERIFY(fake.received.contains(QStringLiteral("iset seekinfo 1")));

    // seeks and a challenge
    fake.send("fics% <s> 12 w=Somebody ti=00 rt=1650 t=5 i=0 r=u tp=blitz c=? rr=0-9999 a=t f=f");
    fake.send("<s> 13 w=Other ti=00 rt=1700 t=2 i=12 r=u tp=wild/fr c=? rr=0-9999 a=t f=f");
    QTRY_COMPARE(fics.offers().size(), 1);
    fake.send("<sr> 12");
    QTRY_COMPARE(fics.offers().size(), 0);
    fake.send("Challenge: GuestB (----) GuestTEST (----) unrated blitz 5 3.");
    QTRY_COMPARE(fics.offers().size(), 1);
    QVERIFY(fics.offers().at(0).challenge);
    fics.acceptOffer(QStringLiteral("GuestB"));
    QVERIFY(fake.waitFor(QStringLiteral("accept GuestB")));

    // the game
    fake.send("Creating: GuestTEST (++++) GuestB (++++) unrated blitz 5 3");
    fake.send("{Game 7 (GuestTEST vs. GuestB) Creating unrated blitz match.}");
    fake.send(kStart12);
    QTRY_COMPARE(started.count(), 1);
    const GameStart g = started.at(0).at(0).value<GameStart>();
    QCOMPARE(g.localColor, White);
    QCOMPARE(g.black, QStringLiteral("GuestB"));
    QCOMPARE(g.baseMs, 300000);
    QCOMPARE(g.incrementMs, 3000);
    QVERIFY(g.startFen.isEmpty());
    QVERIFY(fics.inGame());
    QVERIFY(fics.offers().isEmpty());

    fics.sendMove(QStringLiteral("e2e4"));
    QVERIFY(fake.waitFor(QStringLiteral("e4")));
    QCOMPARE(fics.moves(), QStringList{ QStringLiteral("e2e4") });
    fake.send(kAfterE4); // the server confirms
    fake.send(kAfterE5); // and the opponent answers
    QTRY_COMPARE(fics.moves(), (QStringList{ QStringLiteral("e2e4"), QStringLiteral("e7e5") }));
    QTRY_VERIFY(!clocks.isEmpty());
    QCOMPARE(clocks.last().at(0).toLongLong(), 301000);
    QCOMPARE(clocks.last().at(1).toLongLong(), 298500);

    // an illegal move is taken back
    fics.sendMove(QStringLiteral("g1f3"));
    QVERIFY(fake.waitFor(QStringLiteral("Nf3")));
    QCOMPARE(fics.moves().size(), 3);
    fake.send("Illegal move (Nf3).");
    QTRY_COMPARE(fics.moves().size(), 2);

    // our move is on its way and the server repeats the board before it: the move stays
    fics.sendMove(QStringLiteral("g1f3"));
    QVERIFY(fake.waitFor(QStringLiteral("Nf3")));
    fake.send(kAfterE5);
    fake.send("GuestB tells you: hi");
    QTest::qWait(200);
    QCOMPARE(fics.moves().size(), 3);
    fake.send("Illegal move (Nf3).");
    QTRY_COMPARE(fics.moves().size(), 2);

    // a take back by the server (back to the start position)
    fake.send(kStart12);
    QTRY_COMPARE(fics.moves().size(), 0);

    QSignalSpy draw(&fics, &Session::drawOffered);
    fake.send("GuestB offers you a draw.");
    QTRY_COMPARE(draw.count(), 1);
    fics.resign();
    QVERIFY(fake.waitFor(QStringLiteral("resign")));
    fake.send("{Game 7 (GuestTEST vs. GuestB) GuestTEST resigns} 0-1");
    QTRY_COMPARE(ended.count(), 1);
    QCOMPARE(ended.at(0).at(0).value<Result>(), Result::BlackWins);
    QVERIFY(!fics.inGame());
    QVERIFY(fics.canRematch());
}

void TestNet::ndjson()
{
    NdjsonReader r;
    QVERIFY(r.feed("{\"type\":\"gameSta").isEmpty());
    const QVector<QJsonObject> a = r.feed("rt\",\"n\":1}\n\n\n{\"type\":\"x\"}\n{\"half");
    QCOMPARE(a.size(), 2);
    QCOMPARE(a.at(0).value(QLatin1String("type")).toString(), QStringLiteral("gameStart"));
    QCOMPARE(a.at(0).value(QLatin1String("n")).toInt(), 1);
    QCOMPARE(a.at(1).value(QLatin1String("type")).toString(), QStringLiteral("x"));
    QCOMPARE(r.feed("\":true}\n").size(), 1);
}

void TestNet::lichessResults()
{
    QCOMPARE(lichessResult(QStringLiteral("mate"), QStringLiteral("white")), Result::WhiteWins);
    QCOMPARE(lichessResult(QStringLiteral("resign"), QStringLiteral("black")), Result::BlackWins);
    QCOMPARE(lichessResult(QStringLiteral("draw"), QString()), Result::Draw);
    QCOMPARE(lichessResult(QStringLiteral("stalemate"), QString()), Result::Draw);
    QCOMPARE(lichessResult(QStringLiteral("aborted"), QString()), Result::Unknown);
    QCOMPARE(lichessResult(QStringLiteral("outoftime"), QString()), Result::Draw);
}

void TestNet::lichessTournaments()
{
    const QByteArray json = R"({"created":[
        {"id":"r1","fullName":"Hourly Rapid Arena","clock":{"limit":600,"increment":0},"minutes":57,"rated":true,
         "status":10,"nbPlayers":12,"variant":{"key":"standard"},"startsAt":1764400000000,"finishesAt":1764403420000},
        {"id":"z1","fullName":"Crazyhouse","clock":{"limit":180,"increment":0},"variant":{"key":"crazyhouse"}},
        {"id":"p1","fullName":"Thematic","clock":{"limit":180,"increment":0},"variant":{"key":"standard"},"position":{"eco":"B20"}}],
      "started":[{"id":"b1","fullName":"Hourly Blitz Arena","clock":{"limit":180,"increment":2},"rated":false,
         "status":20,"nbPlayers":243,"variant":{"key":"standard"}}],"finished":[{"id":"f1"}]})";
    const QVector<mbc::net::LichessTournament> list = mbc::net::parseLichessTournaments(QJsonDocument::fromJson(json).object());
    QCOMPARE(list.size(), 2); // no variants, no thematic, no finished ones
    QCOMPARE(list.at(0).id, QStringLiteral("b1")); // running first
    QVERIFY(list.at(0).started);
    QCOMPARE(list.at(0).minutes, 3);
    QCOMPARE(list.at(0).incrementSec, 2);
    QVERIFY(!list.at(0).rated);
    QCOMPARE(list.at(1).name, QStringLiteral("Hourly Rapid Arena"));
    QCOMPARE(list.at(1).players, 12);
    QVERIFY(!list.at(1).started);
    QCOMPARE(list.at(1).startsAt.toMSecsSinceEpoch(), qint64(1764400000000));
}

void TestNet::lanGame()
{
    qRegisterMetaType<mbc::Result>();
    using namespace mbc::net;
    LanSession host, guest;
    LanOffer offer;
    offer.name = QStringLiteral("Micha");
    offer.hostColor = QStringLiteral("white");
    offer.minutes = 5;
    offer.incrementSec = 2;
    QString error;
    QVERIFY2(host.startHost(0, offer, &error), qPrintable(error));
    QVERIFY(host.port() > 0);
    QCOMPARE(host.joinCode().size(), 5);
    QSignalSpy hostStart(&host, &Session::gameStarted), guestStart(&guest, &Session::gameStarted);
    guest.join(QStringLiteral("127.0.0.1"), host.port(), host.joinCode().toLower(), QStringLiteral("Anna"),
               QStringLiteral("Stockfish"));
    QTRY_COMPARE(guestStart.count(), 1);
    QCOMPARE(hostStart.count(), 1);
    const GameStart g = guestStart.at(0).at(0).value<GameStart>();
    QCOMPARE(g.localColor, mbc::Black);
    QCOMPARE(g.white, QStringLiteral("Micha"));
    QCOMPARE(g.black, QStringLiteral("Stockfish (Anna)"));
    QCOMPARE(g.baseMs, qint64(300000));
    QCOMPARE(g.incrementMs, qint64(2000));
    QVERIFY(host.inGame() && guest.inGame());

    // moves with clocks
    QSignalSpy guestClocks(&guest, &Session::clocksChanged);
    QList<QPair<int, mbc::Evaluation>> guestEvals, hostEvals;
    connect(&guest, &mbc::net::LanSession::peerEvaluation, this,
            [&guestEvals](int ply, const mbc::Evaluation &e) { guestEvals.append({ ply, e }); });
    connect(&host, &mbc::net::LanSession::peerEvaluation, this,
            [&hostEvals](int ply, const mbc::Evaluation &e) { hostEvals.append({ ply, e }); });
    host.setClocks(301000, 300000);
    mbc::Evaluation eval;
    eval.valid = true;
    eval.value = 35;
    eval.depth = 18;
    host.setMoveEvaluation(eval); // the engine's evaluation goes with the move
    host.sendMove(QStringLiteral("e2e4"));
    QTRY_COMPARE(guest.moves(), QStringList{ QStringLiteral("e2e4") });
    QTRY_VERIFY(!guestClocks.isEmpty());
    QCOMPARE(guestClocks.last().at(0).toLongLong(), qint64(301000));
    QTRY_COMPARE(guestEvals.size(), 1);
    QCOMPARE(guestEvals.at(0).first, 1);
    QVERIFY(guestEvals.at(0).second.valid && !guestEvals.at(0).second.mate);
    QCOMPARE(guestEvals.at(0).second.value, 35);
    QCOMPARE(guestEvals.at(0).second.depth, 18);
    guest.sendMove(QStringLiteral("e7e5")); // a human: no evaluation
    QTRY_COMPARE(host.moves().size(), 2);
    mbc::Evaluation mate;
    mate.valid = mate.mate = true;
    mate.value = -3; // Black mates in 3
    guest.setClocks(300000, 300000);
    host.sendMove(QStringLiteral("g1f3")); // evaluation was reset by the last sendMove
    QTRY_COMPARE(guest.moves().size(), 3);
    guest.setMoveEvaluation(mate);
    guest.sendMove(QStringLiteral("b8c6"));
    QTRY_COMPARE(hostEvals.size(), 1);
    QCOMPARE(hostEvals.at(0).first, 4);
    QVERIFY(hostEvals.at(0).second.mate);
    QCOMPARE(hostEvals.at(0).second.value, -3);
    QCOMPARE(guestEvals.size(), 1);

    // draw offered and declined, then accepted
    QSignalSpy hostDraw(&host, &Session::drawOffered);
    guest.offerDraw();
    QTRY_COMPARE(hostDraw.count(), 1);
    host.declineDraw();
    QSignalSpy guestEnd(&guest, &Session::gameEnded), hostEnd(&host, &Session::gameEnded);
    // the offer stays open while an engine moves for the host, a move of a human refuses it
    guest.offerDraw();
    QTRY_COMPARE(hostDraw.count(), 2);
    QVERIFY(host.drawOfferOpen());
    host.sendMove(QStringLiteral("f1b5"));
    QVERIFY(!host.drawOfferOpen());
    QTRY_COMPARE(guest.moves().size(), 5);
    guest.sendMove(QStringLiteral("a7a6"));
    QTRY_COMPARE(host.moves().size(), 6);
    host.setEnginePlays(true);
    guest.offerDraw();
    QTRY_COMPARE(hostDraw.count(), 3);
    host.sendMove(QStringLiteral("b5a4"));
    QTRY_COMPARE(guest.moves().size(), 7);
    QVERIFY(host.drawOfferOpen());
    host.offerDraw(); // = accept
    QTRY_COMPARE(guestEnd.count(), 1);
    QCOMPARE(guestEnd.at(0).at(0).value<mbc::Result>(), mbc::Result::Draw);
    QCOMPARE(hostEnd.count(), 1);

    // rematch: colours swap
    QVERIFY(host.canRematch());
    QSignalSpy hostAsked(&host, &LanSession::rematchRequested), guestAsked(&guest, &LanSession::rematchRequested);
    QVERIFY(!host.rematchOffered());
    guest.rematch();
    QTRY_COMPARE(hostAsked.count(), 1);
    QVERIFY(host.rematchOffered());
    QVERIFY(!host.inGame());
    host.rematch();
    QTRY_COMPARE(guestStart.count(), 2);
    QVERIFY(!host.rematchOffered());
    QVERIFY(!guest.rematchOffered());
    QCOMPARE(guestAsked.count(), 0); // it had asked itself
    QCOMPARE(guestStart.at(1).at(0).value<GameStart>().localColor, mbc::White);
    QTRY_VERIFY(host.inGame());

    // resign
    guest.resign();
    QTRY_COMPARE(hostEnd.count(), 2);
    QCOMPARE(hostEnd.at(1).at(0).value<mbc::Result>(), mbc::Result::BlackWins); // the guest had White

    // the guest leaves: the host waits for the next one
    guest.disconnectFromServer();
    QTRY_VERIFY(!host.hasPeer());
    QCOMPARE(host.state(), Session::State::Online);
}

void TestNet::lanWrongCode()
{
    using namespace mbc::net;
    LanSession host, guest;
    LanOffer offer;
    offer.name = QStringLiteral("Micha");
    QVERIFY(host.startHost(0, offer));
    QSignalSpy errors(&guest, &Session::errorOccurred);
    guest.join(QStringLiteral("127.0.0.1"), host.port(), QStringLiteral("WRONG"), QStringLiteral("Anna"), QString());
    QTRY_COMPARE(errors.count(), 1);
    QVERIFY(errors.at(0).at(0).toString().contains(QStringLiteral("code")));
    QTRY_COMPARE(guest.state(), Session::State::Disconnected);
    QVERIFY(!host.inGame());

    // someone who connects and says nothing keeps the place for a few seconds only
    QTcpSocket silent;
    silent.connectToHost(QHostAddress::LocalHost, host.port());
    QVERIFY(silent.waitForConnected(2000));
    QTRY_COMPARE_WITH_TIMEOUT(silent.state(), QAbstractSocket::UnconnectedState, 13000);
    LanSession second;
    second.join(QStringLiteral("127.0.0.1"), host.port(), host.joinCode(), QStringLiteral("Anna"), QString());
    QTRY_VERIFY(second.inGame());
}

void TestNet::lanVideo()
{
    using namespace mbc::net;
    LanSession host, guest;
    LanOffer offer;
    offer.name = QStringLiteral("Micha");
    QVERIFY(host.startHost(0, offer));
    QSignalSpy guestStart(&guest, &Session::gameStarted);
    guest.join(QStringLiteral("127.0.0.1"), host.port(), host.joinCode(), QStringLiteral("Anna"), QString());
    QTRY_COMPARE(guestStart.count(), 1);
    QVERIFY(host.peerSupportsVideo() && guest.peerSupportsVideo());
    QVERIFY(!host.sendVideoFrame("x")); // camera off: nothing is sent

    QSignalSpy camOn(&guest, &LanSession::peerCameraChanged), frames(&guest, &LanSession::videoFrameReceived);
    host.setCameraOn(true);
    QTRY_COMPARE(camOn.count(), 1);
    QVERIFY(guest.peerCameraOn());
    // binary data with newlines in it, then a move: the line protocol goes on after the picture
    QByteArray picture(30000, '\0');
    for (int i = 0; i < picture.size(); ++i)
        picture[i] = char(i % 251);
    QVERIFY(host.sendVideoFrame(picture));
    host.sendMove(QStringLiteral("e2e4"));
    QTRY_COMPARE(frames.count(), 1);
    QCOMPARE(frames.at(0).at(0).toByteArray(), picture);
    QTRY_COMPARE(guest.moves(), QStringList{ QStringLiteral("e2e4") });

    host.setCameraOn(false);
    QTRY_COMPARE(camOn.count(), 2);
    QVERIFY(!guest.peerCameraOn());
}

// ---------------------------------------------------------------------------
// club server

namespace {
mbc::net::ClubItem clubItem(const QString &uid, qint64 modified, const QString &by, const QString &value)
{
    mbc::net::ClubItem i;
    i.kind = QStringLiteral("member");
    i.uid = uid;
    i.modified = modified;
    i.by = by;
    i.data.insert(QStringLiteral("v"), value);
    return i;
}
QString clubValue(const mbc::net::ClubStore &s, const QString &uid)
{
    const mbc::net::ClubItem *i = s.find(QStringLiteral("member"), uid);
    return i ? i->data.value(QStringLiteral("v")).toString() : QString();
}
} // namespace

void TestNet::clubMerge()
{
    using namespace mbc::net;
    ClubStore a, b;
    // the later change wins, in any order; equal times: the larger computer id
    const QVector<ClubItem> changes{ clubItem("u1", 100, "A", "old"), clubItem("u1", 200, "B", "new"),
                                     clubItem("u2", 50, "A", "a"), clubItem("u2", 50, "B", "b") };
    for (const ClubItem &i : changes)
        a.merge(i, false);
    for (int k = int(changes.size()) - 1; k >= 0; --k)
        b.merge(changes.at(k), false);
    QCOMPARE(clubValue(a, "u1"), QStringLiteral("new"));
    QCOMPARE(clubValue(b, "u1"), QStringLiteral("new"));
    QCOMPARE(clubValue(a, "u2"), QStringLiteral("b"));
    QCOMPARE(clubValue(b, "u2"), QStringLiteral("b"));
    // a local change is always later than the stored one, even if that came from a clock ahead
    const qint64 future = QDateTime::currentMSecsSinceEpoch() + 3600000;
    a.merge(clubItem("u3", future, "Z", "future"), false);
    ClubItem &mine = a.setLocal(QStringLiteral("member"), "u3", QJsonObject{ { "v", "mine" } }, false, "A", false);
    QVERIFY(mine.modified > future);
    QVERIFY(mine.dirty);
    QCOMPARE(a.dirty().size(), 1);
    // a deletion is a version too
    a.setLocal(QStringLiteral("member"), "u1", QJsonObject(), true, "A", false);
    QCOMPARE(a.count(QStringLiteral("member")), 2);
    QVERIFY(b.merge(*a.find(QStringLiteral("member"), "u1"), false));
    QVERIFY(b.find(QStringLiteral("member"), "u1")->deleted);
    // file round trip keeps the book-keeping
    a.find(QStringLiteral("member"), "u2")->local.insert(QStringLiteral("id"), QStringLiteral("p7"));
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("club/store.json"));
    QVERIFY(a.save(file));
    ClubStore c;
    QVERIFY(c.load(file));
    QCOMPARE(c.items().size(), a.items().size());
    QCOMPARE(c.find(QStringLiteral("member"), "u2")->local.value(QStringLiteral("id")).toString(), QStringLiteral("p7"));
    QCOMPARE(c.dirty().size(), 2);
    QVERIFY(clubToken("SC Springer", "x") == clubToken(" sc springer ", "x"));
    QVERIFY(clubToken("SC Springer", "x") != clubToken("SC Springer", "y"));
}

void TestNet::clubServerClients()
{
    using namespace mbc::net;
    const QString token = clubToken(QStringLiteral("Testclub"), QString());
    ClubStore serverStore, s1, s2;
    serverStore.startServerEpoch(QStringLiteral("e1"));
    serverStore.setLocal(QStringLiteral("member"), "srv", QJsonObject{ { "v", "server" } }, false, "S", true);
    ClubServer server(&serverStore);
    QVERIFY(server.listen(0, token, "S", "server-pc"));
    QSignalSpy changed(&server, &ClubServer::storeChanged);

    s1.setLocal(QStringLiteral("member"), "c1", QJsonObject{ { "v", "one" } }, false, "C1", false);
    ClubClient c1(&s1), c2(&s2);
    QSignalSpy synced1(&c1, &ClubClient::synced), synced2(&c2, &ClubClient::synced);
    c1.connectToServer(QStringLiteral("127.0.0.1"), server.port(), token, "C1", "pc1");
    QTRY_COMPARE(synced1.count(), 1);
    QCOMPARE(clubValue(s1, "srv"), QStringLiteral("server"));
    QCOMPARE(clubValue(serverStore, "c1"), QStringLiteral("one"));
    QCOMPARE(s1.dirty().size(), 0);
    QCOMPARE(changed.count(), 1);

    c2.connectToServer(QStringLiteral("127.0.0.1"), server.port(), token, "C2", "pc2");
    QTRY_COMPARE(synced2.count(), 1);
    QCOMPARE(clubValue(s2, "c1"), QStringLiteral("one"));
    QCOMPARE(server.clientCount(), 2);

    // a change on client 2 reaches client 1 by itself ("changed")
    s2.setLocal(QStringLiteral("member"), "c1", QJsonObject{ { "v", "edited" } }, false, "C2", false);
    c2.sync();
    QTRY_COMPARE(clubValue(s1, "c1"), QStringLiteral("edited"));

    // offline: changes wait and go out at the next connection
    c1.disconnectFromServer();
    s1.setLocal(QStringLiteral("member"), "off", QJsonObject{ { "v", "offline" } }, false, "C1", false);
    QCOMPARE(s1.dirty().size(), 1);
    const int before = int(synced1.count());
    c1.connectToServer(QStringLiteral("127.0.0.1"), server.port(), token, "C1", "pc1");
    QTRY_VERIFY(synced1.count() > before);
    QTRY_COMPARE(clubValue(s2, "off"), QStringLiteral("offline"));
    QCOMPARE(s1.dirty().size(), 0);

    // another club (or password) is refused
    ClubStore s3;
    ClubClient c3(&s3);
    QSignalSpy refused(&c3, &ClubClient::refused);
    c3.connectToServer(QStringLiteral("127.0.0.1"), server.port(), clubToken(QStringLiteral("Other"), QString()), "C3", "pc3");
    QTRY_COMPARE(refused.count(), 1);
    QCOMPARE(refused.first().first().toString(), QStringLiteral("club"));
    QCOMPARE(s3.items().size(), 0);
}

void TestNet::clubTakeover()
{
    using namespace mbc::net;
    // client 1 becomes the new server: it has everything, and the other client pushes all
    // it has to the new server (the new epoch), so nothing of the old server is lost
    const QString token = clubToken(QStringLiteral("Testclub"), QString());
    ClubStore oldStore, s1, s2;
    oldStore.startServerEpoch(QStringLiteral("old"));
    ClubServer oldServer(&oldStore);
    QVERIFY(oldServer.listen(0, token, "S", "old-pc"));
    s1.setLocal(QStringLiteral("member"), "a", QJsonObject{ { "v", "a" } }, false, "C1", false);
    s2.setLocal(QStringLiteral("member"), "b", QJsonObject{ { "v", "b" } }, false, "C2", false);
    {
        ClubClient c1(&s1), c2(&s2);
        QSignalSpy y1(&c1, &ClubClient::synced), y2(&c2, &ClubClient::synced);
        c1.connectToServer(QStringLiteral("127.0.0.1"), oldServer.port(), token, "C1", "pc1");
        QTRY_COMPARE(y1.count(), 1);
        c2.connectToServer(QStringLiteral("127.0.0.1"), oldServer.port(), token, "C2", "pc2");
        QTRY_COMPARE(y2.count(), 1);
    }
    oldServer.close(); // broken
    // client 2 changed something while the old server was gone
    s2.setLocal(QStringLiteral("member"), "late", QJsonObject{ { "v", "late" } }, false, "C2", false);

    s1.startServerEpoch(QStringLiteral("new"));
    ClubServer newServer(&s1);
    QVERIFY(newServer.listen(0, token, "C1", "pc1"));
    ClubClient c2(&s2);
    QSignalSpy y2(&c2, &ClubClient::synced);
    c2.connectToServer(QStringLiteral("127.0.0.1"), newServer.port(), token, "C2", "pc2");
    QTRY_COMPARE(y2.count(), 1);
    QCOMPARE(clubValue(s1, "a"), QStringLiteral("a"));
    QCOMPARE(clubValue(s1, "b"), QStringLiteral("b"));
    QCOMPARE(clubValue(s1, "late"), QStringLiteral("late"));
    QCOMPARE(s2.serverEpoch(), QStringLiteral("new"));
    QCOMPARE(s2.items().size(), 3);
}

QTEST_GUILESS_MAIN(TestNet)
#include "tst_net.moc"
