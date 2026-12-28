// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - FICS, the Free Internet Chess Server (freechess.org, port 5000): a telnet
// connection with text commands. mbChess logs in (as guest or with an account), switches
// the server to machine-readable output ("style 12" board lines, seek lists) and then
// translates between the server and the Session interface. Everything else the server
// sends goes to the console, where the user can also type any FICS command.
#pragma once

#include "session.h"

#include <chesscore/position.h>

#include <QAbstractSocket>
#include <QVector>

class QTcpSocket;
class QTimer;

namespace mbc::net {

// A "style 12" line: the board and the game data after every move.
struct Style12
{
    Position position;
    int gameNumber = 0;
    QString white, black;
    // 1: our move, -1: the opponent's move, 0: we observe, -2/2: examining, -3: isolated
    int relation = 0;
    int initialMinutes = 0, incrementSec = 0;
    qint64 whiteMs = 0, blackMs = 0;
    int moveNumber = 1;
    QString verboseMove;   // "P/e2-e4", "o-o", "none"
    QString prettyMove;    // "e4"
    bool clockTicking = true;
};

// Parses "<12> rnbqkbnr pppppppp ..." (times in ms if msTimes, else in seconds).
bool parseStyle12(const QString &line, Style12 *out, bool msTimes = true);
// A seek line of "iset seekinfo 1": "<s> 8 w=visar ti=02 rt=2194 t=4 i=0 r=r tp=blitz c=? rr=0-9999 a=t f=f"
// False for other lines and for variants other than normal chess.
bool parseSeekInfo(const QString &line, Offer *out);

class FicsClient : public Session
{
    Q_OBJECT
public:
    explicit FicsClient(QObject *parent = nullptr);
    ~FicsClient() override;

    QString serviceName() const override { return QStringLiteral("FICS"); }
    // user empty or "guest": a guest login (unrated games only)
    void connectToServer(const QString &host, quint16 port, const QString &user, const QString &password);
    bool isGuest() const { return m_guest; }
    QString host() const { return m_host; }

    void sendMove(const QString &uci) override;
    void resign() override;
    void abort() override;
    void offerDraw() override;
    void declineDraw() override;
    void flagFell(Color side) override;
    bool canRematch() const override { return isConnected() && !inGame() && m_lastOpponent.size(); }
    void rematch() override;
    void seek(const SeekParams &params) override;
    void cancelSeek() override;
    void acceptOffer(const QString &id) override;
    void declineOffer(const QString &id) override;
    void sendText(const QString &text) override;
    void disconnectFromServer() override;

    // For tests: lines as the server would send them (without the socket).
    void processLine(const QString &line);

private:
    void onReadyRead();
    void onSocketError(QAbstractSocket::SocketError error);
    void handlePrompt();
    void afterLogin(const QString &name);
    void handleStyle12(const Style12 &s);
    void handleGameLine(const QString &line);
    void send(const QString &command);

    QTcpSocket *m_socket = nullptr;
    QTimer *m_keepAlive = nullptr;
    QByteArray m_buffer;
    QString m_host;
    QString m_user, m_password;
    bool m_guest = true;
    bool m_loginSent = false, m_passwordSent = false;

    // the running game
    int m_gameNumber = 0;
    bool m_gameRated = false;
    QString m_gameType;
    QVector<Position> m_positions;   // after each ply; [0] the start
    QString m_lastOpponent;
    int m_startPly = 0;             // half moves before m_positions[0], from the server's move number
    QByteArray m_telnetRest;        // telnet command cut off at the end of the last data
    bool m_pendingOwn = false;      // our move is sent, the server has not confirmed it yet

    QVector<Offer> m_seeks;
    QVector<Offer> m_challenges;
    void publishOffers();
};

} // namespace mbc::net
