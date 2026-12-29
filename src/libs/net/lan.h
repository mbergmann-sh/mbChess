// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - games between two mbChess, in the WLAN or over the internet: one mbChess offers
// a game ("host", a TCP server, port 16016 by default), the other joins with the address,
// the port and the join code the host shows. In the WLAN the host announces itself by UDP
// broadcast (port 16017), so that "Join" lists it. On each side a human (board, DGT board)
// or an engine plays.
//
// Protocol: one JSON object per line (UTF-8), field "t" is the kind:
//   guest -> host  {"t":"hello","v":1,"app":"mbChess 0.1.38","name":"...","player":"","code":"K7Q2M"}
//   host -> guest  {"t":"welcome","name":"...","player":""} or {"t":"refused","reason":"code|busy|version"}
//   host -> guest  {"t":"start","white":"...","black":"...","hostColor":"white","base":ms,"inc":ms,"fen":""}
//   both           {"t":"move","uci":"e2e4","ply":1,"wtime":ms,"btime":ms}   (clocks after the move)
//                  optional with the move: "cp":35 or "mate":-3 (White's view) and "depth":18,
//                  the evaluation of the engine that played it (for the evaluation graph)
//                  {"t":"draw","a":"offer|accept|decline"}, {"t":"resign"}, {"t":"abort"},
//                  {"t":"flag"} (the sender's time ran out), {"t":"over","result":"1-0"} (mate etc.),
//                  {"t":"chat","text":"..."}, {"t":"rematch"}, {"t":"ping"}
//   both           {"t":"cam","on":true}  (the sender's camera is on / off)
//                  {"t":"video","len":n} followed by n bytes: one JPEG picture of the camera
// "hello" and "welcome" carry "video":1 if the mbChess can show camera pictures; pictures are
// only sent to such a peer (older mbChess would take them for broken lines).
#pragma once

#include "session.h"

#include <chesscore/game.h>

#include <QDateTime>
#include <QHostAddress>
#include <QJsonObject>
#include <QPointer>

class QTcpServer;
class QTcpSocket;
class QTimer;
class QUdpSocket;

namespace mbc::net {

constexpr quint16 kLanPort = 16016;
constexpr quint16 kLanDiscoveryPort = 16017;

// What the host offers
struct LanOffer
{
    QString name;              // the host's player name
    QString player;            // empty: a human plays, else the engine's name
    QString hostColor;         // "white", "black" or "random"
    int minutes = 10, incrementSec = 5;   // 0/0: no clock
    QString startFen;          // empty: normal start
};

// A host found in the WLAN
struct LanHostInfo
{
    QHostAddress address;
    quint16 port = kLanPort;
    QString name, player, timeControl, hostColor, version;
    bool busy = false;
    QDateTime seen;
};

class LanSession : public Session
{
    Q_OBJECT
public:
    explicit LanSession(QObject *parent = nullptr);
    ~LanSession() override;

    QString serviceName() const override { return QStringLiteral("mbChess"); }
    bool isHost() const { return m_host; }

    // Host: listens on the port and announces the game in the WLAN. False and *error if the port is taken.
    bool startHost(quint16 port, const LanOffer &offer, QString *error = nullptr);
    QString joinCode() const { return m_code; }
    quint16 port() const { return m_port; }
    // Guest: connects to a host.
    void join(const QString &host, quint16 port, const QString &code, const QString &name, const QString &player);
    QString peerName() const { return m_peerName; }
    bool hasPeer() const;
    // Text for the panel: where the host can be reached, or who is connected
    QString statusDetail() const;
    // IPv4 addresses of this computer (not loopback), for the invitation
    static QStringList localAddresses();
    static QString makeCode();
    // The clocks the next sendMove() reports (the window's clock after the move)
    void setClocks(qint64 whiteMs, qint64 blackMs);
    // The evaluation the next sendMove() carries (an engine played the move; White's view).
    // sendMove() resets it.
    void setMoveEvaluation(const Evaluation &eval) { m_moveEval = eval; }
    // The game ended on the board (mate, stalemate, draw by rule): both sides see it
    void gameOverOnBoard(Result result, const QString &reason);

    // Camera pictures (window "Camera"): only if the peer can show them
    bool peerSupportsVideo() const { return hasPeer() && m_peerVideo; }
    bool peerCameraOn() const { return m_peerCamera; }
    void setCameraOn(bool on);
    // Sends one JPEG picture; false (dropped) if the line is still busy with the last ones,
    // so that moves never wait behind pictures.
    bool sendVideoFrame(const QByteArray &jpeg);

    // An engine plays our side: its moves do not answer a draw offer (it moves at once, the user
    // could not accept in time otherwise); a move of a human refuses it.
    void setEnginePlays(bool on) { m_enginePlays = on; }
    bool drawOfferOpen() const { return drawOpen(m_drawByPeer); }

    void sendMove(const QString &uci) override;
    void resign() override;
    void abort() override;
    void offerDraw() override;
    void declineDraw() override;
    void flagFell(Color side) override;
    bool canRematch() const override { return hasPeer() && !inGame() && m_started; }
    void rematch() override;
    // The peer wants a rematch and we have not asked for one ourselves: rematch() accepts
    bool rematchOffered() const { return m_rematchPeer && !m_rematchUs; }
    void seek(const SeekParams &) override {}
    void cancelSeek() override {}
    void acceptOffer(const QString &) override {}
    void sendText(const QString &text) override;
    void disconnectFromServer() override;

    // For tests: the line protocol without the network
    static QByteArray encode(const QJsonObject &o);

signals:
    void peerChanged();
    void rematchRequested();   // by the peer, see rematchOffered()
    void videoFrameReceived(const QByteArray &jpeg);
    void peerCameraChanged(bool on);
    // The peer's engine evaluated its move "ply" (1 = White's first move), White's view
    void peerEvaluation(int ply, const mbc::Evaluation &eval);

private:
    void onNewConnection();
    void attach(QTcpSocket *socket);
    void onReadyRead();
    void onMessage(const QJsonObject &m);
    void send(const QJsonObject &o);
    void startGame();          // host
    void announce();           // host, UDP
    void peerLost(const QString &reason);
    void endHere(Result result, const QString &reason);
    bool drawOpen(int ply) const;
    void clearDraw() { m_drawByUs = m_drawByPeer = -1; }
    void agreeDraw();

    bool m_host = false;
    bool m_started = false;    // a game was started on this connection
    QTcpServer *m_server = nullptr;
    QPointer<QTcpSocket> m_socket;
    QByteArray m_buffer;
    QUdpSocket *m_udp = nullptr;
    QTimer *m_announceTimer = nullptr;
    QTimer *m_pingTimer = nullptr;
    QDateTime m_lastData;
    LanOffer m_offer;
    QString m_code;
    quint16 m_port = kLanPort;
    QString m_peerName, m_peerPlayer;
    bool m_welcomed = false;
    qint64 m_whiteMs = 0, m_blackMs = 0;
    Evaluation m_moveEval;
    int m_drawByUs = -1, m_drawByPeer = -1; // open draw offers: the ply they came at, -1: none
    bool m_enginePlays = false;
    bool m_rematchUs = false, m_rematchPeer = false;
    QString m_lastHostColor;
    bool m_peerVideo = false, m_peerCamera = false, m_cameraOn = false;
    qint64 m_binaryLeft = 0;   // bytes of a picture still to read
    QByteArray m_binary;
};

// Listens for hosts in the WLAN
class LanBrowser : public QObject
{
    Q_OBJECT
public:
    explicit LanBrowser(QObject *parent = nullptr);
    bool start(QString *error = nullptr);
    QVector<LanHostInfo> hosts() const { return m_hosts; }

signals:
    void hostsChanged();

private:
    void onDatagram();
    void expire();

    QUdpSocket *m_udp;
    QTimer *m_expire;
    QVector<LanHostInfo> m_hosts;
};

} // namespace mbc::net
