// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - Lichess (lichess.org) through its Board API: games of humans, moves made on a
// board or in a program like mbChess. Engines must not help (Lichess' fair play rules); the
// Bot API for engines is not used. HTTPS with a personal access token (scopes board:play and
// challenge:write); the events and the games come as NDJSON streams (one JSON object per line).
#pragma once

#include "session.h"

#include <QHash>
#include <QJsonObject>
#include <QPointer>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;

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
    QStringList m_serverMoves;  // the moves as the server last reported them
    bool m_opponentOffersDraw = false;
    QString m_lastOpponent;    // for "rematch": a new challenge
    SeekParams m_lastParams;
};

} // namespace mbc::net
