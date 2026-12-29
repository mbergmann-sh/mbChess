// SPDX-License-Identifier: GPL-3.0-or-later
#include "lan.h"

#include <QJsonDocument>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUdpSocket>

#ifndef MBCHESS_VERSION
#define MBCHESS_VERSION "dev"
#endif

namespace mbc::net {

namespace {
constexpr int kProtocolVersion = 1;
constexpr int kPingMs = 10000;
constexpr int kTimeoutMs = 40000;
constexpr int kHelloMs = 10000; // a connection that says nothing must not keep others out for long

QString tcText(int minutes, int inc)
{
    return minutes == 0 && inc == 0 ? QStringLiteral("-") : QStringLiteral("%1+%2").arg(minutes).arg(inc);
}

QString withPlayer(const QString &name, const QString &player)
{
    return player.isEmpty() ? name : QStringLiteral("%1 (%2)").arg(player, name);
}
} // namespace

QByteArray LanSession::encode(const QJsonObject &o)
{
    return QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n';
}

LanSession::LanSession(QObject *parent)
    : Session(parent)
    , m_pingTimer(new QTimer(this))
{
    m_pingTimer->setInterval(kPingMs);
    connect(m_pingTimer, &QTimer::timeout, this, [this] {
        if (!m_socket)
            return;
        if (m_lastData.msecsTo(QDateTime::currentDateTimeUtc()) > kTimeoutMs) {
            peerLost(tr("No answer from %1 any more.").arg(m_peerName.isEmpty() ? tr("the other mbChess") : m_peerName));
            return;
        }
        send({ { QStringLiteral("t"), QStringLiteral("ping") } });
    });
}

LanSession::~LanSession()
{
    if (m_socket)
        m_socket->abort();
}

QString LanSession::makeCode()
{
    // no 0/O, 1/I: easy to read out and type
    static const char letters[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    QString code;
    for (int i = 0; i < 5; ++i)
        code += QLatin1Char(letters[QRandomGenerator::global()->bounded(int(sizeof(letters) - 1))]);
    return code;
}

QStringList LanSession::localAddresses()
{
    QStringList list;
    for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
        if (!(iface.flags() & QNetworkInterface::IsUp) || (iface.flags() & QNetworkInterface::IsLoopBack))
            continue;
        for (const QNetworkAddressEntry &e : iface.addressEntries())
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol)
                list << e.ip().toString();
    }
    return list;
}

bool LanSession::hasPeer() const
{
    return m_socket && m_socket->state() == QAbstractSocket::ConnectedState && m_welcomed;
}

QString LanSession::statusDetail() const
{
    if (m_host && !hasPeer()) {
        const QStringList a = localAddresses();
        return tr("Waiting for an opponent. Address %1, port %2, join code %3.")
            .arg(a.isEmpty() ? tr("(none)") : a.join(QStringLiteral(", ")))
            .arg(m_port)
            .arg(m_code);
    }
    if (hasPeer())
        return tr("Connected with %1.").arg(withPlayer(m_peerName, m_peerPlayer));
    return QString();
}

bool LanSession::startHost(quint16 port, const LanOffer &offer, QString *error)
{
    m_host = true;
    m_offer = offer;
    m_port = port;
    m_code = makeCode();
    m_lastHostColor.clear();
    m_server = new QTcpServer(this);
    if (!m_server->listen(QHostAddress::Any, port)) {
        if (error)
            *error = tr("Port %1 cannot be opened: %2").arg(port).arg(m_server->errorString());
        delete m_server;
        m_server = nullptr;
        return false;
    }
    m_port = m_server->serverPort(); // port 0: any free one (tests)
    connect(m_server, &QTcpServer::newConnection, this, &LanSession::onNewConnection);
    setUserName(offer.name);
    m_udp = new QUdpSocket(this);
    m_announceTimer = new QTimer(this);
    m_announceTimer->setInterval(2000);
    connect(m_announceTimer, &QTimer::timeout, this, &LanSession::announce);
    m_announceTimer->start();
    announce();
    setState(State::Online);
    emit message(statusDetail(), Info);
    return true;
}

void LanSession::announce()
{
    if (!m_udp || !m_server)
        return;
    QJsonObject o{ { QStringLiteral("mbchess"), kProtocolVersion },
                   { QStringLiteral("name"), m_offer.name },
                   { QStringLiteral("player"), m_offer.player },
                   { QStringLiteral("port"), int(m_port) },
                   { QStringLiteral("tc"), tcText(m_offer.minutes, m_offer.incrementSec) },
                   { QStringLiteral("color"), m_offer.hostColor },
                   { QStringLiteral("busy"), hasPeer() },
                   { QStringLiteral("version"), QStringLiteral(MBCHESS_VERSION) } };
    const QByteArray data = QJsonDocument(o).toJson(QJsonDocument::Compact);
    m_udp->writeDatagram(data, QHostAddress::Broadcast, kLanDiscoveryPort);
    // some networks only pass the broadcast address of the interface
    for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
        if (!(iface.flags() & QNetworkInterface::IsUp) || !(iface.flags() & QNetworkInterface::CanBroadcast))
            continue;
        for (const QNetworkAddressEntry &e : iface.addressEntries())
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol && !e.broadcast().isNull())
                m_udp->writeDatagram(data, e.broadcast(), kLanDiscoveryPort);
    }
}

void LanSession::onNewConnection()
{
    while (QTcpSocket *s = m_server->nextPendingConnection()) {
        if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState) {
            s->write(encode({ { QStringLiteral("t"), QStringLiteral("refused") }, { QStringLiteral("reason"), QStringLiteral("busy") } }));
            s->disconnectFromHost();
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            continue;
        }
        attach(s);
    }
}

void LanSession::attach(QTcpSocket *socket)
{
    m_socket = socket;
    m_buffer.clear();
    m_welcomed = false;
    m_started = false;
    m_lastData = QDateTime::currentDateTimeUtc();
    connect(socket, &QTcpSocket::readyRead, this, &LanSession::onReadyRead);
    connect(socket, &QTcpSocket::disconnected, this, [this, socket] {
        if (socket == m_socket)
            peerLost(tr("%1 has left.").arg(m_peerName.isEmpty() ? tr("The other mbChess") : m_peerName));
        socket->deleteLater();
    });
    m_pingTimer->start();
    if (m_host)
        QTimer::singleShot(kHelloMs, socket, [this, socket] {
            if (socket == m_socket && !m_welcomed)
                peerLost(tr("No answer from %1 any more.").arg(tr("the other mbChess")));
        });
}

void LanSession::join(const QString &host, quint16 port, const QString &code, const QString &name, const QString &player)
{
    m_host = false;
    m_port = port;
    m_code = code.trimmed().toUpper();
    m_offer = LanOffer();
    m_offer.name = name;
    m_offer.player = player;
    setUserName(name);
    auto *s = new QTcpSocket(this);
    attach(s);
    connect(s, &QTcpSocket::connected, this, [this, s] {
        setState(State::LoggingIn);
        m_lastData = QDateTime::currentDateTimeUtc();
        s->write(encode({ { QStringLiteral("t"), QStringLiteral("hello") },
                          { QStringLiteral("v"), kProtocolVersion },
                          { QStringLiteral("app"), QStringLiteral("mbChess " MBCHESS_VERSION) },
                          { QStringLiteral("name"), m_offer.name },
                          { QStringLiteral("player"), m_offer.player },
                          { QStringLiteral("video"), 1 },
                          { QStringLiteral("code"), m_code } }));
    });
    connect(s, &QAbstractSocket::errorOccurred, this, [this, s](QAbstractSocket::SocketError e) {
        if (e == QAbstractSocket::RemoteHostClosedError || s != m_socket)
            return;
        emit errorOccurred(tr("Connection to %1: %2").arg(s->peerName(), s->errorString()));
        if (state() == State::Connecting || state() == State::LoggingIn)
            setState(State::Disconnected);
    });
    setState(State::Connecting);
    emit message(tr("Connecting to %1:%2 ...").arg(host).arg(port), Info);
    s->connectToHost(host, port);
}

void LanSession::send(const QJsonObject &o)
{
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState)
        m_socket->write(encode(o));
}

void LanSession::onReadyRead()
{
    if (!m_socket)
        return;
    m_lastData = QDateTime::currentDateTimeUtc();
    m_buffer += m_socket->readAll();
    if (m_buffer.size() > 4 << 20) { // nonsense
        m_socket->abort();
        return;
    }
    int nl;
    for (;;) {
        if (m_binaryLeft > 0) {
            // the bytes of a picture, after its "video" line
            const int take = int(qMin<qint64>(m_binaryLeft, m_buffer.size()));
            m_binary += m_buffer.left(take);
            m_buffer.remove(0, take);
            m_binaryLeft -= take;
            if (m_binaryLeft > 0)
                return; // more to come
            emit videoFrameReceived(m_binary);
            m_binary.clear();
            if (!m_socket)
                return;
            continue;
        }
        if ((nl = m_buffer.indexOf('\n')) < 0)
            break;
        const QByteArray line = m_buffer.left(nl).trimmed();
        m_buffer.remove(0, nl + 1);
        if (line.isEmpty())
            continue;
        const QJsonDocument doc = QJsonDocument::fromJson(line);
        if (doc.isObject())
            onMessage(doc.object());
        if (!m_socket)
            return;
    }
}

void LanSession::onMessage(const QJsonObject &m)
{
    const QString t = m.value(QLatin1String("t")).toString();
    if (t == QLatin1String("ping"))
        return;
    if (!m_welcomed) {
        if (m_host && t == QLatin1String("hello")) {
            const QString code = m.value(QLatin1String("code")).toString().trimmed().toUpper();
            QString reason;
            if (m.value(QLatin1String("v")).toInt() != kProtocolVersion)
                reason = QStringLiteral("version");
            else if (code != m_code)
                reason = QStringLiteral("code");
            if (!reason.isEmpty()) {
                send({ { QStringLiteral("t"), QStringLiteral("refused") }, { QStringLiteral("reason"), reason } });
                emit message(tr("Someone tried to join with a wrong join code (%1).").arg(m_socket->peerAddress().toString()),
                             Info);
                QTcpSocket *s = m_socket;
                m_socket = nullptr;
                s->disconnectFromHost();
                return;
            }
            m_peerName = m.value(QLatin1String("name")).toString().left(60);
            m_peerPlayer = m.value(QLatin1String("player")).toString().left(60);
            m_peerVideo = m.value(QLatin1String("video")).toInt() >= 1;
            m_welcomed = true;
            send({ { QStringLiteral("t"), QStringLiteral("welcome") },
                   { QStringLiteral("name"), m_offer.name },
                   { QStringLiteral("player"), m_offer.player },
                   { QStringLiteral("video"), 1 } });
            if (m_cameraOn && m_peerVideo)
                send({ { QStringLiteral("t"), QStringLiteral("cam") }, { QStringLiteral("on"), true } });
            emit message(tr("%1 has joined (%2).").arg(withPlayer(m_peerName, m_peerPlayer), m.value(QLatin1String("app")).toString()),
                         Info);
            emit peerChanged();
            startGame();
            return;
        }
        if (!m_host && t == QLatin1String("welcome")) {
            m_peerName = m.value(QLatin1String("name")).toString().left(60);
            m_peerPlayer = m.value(QLatin1String("player")).toString().left(60);
            m_peerVideo = m.value(QLatin1String("video")).toInt() >= 1;
            m_welcomed = true;
            if (m_cameraOn && m_peerVideo)
                send({ { QStringLiteral("t"), QStringLiteral("cam") }, { QStringLiteral("on"), true } });
            setState(State::Online);
            emit message(tr("Connected with %1.").arg(withPlayer(m_peerName, m_peerPlayer)), Info);
            emit peerChanged();
            return;
        }
        if (!m_host && t == QLatin1String("refused")) {
            const QString reason = m.value(QLatin1String("reason")).toString();
            emit errorOccurred(reason == QLatin1String("code")      ? tr("The join code is wrong.")
                               : reason == QLatin1String("busy")    ? tr("The other mbChess is already playing.")
                               : reason == QLatin1String("version") ? tr("The other mbChess is too old or too new for this one.")
                                                                    : tr("The other mbChess refused the connection."));
            disconnectFromServer();
            return;
        }
        return;
    }

    if (t == QLatin1String("start") && !m_host) {
        GameStart g;
        g.white = m.value(QLatin1String("white")).toString();
        g.black = m.value(QLatin1String("black")).toString();
        g.localColor = m.value(QLatin1String("hostColor")).toString() == QLatin1String("white") ? Black : White;
        g.baseMs = qint64(m.value(QLatin1String("base")).toDouble());
        g.incrementMs = qint64(m.value(QLatin1String("inc")).toDouble());
        g.whiteMs = g.blackMs = g.baseMs;
        g.startFen = m.value(QLatin1String("fen")).toString();
        g.event = QStringLiteral("mbChess game");
        g.site = m_socket ? m_socket->peerAddress().toString() : QString();
        m_whiteMs = g.whiteMs;
        m_blackMs = g.blackMs;
        clearDraw();
        m_rematchUs = m_rematchPeer = false;
        m_started = true;
        beginGame(g);
        emit clocksChanged(g.whiteMs, g.blackMs, false);
        return;
    }
    if (t == QLatin1String("rematch")) {
        m_rematchPeer = true;
        emit message(tr("%1 would like a rematch.").arg(m_peerName), Chat);
        if (!m_rematchUs)
            emit rematchRequested();
        else if (m_host && !inGame())
            startGame();
        return;
    }
    if (t == QLatin1String("video")) {
        const qint64 len = qint64(m.value(QLatin1String("len")).toDouble());
        if (len > 0 && len <= (1 << 20)) {
            m_binaryLeft = len;
            m_binary.clear();
        }
        return;
    }
    if (t == QLatin1String("cam")) {
        m_peerCamera = m.value(QLatin1String("on")).toBool();
        emit peerCameraChanged(m_peerCamera);
        return;
    }
    if (t == QLatin1String("chat")) {
        emit message(QStringLiteral("%1: %2").arg(m_peerName, m.value(QLatin1String("text")).toString().left(500)), Chat);
        return;
    }
    if (!inGame())
        return;
    const Color peerColor = ~game().localColor;
    const Result peerWins = peerColor == White ? Result::WhiteWins : Result::BlackWins;
    const Result weWin = peerColor == White ? Result::BlackWins : Result::WhiteWins;
    if (t == QLatin1String("move")) {
        const int ply = m.value(QLatin1String("ply")).toInt();
        QStringList list = moves();
        if (ply != list.size() + 1)
            return; // not the next move
        list.append(m.value(QLatin1String("uci")).toString());
        setMoves(list);
        emit clocksChanged(qint64(m.value(QLatin1String("wtime")).toDouble()), qint64(m.value(QLatin1String("btime")).toDouble()),
                           true);
        // the evaluation of the peer's engine (mbChess 1.0.0-rc2 / mbChess AMIGA), if it sent one
        Evaluation eval;
        if (m.contains(QLatin1String("mate"))) {
            eval.valid = true;
            eval.mate = true;
            eval.value = m.value(QLatin1String("mate")).toInt();
        } else if (m.contains(QLatin1String("cp"))) {
            eval.valid = true;
            eval.value = qBound(-100000, m.value(QLatin1String("cp")).toInt(), 100000);
        }
        if (eval.valid) {
            eval.depth = qMax(0, m.value(QLatin1String("depth")).toInt());
            emit peerEvaluation(ply, eval);
        }
    } else if (t == QLatin1String("draw")) {
        const QString a = m.value(QLatin1String("a")).toString();
        if (a == QLatin1String("accept")) {
            endHere(Result::Draw, tr("Draw agreed."));
        } else if (a == QLatin1String("offer") && drawOpen(m_drawByUs)) {
            agreeDraw();
        } else if (a == QLatin1String("offer")) {
            m_drawByPeer = int(moves().size());
            emit drawOffered();
        } else if (a == QLatin1String("decline")) {
            m_drawByUs = -1;
            emit message(tr("%1 declines the draw.").arg(m_peerName), Info);
        }
    } else if (t == QLatin1String("resign")) {
        endHere(weWin, peerColor == White ? tr("White resigns.") : tr("Black resigns."));
    } else if (t == QLatin1String("abort")) {
        endHere(Result::Unknown, tr("Game aborted by %1.").arg(m_peerName));
    } else if (t == QLatin1String("flag")) {
        endHere(weWin, peerColor == White ? tr("White lost on time.") : tr("Black lost on time."));
    } else if (t == QLatin1String("over")) {
        Q_UNUSED(peerWins)
        endHere(resultFromString(m.value(QLatin1String("result")).toString()), m.value(QLatin1String("reason")).toString());
    }
}

void LanSession::startGame()
{
    // host: colours (random, or swapped for a rematch), clock, names
    QString hostColor = m_offer.hostColor;
    if (!m_lastHostColor.isEmpty())
        hostColor = m_lastHostColor == QLatin1String("white") ? QStringLiteral("black") : QStringLiteral("white");
    else if (hostColor != QLatin1String("white") && hostColor != QLatin1String("black"))
        hostColor = QRandomGenerator::global()->bounded(2) ? QStringLiteral("white") : QStringLiteral("black");
    m_lastHostColor = hostColor;
    GameStart g;
    g.localColor = hostColor == QLatin1String("white") ? White : Black;
    const QString me = withPlayer(m_offer.name, m_offer.player);
    const QString peer = withPlayer(m_peerName, m_peerPlayer);
    g.white = g.localColor == White ? me : peer;
    g.black = g.localColor == White ? peer : me;
    g.baseMs = qint64(m_offer.minutes) * 60000;
    g.incrementMs = qint64(m_offer.incrementSec) * 1000;
    g.whiteMs = g.blackMs = g.baseMs;
    g.startFen = m_offer.startFen;
    g.event = QStringLiteral("mbChess game");
    g.site = QStringLiteral("mbChess");
    m_whiteMs = g.whiteMs;
    m_blackMs = g.blackMs;
    clearDraw();
    m_rematchUs = m_rematchPeer = false;
    m_started = true;
    send({ { QStringLiteral("t"), QStringLiteral("start") },
           { QStringLiteral("white"), g.white },
           { QStringLiteral("black"), g.black },
           { QStringLiteral("hostColor"), hostColor },
           { QStringLiteral("base"), double(g.baseMs) },
           { QStringLiteral("inc"), double(g.incrementMs) },
           { QStringLiteral("fen"), g.startFen } });
    beginGame(g);
    emit clocksChanged(g.whiteMs, g.blackMs, false);
}

void LanSession::setClocks(qint64 whiteMs, qint64 blackMs)
{
    m_whiteMs = whiteMs;
    m_blackMs = blackMs;
}

void LanSession::sendMove(const QString &uci)
{
    if (!inGame())
        return;
    QStringList list = moves();
    list.append(uci);
    if (!m_enginePlays)
        m_drawByPeer = -1; // a move of a human refuses the offer
    QJsonObject o { { QStringLiteral("t"), QStringLiteral("move") },
                    { QStringLiteral("uci"), uci },
                    { QStringLiteral("ply"), int(list.size()) },
                    { QStringLiteral("wtime"), double(m_whiteMs) },
                    { QStringLiteral("btime"), double(m_blackMs) } };
    if (m_moveEval.valid) { // older mbChess ignore the extra fields
        o.insert(m_moveEval.mate ? QStringLiteral("mate") : QStringLiteral("cp"), m_moveEval.value);
        if (m_moveEval.depth > 0)
            o.insert(QStringLiteral("depth"), m_moveEval.depth);
    }
    m_moveEval = Evaluation();
    send(o);
    setMoves(list);
}

// An offer stays open for some moves (see setEnginePlays())
bool LanSession::drawOpen(int ply) const
{
    constexpr int kDrawPlies = 12;
    return ply >= 0 && moves().size() - ply <= kDrawPlies;
}

void LanSession::agreeDraw()
{
    send({ { QStringLiteral("t"), QStringLiteral("draw") }, { QStringLiteral("a"), QStringLiteral("accept") } });
    // mbChess up to 1.0.1 (Amiga: 1.0.5) forgets its offer with the next move, it ends the game by this
    send({ { QStringLiteral("t"), QStringLiteral("over") },
           { QStringLiteral("result"), QStringLiteral("1/2-1/2") },
           { QStringLiteral("reason"), tr("Draw agreed.") } });
    endHere(Result::Draw, tr("Draw agreed."));
}

void LanSession::endHere(Result result, const QString &reason)
{
    clearDraw();
    finishGame(result, reason);
}

void LanSession::gameOverOnBoard(Result result, const QString &reason)
{
    if (inGame())
        endHere(result, reason);
}

void LanSession::resign()
{
    if (!inGame())
        return;
    send({ { QStringLiteral("t"), QStringLiteral("resign") } });
    const Color me = game().localColor;
    endHere(me == White ? Result::BlackWins : Result::WhiteWins, me == White ? tr("White resigns.") : tr("Black resigns."));
}

void LanSession::abort()
{
    if (!inGame())
        return;
    send({ { QStringLiteral("t"), QStringLiteral("abort") } });
    endHere(Result::Unknown, tr("Game aborted."));
}

void LanSession::offerDraw()
{
    if (!inGame())
        return;
    if (drawOpen(m_drawByPeer)) {
        agreeDraw();
        return;
    }
    m_drawByUs = int(moves().size());
    send({ { QStringLiteral("t"), QStringLiteral("draw") }, { QStringLiteral("a"), QStringLiteral("offer") } });
}

void LanSession::declineDraw()
{
    m_drawByPeer = -1;
    send({ { QStringLiteral("t"), QStringLiteral("draw") }, { QStringLiteral("a"), QStringLiteral("decline") } });
}

void LanSession::flagFell(Color side)
{
    if (!inGame())
        return;
    if (side == game().localColor) {
        // our own time: we say so
        send({ { QStringLiteral("t"), QStringLiteral("flag") } });
        endHere(side == White ? Result::BlackWins : Result::WhiteWins,
                side == White ? tr("White lost on time.") : tr("Black lost on time."));
        return;
    }
    // the opponent's: it says so itself; if not (gone, stuck), after a moment we decide
    const int ply = int(moves().size());
    QTimer::singleShot(3000, this, [this, side, ply] {
        if (inGame() && moves().size() == ply)
            endHere(side == White ? Result::BlackWins : Result::WhiteWins,
                    side == White ? tr("White lost on time.") : tr("Black lost on time."));
    });
}

void LanSession::rematch()
{
    if (!hasPeer() || inGame())
        return;
    m_rematchUs = true;
    send({ { QStringLiteral("t"), QStringLiteral("rematch") } });
    if (m_host && m_rematchPeer)
        startGame();
    else if (!m_rematchPeer)
        emit message(tr("Rematch requested; waiting for %1 ...").arg(m_peerName), Info);
}

void LanSession::setCameraOn(bool on)
{
    m_cameraOn = on;
    if (peerSupportsVideo())
        send({ { QStringLiteral("t"), QStringLiteral("cam") }, { QStringLiteral("on"), on } });
}

bool LanSession::sendVideoFrame(const QByteArray &jpeg)
{
    if (!peerSupportsVideo() || !m_cameraOn || jpeg.isEmpty() || jpeg.size() > (1 << 20))
        return false;
    if (m_socket->bytesToWrite() > 96 * 1024)
        return false; // a slow line: drop this picture
    m_socket->write(encode({ { QStringLiteral("t"), QStringLiteral("video") }, { QStringLiteral("len"), double(jpeg.size()) } }));
    m_socket->write(jpeg);
    return true;
}

void LanSession::sendText(const QString &text)
{
    const QString t = text.trimmed();
    if (t.isEmpty() || !hasPeer())
        return;
    send({ { QStringLiteral("t"), QStringLiteral("chat") }, { QStringLiteral("text"), t } });
    emit message(QStringLiteral("%1: %2").arg(userName(), t), Own);
}

void LanSession::peerLost(const QString &reason)
{
    if (m_socket) {
        QTcpSocket *s = m_socket;
        m_socket = nullptr;
        s->abort();
        s->deleteLater();
    }
    m_pingTimer->stop();
    const bool hadPeer = m_welcomed;
    m_welcomed = false;
    m_rematchUs = m_rematchPeer = false;
    m_binaryLeft = 0;
    m_peerVideo = false;
    if (m_peerCamera) {
        m_peerCamera = false;
        emit peerCameraChanged(false);
    }
    if (inGame())
        finishGame(Result::Unknown, reason);
    if (hadPeer || !m_host)
        emit message(reason, Info);
    emit peerChanged();
    if (m_host && m_server) {
        setState(State::Online); // waiting for the next opponent
        emit message(statusDetail(), Info);
    } else {
        setState(State::Disconnected);
    }
}

void LanSession::disconnectFromServer()
{
    if (m_announceTimer)
        m_announceTimer->stop();
    if (m_server) {
        m_server->close();
        m_server->deleteLater();
        m_server = nullptr;
    }
    if (m_socket) {
        if (inGame())
            abort();
        m_socket->flush();
        QTcpSocket *s = m_socket;
        m_socket = nullptr;
        s->disconnectFromHost();
    }
    m_pingTimer->stop();
    m_welcomed = false;
    m_binaryLeft = 0;
    if (m_peerCamera) {
        m_peerCamera = false;
        emit peerCameraChanged(false);
    }
    if (inGame())
        finishGame(Result::Unknown, tr("Disconnected."));
    setState(State::Disconnected);
    emit peerChanged();
}

// ---------------------------------------------------------------------------

LanBrowser::LanBrowser(QObject *parent)
    : QObject(parent)
    , m_udp(new QUdpSocket(this))
    , m_expire(new QTimer(this))
{
    connect(m_udp, &QUdpSocket::readyRead, this, &LanBrowser::onDatagram);
    m_expire->setInterval(1000);
    connect(m_expire, &QTimer::timeout, this, &LanBrowser::expire);
}

bool LanBrowser::start(QString *error)
{
    if (!m_udp->bind(QHostAddress::AnyIPv4, kLanDiscoveryPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        if (error)
            *error = m_udp->errorString();
        return false;
    }
    m_expire->start();
    return true;
}

void LanBrowser::onDatagram()
{
    bool changed = false;
    while (m_udp->hasPendingDatagrams()) {
        QByteArray data;
        data.resize(int(m_udp->pendingDatagramSize()));
        QHostAddress from;
        m_udp->readDatagram(data.data(), data.size(), &from);
        const QJsonObject o = QJsonDocument::fromJson(data).object();
        if (o.value(QLatin1String("mbchess")).toInt() != kProtocolVersion)
            continue;
        LanHostInfo h;
        h.address = QHostAddress(from.toIPv4Address());
        h.port = quint16(o.value(QLatin1String("port")).toInt(kLanPort));
        h.name = o.value(QLatin1String("name")).toString().left(60);
        h.player = o.value(QLatin1String("player")).toString().left(60);
        h.timeControl = o.value(QLatin1String("tc")).toString().left(20);
        h.hostColor = o.value(QLatin1String("color")).toString();
        h.version = o.value(QLatin1String("version")).toString().left(20);
        h.busy = o.value(QLatin1String("busy")).toBool();
        h.seen = QDateTime::currentDateTimeUtc();
        bool found = false;
        for (LanHostInfo &old : m_hosts)
            if (old.address == h.address && old.port == h.port) {
                changed = changed || old.busy != h.busy || old.name != h.name || old.timeControl != h.timeControl;
                old = h;
                found = true;
            }
        if (!found) {
            m_hosts.append(h);
            changed = true;
        }
    }
    if (changed)
        emit hostsChanged();
}

void LanBrowser::expire()
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    bool changed = false;
    for (int i = m_hosts.size() - 1; i >= 0; --i)
        if (m_hosts.at(i).seen.msecsTo(now) > 7000) {
            m_hosts.remove(i);
            changed = true;
        }
    if (changed)
        emit hostsChanged();
}

} // namespace mbc::net
