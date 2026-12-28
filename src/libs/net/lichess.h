// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - Lichess (lichess.org) through its Board API: games of humans, moves made on a
// board or in a program like mbChess. Engines must not help (Lichess' fair play rules); the
// Bot API for engines is not used. HTTPS with a personal access token (scopes board:play and
// challenge:write, tournament:write, follow:read); the events and the games come as NDJSON
// streams (one JSON object per line). Besides seeks and challenges: the arena tournaments
// (list, join, withdraw) and the players one follows with their online state. Lichess has no
// API for the open seeks of the lobby.
#pragma once

#include "session.h"

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QPointer>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

namespace mbc::net {

// Collects the bytes of a stream and returns the complete JSON lines (keep-alive empty lines are skipped).
class NdjsonReader
{
public:
    QVector<QJsonObject> feed(const QByteArray &data);
    void clear() { m_buffer.clear(); }

private:
    QByteArray m_buffer;
};

// An arena tournament (standard chess) that has not finished yet
struct LichessTournament
{
    QString id, name;
    int minutes = 0, incrementSec = 0;   // clock of the games
    int durationMin = 0;                 // length of the tournament
    bool rated = true;
    bool started = false;
    int players = 0;
    QDateTime startsAt, finishesAt;
    QString perf;                        // "blitz", "rapid", ...
};

// A player the user follows on Lichess
struct LichessFriend
{
    QString id, name, title;
    bool online = false, playing = false;
};

// Parses the answer of GET /api/tournament (created and started arenas, standard chess only)
QVector<LichessTournament> parseLichessTournaments(const QJsonObject &o);

// The result of a finished Lichess game: "mate", "resign", "outoftime", ... and the winner.
Result lichessResult(const QString &status, const QString &winner);

class LichessClient : public Session
{
    Q_OBJECT
public:
    explicit LichessClient(QObject *parent = nullptr);
    ~LichessClient() override;

    QString serviceName() const override { return QStringLiteral("Lichess"); }
    // https://lichess.org; tests use a local server
    void setBaseUrl(const QUrl &url) { m_base = url; }
    QUrl baseUrl() const { return m_base; }
    void connectWithToken(const QString &token);
    // Where the user creates a token with the scopes mbChess needs
    static QUrl tokenPage();
    // A link that opens "Play with a friend" against this player on lichess.org (for invitations)
    QUrl challengeLink() const;

    void sendMove(const QString &uci) override;
    void resign() override;
    void abort() override;
    void offerDraw() override;
    void declineDraw() override;
    bool canRematch() const override { return isConnected() && !inGame() && !m_lastOpponent.isEmpty(); }
    void rematch() override;
    void seek(const SeekParams &params) override;
    void cancelSeek() override;
    void acceptOffer(const QString &id) override;
    void declineOffer(const QString &id) override;
    void sendText(const QString &text) override;
    void disconnectFromServer() override;

    // Arena tournaments: the list (refreshed on request), joining and leaving. While joined,
    // Lichess pairs the user again after each game; the games come like any other.
    QVector<LichessTournament> tournaments() const { return m_tournaments; }
    void refreshTournaments();
    void joinTournament(const QString &id);
    void withdrawTournament();
    QString joinedTournament() const { return m_joinedTournament; }
    // The players the user follows, with online state (refreshed every minute while connected)
    QVector<LichessFriend> friends() const { return m_friends; }
    void refreshFriends();
    // A challenge to a player with the clock of params
    void challengePlayer(const QString &name, const SeekParams &params);

signals:
    void tournamentsChanged();
    void friendsChanged();

private:
    QNetworkReply *request(const QByteArray &verb, const QString &path, const QByteArray &form = QByteArray());
    void post(const QString &path, const QByteArray &form = QByteArray(), const QString &what = QString());
    QString replyError(QNetworkReply *reply, const QByteArray &body) const;
    void startEventStream();
    void onEvent(const QJsonObject &event);
    void openGame(const QString &gameId);
    void onGameLine(const QJsonObject &obj);
    void onGameState(const QJsonObject &state);
    void challenge(const SeekParams &params);
    void removeOffer(const QString &id);

    QNetworkAccessManager *m_net;
    QUrl m_base;
    QByteArray m_token;
    QString m_userId;          // lower case
    bool m_closing = false;
    QPointer<QNetworkReply> m_events;
    NdjsonReader m_eventReader;
    QPointer<QNetworkReply> m_gameStream;
    NdjsonReader m_gameReader;
    QPointer<QNetworkReply> m_seek;
    QString m_gameId;
    QString m_outgoingChallenge;
    bool m_movePending = false;  // our move is sent, the server has not confirmed it yet
    QStringList m_serverMoves;  // the moves as the server last reported them
    bool m_opponentOffersDraw = false;
    QString m_lastOpponent;    // for "rematch": a new challenge
    SeekParams m_lastParams;
    QVector<LichessTournament> m_tournaments;
    QString m_joinedTournament;
    QVector<LichessFriend> m_friends;
    QTimer *m_friendsTimer = nullptr;
    void updateFriendStatus(const QStringList &ids);
};

} // namespace mbc::net
