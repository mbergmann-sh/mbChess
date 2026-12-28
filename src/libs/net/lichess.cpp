// SPDX-License-Identifier: GPL-3.0-or-later
#include "lichess.h"

#include <chesscore/notation.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

#include <algorithm>
#include <QUrlQuery>

#ifndef MBCHESS_VERSION
#define MBCHESS_VERSION "dev"
#endif

namespace mbc::net {

QVector<QJsonObject> NdjsonReader::feed(const QByteArray &data)
{
    QVector<QJsonObject> out;
    m_buffer += data;
    int nl;
    while ((nl = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(nl).trimmed();
        m_buffer.remove(0, nl + 1);
        if (line.isEmpty())
            continue; // keep-alive
        const QJsonDocument doc = QJsonDocument::fromJson(line);
        if (doc.isObject())
            out.append(doc.object());
    }
    return out;
}

Result lichessResult(const QString &status, const QString &winner)
{
    if (winner == QLatin1String("white"))
        return Result::WhiteWins;
    if (winner == QLatin1String("black"))
        return Result::BlackWins;
    if (status == QLatin1String("draw") || status == QLatin1String("stalemate"))
        return Result::Draw;
    // a time forfeit without winner (insufficient material of the other side)
    if (status == QLatin1String("outoftime") || status == QLatin1String("timeout"))
        return Result::Draw;
    return Result::Unknown; // aborted, noStart, ...
}

namespace {

QString statusText(const QString &status, const QString &winner)
{
    // texts for the end of a game; the result follows them
    if (status == QLatin1String("mate")) return LichessClient::tr("Checkmate.");
    if (status == QLatin1String("resign"))
        return winner == QLatin1String("white") ? LichessClient::tr("Black resigns.") : LichessClient::tr("White resigns.");
    if (status == QLatin1String("stalemate")) return LichessClient::tr("Stalemate.");
    if (status == QLatin1String("timeout")) return LichessClient::tr("The opponent left the game.");
    if (status == QLatin1String("draw")) return LichessClient::tr("Draw.");
    if (status == QLatin1String("outoftime"))
        return winner == QLatin1String("white") ? LichessClient::tr("Black lost on time.")
            : winner == QLatin1String("black")  ? LichessClient::tr("White lost on time.")
                                                : LichessClient::tr("Time is up.");
    if (status == QLatin1String("aborted")) return LichessClient::tr("Game aborted.");
    if (status == QLatin1String("noStart")) return LichessClient::tr("The game did not start in time.");
    if (status == QLatin1String("cheat")) return LichessClient::tr("Game ended by Lichess (fair play).");
    return LichessClient::tr("Game over (%1).").arg(status);
}

QString playerName(const QJsonObject &p)
{
    if (p.contains(QLatin1String("aiLevel")))
        return LichessClient::tr("Lichess AI level %1").arg(p.value(QLatin1String("aiLevel")).toInt());
    const QString name = p.value(QLatin1String("name")).toString();
    return name.isEmpty() ? p.value(QLatin1String("id")).toString() : name;
}

QByteArray form(const QList<QPair<QString, QString>> &items)
{
    QUrlQuery q;
    for (const auto &it : items)
        q.addQueryItem(it.first, QString::fromLatin1(QUrl::toPercentEncoding(it.second)));
    return q.toString(QUrl::FullyEncoded).toLatin1();
}

} // namespace

LichessClient::LichessClient(QObject *parent)
    : Session(parent)
    , m_net(new QNetworkAccessManager(this))
    , m_base(QStringLiteral("https://lichess.org"))
    , m_friendsTimer(new QTimer(this))
{
    m_friendsTimer->setInterval(60000);
    connect(m_friendsTimer, &QTimer::timeout, this, [this] {
        QStringList ids;
        for (const LichessFriend &f : m_friends)
            ids << f.id;
        updateFriendStatus(ids);
    });
}

LichessClient::~LichessClient()
{
    m_closing = true;
    for (QNetworkReply *r : { m_events.data(), m_gameStream.data(), m_seek.data() })
        if (r)
            r->abort();
}

QUrl LichessClient::tokenPage()
{
    return QUrl(QStringLiteral("https://lichess.org/account/oauth/token/create?scopes[]=board:play&scopes[]=challenge:write"
                               "&scopes[]=tournament:write&scopes[]=follow:read&description=mbChess"));
}

QUrl LichessClient::challengeLink() const
{
    QUrl url = m_base;
    url.setPath(QStringLiteral("/"));
    url.setQuery(QStringLiteral("user=") + userName());
    url.setFragment(QStringLiteral("friend"));
    return url;
}

QNetworkReply *LichessClient::request(const QByteArray &verb, const QString &path, const QByteArray &body)
{
    QUrl url = m_base;
    const int q = path.indexOf(QLatin1Char('?'));
    url.setPath(q < 0 ? path : path.left(q));
    if (q >= 0)
        url.setQuery(path.mid(q + 1));
    QNetworkRequest req(url);
    req.setRawHeader("Authorization", "Bearer " + m_token);
    req.setHeader(QNetworkRequest::UserAgentHeader, QByteArray("mbChess/" MBCHESS_VERSION));
    if (verb == "POST")
        req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/x-www-form-urlencoded"));
    return m_net->sendCustomRequest(req, verb, body);
}

QString LichessClient::replyError(QNetworkReply *reply, const QByteArray &body) const
{
    const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QJsonObject o = QJsonDocument::fromJson(body).object();
    QString text = o.value(QLatin1String("error")).toString();
    if (text.isEmpty() && o.value(QLatin1String("error")).isObject()) {
        const QJsonObject e = o.value(QLatin1String("error")).toObject();
        QStringList parts;
        for (auto it = e.begin(); it != e.end(); ++it)
            parts << it.value().toVariant().toStringList().join(QLatin1Char(' '));
        text = parts.join(QLatin1String("; "));
    }
    if (code == 401)
        return tr("Lichess did not accept the token (wrong, expired or without the right scopes).");
    if (code == 403 && text.contains(QLatin1String("scope"), Qt::CaseInsensitive))
        return tr("The Lichess token lacks a right for this (%1). Create a new token in the login window.").arg(text);
    if (code == 429)
        return tr("Lichess: too many requests, please wait a minute.");
    if (text.isEmpty())
        text = code > 0 ? QStringLiteral("HTTP %1").arg(code) : reply->errorString();
    return tr("Lichess: %1").arg(text);
}

void LichessClient::post(const QString &path, const QByteArray &body, const QString &what)
{
    QNetworkReply *r = request("POST", path, body);
    connect(r, &QNetworkReply::finished, this, [this, r, what] {
        r->deleteLater();
        const QByteArray data = r->readAll();
        if (r->error() == QNetworkReply::NoError)
            return;
        const QString text = replyError(r, data);
        emit errorOccurred(what.isEmpty() ? text : what + QLatin1Char(' ') + text);
        if (what == QLatin1String("move")) {
            // the move was not accepted: back to the server's moves
            m_movePending = false;
            setMoves(m_serverMoves);
        }
    });
}

void LichessClient::connectWithToken(const QString &token)
{
    m_token = token.trimmed().toLatin1();
    m_closing = false;
    setState(State::Connecting);
    emit message(tr("Connecting to %1 ...").arg(m_base.host()), Info);
    QNetworkReply *r = request("GET", QStringLiteral("/api/account"));
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        const QByteArray data = r->readAll();
        if (r->error() != QNetworkReply::NoError) {
            emit errorOccurred(replyError(r, data));
            setState(State::Disconnected);
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(data).object();
        m_userId = o.value(QLatin1String("id")).toString().toLower();
        setUserName(o.value(QLatin1String("username")).toString());
        setState(State::Online);
        emit message(tr("Logged in as %1.").arg(userName()), Info);
        startEventStream();
        refreshTournaments();
        refreshFriends();
        m_friendsTimer->start();
    });
}

void LichessClient::startEventStream()
{
    m_eventReader.clear();
    m_events = request("GET", QStringLiteral("/api/stream/event"));
    QNetworkReply *r = m_events;
    connect(r, &QNetworkReply::readyRead, this, [this, r] {
        for (const QJsonObject &e : m_eventReader.feed(r->readAll()))
            onEvent(e);
    });
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        if (m_closing)
            return;
        if (r->error() != QNetworkReply::NoError && r->error() != QNetworkReply::OperationCanceledError)
            emit errorOccurred(replyError(r, QByteArray()));
        if (inGame())
            finishGame(Result::Unknown, tr("Connection to Lichess lost."));
        setState(State::Disconnected);
        emit message(tr("Disconnected from Lichess."), Info);
    });
}

void LichessClient::onEvent(const QJsonObject &event)
{
    const QString type = event.value(QLatin1String("type")).toString();
    if (type == QLatin1String("gameStart")) {
        const QJsonObject g = event.value(QLatin1String("game")).toObject();
        QString id = g.value(QLatin1String("gameId")).toString();
        if (id.isEmpty())
            id = g.value(QLatin1String("id")).toString();
        if (!inGame() && !id.isEmpty())
            openGame(id);
        else if (id != m_gameId)
            emit message(tr("Another game of yours is running on Lichess (%1); mbChess plays one game at a time.").arg(id),
                         Info);
    } else if (type == QLatin1String("challenge")) {
        const QJsonObject c = event.value(QLatin1String("challenge")).toObject();
        const QJsonObject challenger = c.value(QLatin1String("challenger")).toObject();
        const QString id = c.value(QLatin1String("id")).toString();
        if (challenger.value(QLatin1String("id")).toString().toLower() == m_userId) {
            m_outgoingChallenge = id;
            return; // our own challenge
        }
        const QString variant = c.value(QLatin1String("variant")).toObject().value(QLatin1String("key")).toString();
        Offer o;
        o.id = id;
        o.player = challenger.value(QLatin1String("name")).toString();
        o.rating = challenger.value(QLatin1String("rating")).toInt();
        const QJsonObject tc = c.value(QLatin1String("timeControl")).toObject();
        o.baseMs = qint64(tc.value(QLatin1String("limit")).toInt()) * 1000;
        o.incrementMs = qint64(tc.value(QLatin1String("increment")).toInt()) * 1000;
        if (tc.value(QLatin1String("type")).toString() == QLatin1String("correspondence"))
            o.kind = tr("correspondence, %n day(s) per move", nullptr, tc.value(QLatin1String("daysPerTurn")).toInt());
        else
            o.kind = c.value(QLatin1String("speed")).toString();
        if (variant != QLatin1String("standard") && !variant.isEmpty())
            o.kind += QStringLiteral(" (%1)").arg(variant);
        o.rated = c.value(QLatin1String("rated")).toBool();
        const QString color = c.value(QLatin1String("color")).toString(); // the challenger's colour
        o.color = color == QLatin1String("white") ? QStringLiteral("black")
            : color == QLatin1String("black")     ? QStringLiteral("white")
                                                  : QString();
        o.challenge = true;
        QVector<Offer> list = offers();
        list.append(o);
        setOffers(list);
        emit message(tr("Challenge: %1").arg(o.text()), Chat);
    } else if (type == QLatin1String("challengeCanceled") || type == QLatin1String("challengeDeclined")) {
        const QJsonObject c = event.value(QLatin1String("challenge")).toObject();
        const QString id = c.value(QLatin1String("id")).toString();
        if (id == m_outgoingChallenge) {
            m_outgoingChallenge.clear();
            emit seeking(false);
            if (type == QLatin1String("challengeDeclined"))
                emit message(tr("%1 declined the challenge.").arg(c.value(QLatin1String("destUser")).toObject()
                                                                       .value(QLatin1String("name")).toString()),
                             Info);
        }
        removeOffer(id);
    }
}

void LichessClient::removeOffer(const QString &id)
{
    QVector<Offer> list = offers();
    for (int i = list.size() - 1; i >= 0; --i)
        if (list.at(i).id == id)
            list.remove(i);
    if (list.size() != offers().size())
        setOffers(list);
}

void LichessClient::openGame(const QString &gameId)
{
    m_gameId = gameId;
    m_serverMoves.clear();
    m_opponentOffersDraw = false;
    m_outgoingChallenge.clear();
    if (m_seek)
        m_seek->abort();
    emit seeking(false);
    setOffers({});
    if (m_gameStream)
        m_gameStream->abort();
    m_gameReader.clear();
    m_gameStream = request("GET", QStringLiteral("/api/board/game/stream/") + gameId);
    QNetworkReply *r = m_gameStream;
    connect(r, &QNetworkReply::readyRead, this, [this, r] {
        for (const QJsonObject &o : m_gameReader.feed(r->readAll()))
            onGameLine(o);
    });
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        const QByteArray rest = r->readAll();
        if (m_closing || r->error() == QNetworkReply::OperationCanceledError)
            return;
        if (r->error() != QNetworkReply::NoError)
            emit errorOccurred(replyError(r, rest));
        if (inGame() && m_gameStream == r)
            finishGame(Result::Unknown, tr("The connection to the game was lost."));
    });
}

void LichessClient::onGameLine(const QJsonObject &obj)
{
    const QString type = obj.value(QLatin1String("type")).toString();
    if (type == QLatin1String("gameFull")) {
        GameStart g;
        g.id = obj.value(QLatin1String("id")).toString();
        const QJsonObject w = obj.value(QLatin1String("white")).toObject();
        const QJsonObject b = obj.value(QLatin1String("black")).toObject();
        g.white = playerName(w);
        g.black = playerName(b);
        g.whiteRating = w.value(QLatin1String("rating")).toInt();
        g.blackRating = b.value(QLatin1String("rating")).toInt();
        g.localColor = b.value(QLatin1String("id")).toString().toLower() == m_userId ? Black : White;
        const QString fen = obj.value(QLatin1String("initialFen")).toString();
        g.startFen = fen == QLatin1String("startpos") ? QString() : fen;
        const QJsonObject clock = obj.value(QLatin1String("clock")).toObject();
        g.baseMs = qint64(clock.value(QLatin1String("initial")).toDouble());
        g.incrementMs = qint64(clock.value(QLatin1String("increment")).toDouble());
        g.rated = obj.value(QLatin1String("rated")).toBool();
        const QString speed = obj.value(QLatin1String("speed")).toString();
        g.event = QStringLiteral("Lichess %1 %2 game").arg(g.rated ? QStringLiteral("rated") : QStringLiteral("casual"), speed);
        g.site = m_base.toString() + QLatin1Char('/') + g.id;
        const QJsonObject state = obj.value(QLatin1String("state")).toObject();
        g.moves = state.value(QLatin1String("moves")).toString().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        g.whiteMs = qint64(state.value(QLatin1String("wtime")).toDouble());
        g.blackMs = qint64(state.value(QLatin1String("btime")).toDouble());
        m_lastOpponent = g.localColor == White ? b.value(QLatin1String("id")).toString() : w.value(QLatin1String("id")).toString();
        m_serverMoves = g.moves;
        m_movePending = false;
        beginGame(g);
        onGameState(state);
    } else if (type == QLatin1String("gameState")) {
        onGameState(obj);
    } else if (type == QLatin1String("chatLine")) {
        const QString user = obj.value(QLatin1String("username")).toString();
        if (user.compare(userName(), Qt::CaseInsensitive) != 0)
            emit message(QStringLiteral("%1: %2").arg(user, obj.value(QLatin1String("text")).toString()), Chat);
    } else if (type == QLatin1String("opponentGone")) {
        if (obj.value(QLatin1String("gone")).toBool()) {
            const int secs = obj.value(QLatin1String("claimWinInSeconds")).toInt();
            emit message(secs > 0 ? tr("Your opponent left the game. You can claim the win in %n second(s) "
                                       "(Lichess, button on the website).", nullptr, secs)
                                  : tr("Your opponent left the game."),
                         Info);
        } else {
            emit message(tr("Your opponent is back."), Info);
        }
    }
}

void LichessClient::onGameState(const QJsonObject &state)
{
    if (!inGame())
        return;
    const QStringList moves = state.value(QLatin1String("moves")).toString().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    m_serverMoves = moves;
    // Our move is on its way and this state (a draw offer ...) is from before it: it stays.
    const QStringList have = this->moves();
    if (!m_movePending || moves.size() != have.size() - 1 || have.mid(0, moves.size()) != moves) {
        m_movePending = false;
        setMoves(moves);
    }
    const QString status = state.value(QLatin1String("status")).toString();
    const bool running = status == QLatin1String("started");
    emit clocksChanged(qint64(state.value(QLatin1String("wtime")).toDouble()),
                       qint64(state.value(QLatin1String("btime")).toDouble()), running && moves.size() >= 2);
    const bool oppDraw = game().localColor == White ? state.value(QLatin1String("bdraw")).toBool()
                                                    : state.value(QLatin1String("wdraw")).toBool();
    if (oppDraw && !m_opponentOffersDraw)
        emit drawOffered();
    m_opponentOffersDraw = oppDraw;
    if (status != QLatin1String("started") && status != QLatin1String("created")) {
        const QString winner = state.value(QLatin1String("winner")).toString();
        m_gameId.clear();
        finishGame(lichessResult(status, winner), statusText(status, winner));
    }
}

void LichessClient::sendMove(const QString &uci)
{
    if (!inGame() || m_gameId.isEmpty())
        return;
    post(QStringLiteral("/api/board/game/%1/move/%2").arg(m_gameId, uci), QByteArray(), QStringLiteral("move"));
    QStringList list = moves();
    list.append(uci);
    m_movePending = true;
    setMoves(list); // counted at once; the server's state confirms it
}

void LichessClient::resign()
{
    if (!m_gameId.isEmpty())
        post(QStringLiteral("/api/board/game/%1/resign").arg(m_gameId));
}

void LichessClient::abort()
{
    if (!m_gameId.isEmpty())
        post(QStringLiteral("/api/board/game/%1/abort").arg(m_gameId));
}

void LichessClient::offerDraw()
{
    if (!m_gameId.isEmpty())
        post(QStringLiteral("/api/board/game/%1/draw/yes").arg(m_gameId));
}

void LichessClient::declineDraw()
{
    if (!m_gameId.isEmpty())
        post(QStringLiteral("/api/board/game/%1/draw/no").arg(m_gameId));
}

void LichessClient::rematch()
{
    if (m_lastOpponent.isEmpty())
        return;
    SeekParams p = m_lastParams;
    p.minutes = int(game().baseMs / 60000);
    p.incrementSec = int(game().incrementMs / 1000);
    p.rated = game().rated;
    p.color = game().localColor == White ? QStringLiteral("black") : QStringLiteral("white");
    p.opponent = m_lastOpponent;
    challenge(p);
}

void LichessClient::seek(const SeekParams &params)
{
    m_lastParams = params;
    if (!params.opponent.isEmpty()) {
        challenge(params);
        return;
    }
    if (m_seek)
        m_seek->abort();
    const QString color = params.color.isEmpty() ? QStringLiteral("random") : params.color;
    // the seek stays open as long as this request runs
    m_seek = request("POST", QStringLiteral("/api/board/seek"),
                     form({ { QStringLiteral("rated"), params.rated ? QStringLiteral("true") : QStringLiteral("false") },
                            { QStringLiteral("time"), QString::number(params.minutes) },
                            { QStringLiteral("increment"), QString::number(params.incrementSec) },
                            { QStringLiteral("variant"), QStringLiteral("standard") },
                            { QStringLiteral("color"), color } }));
    QNetworkReply *r = m_seek;
    emit seeking(true);
    emit message(tr("Looking for an opponent: %1+%2 ...").arg(params.minutes).arg(params.incrementSec), Info);
    connect(r, &QNetworkReply::readyRead, r, [r] { r->readAll(); });
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        const QByteArray data = r->readAll();
        if (m_seek == r)
            emit seeking(false);
        if (r->error() != QNetworkReply::NoError && r->error() != QNetworkReply::OperationCanceledError && !m_closing)
            emit errorOccurred(replyError(r, data));
    });
}

void LichessClient::challenge(const SeekParams &params)
{
    const QString color = params.color.isEmpty() ? QStringLiteral("random") : params.color;
    QNetworkReply *r = request("POST", QStringLiteral("/api/challenge/") + params.opponent.trimmed(),
                               form({ { QStringLiteral("rated"), params.rated ? QStringLiteral("true") : QStringLiteral("false") },
                                      { QStringLiteral("clock.limit"), QString::number(params.minutes * 60) },
                                      { QStringLiteral("clock.increment"), QString::number(params.incrementSec) },
                                      { QStringLiteral("color"), color },
                                      { QStringLiteral("variant"), QStringLiteral("standard") } }));
    const QString who = params.opponent.trimmed();
    connect(r, &QNetworkReply::finished, this, [this, r, who] {
        r->deleteLater();
        const QByteArray data = r->readAll();
        if (r->error() != QNetworkReply::NoError) {
            emit errorOccurred(replyError(r, data));
            return;
        }
        QJsonObject o = QJsonDocument::fromJson(data).object();
        if (o.contains(QLatin1String("challenge")))
            o = o.value(QLatin1String("challenge")).toObject();
        m_outgoingChallenge = o.value(QLatin1String("id")).toString();
        emit seeking(true);
        emit message(tr("Challenge sent to %1; waiting for the answer ...").arg(who), Info);
    });
}

void LichessClient::cancelSeek()
{
    if (m_seek)
        m_seek->abort();
    if (!m_outgoingChallenge.isEmpty()) {
        post(QStringLiteral("/api/challenge/%1/cancel").arg(m_outgoingChallenge));
        m_outgoingChallenge.clear();
    }
    emit seeking(false);
}

void LichessClient::acceptOffer(const QString &id)
{
    post(QStringLiteral("/api/challenge/%1/accept").arg(id));
    removeOffer(id);
}

void LichessClient::declineOffer(const QString &id)
{
    post(QStringLiteral("/api/challenge/%1/decline").arg(id));
    removeOffer(id);
}

void LichessClient::sendText(const QString &text)
{
    const QString t = text.trimmed();
    if (t.isEmpty())
        return;
    if (!inGame()) {
        emit message(tr("Messages go to the opponent of a running game."), Info);
        return;
    }
    emit message(QStringLiteral("%1: %2").arg(userName(), t), Own);
    post(QStringLiteral("/api/board/game/%1/chat").arg(m_gameId),
         form({ { QStringLiteral("room"), QStringLiteral("player") }, { QStringLiteral("text"), t } }));
}

void LichessClient::disconnectFromServer()
{
    withdrawTournament(); // otherwise Lichess keeps pairing the absent player
    m_friendsTimer->stop();
    m_closing = true;
    for (QNetworkReply *r : { m_seek.data(), m_gameStream.data(), m_events.data() })
        if (r)
            r->abort();
    if (inGame())
        finishGame(Result::Unknown, tr("Disconnected from Lichess."));
    setState(State::Disconnected);
    emit message(tr("Disconnected from Lichess."), Info);
}

// ---------------------------------------------------------------------------
// Tournaments and friends

QVector<LichessTournament> parseLichessTournaments(const QJsonObject &o)
{
    QVector<LichessTournament> list;
    for (const char *group : { "started", "created" }) {
        for (const QJsonValue &v : o.value(QLatin1String(group)).toArray()) {
            const QJsonObject t = v.toObject();
            const QString variant = t.value(QLatin1String("variant")).toObject().value(QLatin1String("key")).toString();
            if (!variant.isEmpty() && variant != QLatin1String("standard"))
                continue; // mbChess plays standard chess only
            if (t.value(QLatin1String("position")).isObject())
                continue; // thematic start position
            LichessTournament x;
            x.id = t.value(QLatin1String("id")).toString();
            x.name = t.value(QLatin1String("fullName")).toString();
            const QJsonObject clock = t.value(QLatin1String("clock")).toObject();
            x.minutes = int(clock.value(QLatin1String("limit")).toDouble() / 60);
            x.incrementSec = clock.value(QLatin1String("increment")).toInt();
            x.durationMin = t.value(QLatin1String("minutes")).toInt();
            x.rated = t.value(QLatin1String("rated")).toBool(true);
            x.started = t.value(QLatin1String("status")).toInt() == 20 || qstrcmp(group, "started") == 0;
            x.players = t.value(QLatin1String("nbPlayers")).toInt();
            x.startsAt = QDateTime::fromMSecsSinceEpoch(qint64(t.value(QLatin1String("startsAt")).toDouble()), Qt::UTC);
            x.finishesAt = QDateTime::fromMSecsSinceEpoch(qint64(t.value(QLatin1String("finishesAt")).toDouble()), Qt::UTC);
            x.perf = t.value(QLatin1String("perf")).toObject().value(QLatin1String("key")).toString();
            if (!x.id.isEmpty())
                list << x;
        }
    }
    return list;
}

void LichessClient::refreshTournaments()
{
    QNetworkReply *r = request("GET", QStringLiteral("/api/tournament"));
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        const QByteArray data = r->readAll();
        if (r->error() != QNetworkReply::NoError) {
            emit errorOccurred(replyError(r, data));
            return;
        }
        m_tournaments = parseLichessTournaments(QJsonDocument::fromJson(data).object());
        const bool stillThere = std::any_of(m_tournaments.cbegin(), m_tournaments.cend(),
                                            [this](const LichessTournament &t) { return t.id == m_joinedTournament; });
        if (!stillThere)
            m_joinedTournament.clear(); // finished
        emit tournamentsChanged();
    });
}

void LichessClient::joinTournament(const QString &id)
{
    if (id.isEmpty() || !isConnected())
        return;
    if (!m_joinedTournament.isEmpty() && m_joinedTournament != id)
        withdrawTournament();
    QString name = id;
    for (const LichessTournament &t : m_tournaments)
        if (t.id == id)
            name = t.name;
    QNetworkReply *r = request("POST", QStringLiteral("/api/tournament/%1/join").arg(id));
    connect(r, &QNetworkReply::finished, this, [this, r, id, name] {
        r->deleteLater();
        const QByteArray data = r->readAll();
        if (r->error() != QNetworkReply::NoError) {
            emit errorOccurred(replyError(r, data));
            return;
        }
        m_joinedTournament = id;
        emit message(tr("You take part in \"%1\". Lichess pairs you after each game; leave the tournament "
                        "to stop.").arg(name),
                     Info);
        emit tournamentsChanged();
        refreshTournaments();
    });
}

void LichessClient::withdrawTournament()
{
    if (m_joinedTournament.isEmpty())
        return;
    post(QStringLiteral("/api/tournament/%1/withdraw").arg(m_joinedTournament));
    m_joinedTournament.clear();
    emit message(tr("You have left the tournament."), Info);
    emit tournamentsChanged();
}

void LichessClient::refreshFriends()
{
    QNetworkReply *r = request("GET", QStringLiteral("/api/rel/following"));
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        const QByteArray data = r->readAll();
        if (r->error() != QNetworkReply::NoError) {
            emit message(replyError(r, data), Info); // not essential: no error box
            return;
        }
        NdjsonReader reader;
        QVector<LichessFriend> list;
        QStringList ids;
        for (const QJsonObject &u : reader.feed(data + '\n')) {
            LichessFriend f;
            f.id = u.value(QLatin1String("id")).toString();
            f.name = u.value(QLatin1String("username")).toString();
            f.title = u.value(QLatin1String("title")).toString();
            if (f.id.isEmpty())
                continue;
            for (const LichessFriend &old : std::as_const(m_friends))
                if (old.id == f.id) {
                    f.online = old.online;
                    f.playing = old.playing;
                }
            list << f;
            ids << f.id;
        }
        m_friends = list;
        emit friendsChanged();
        updateFriendStatus(ids);
    });
}

void LichessClient::updateFriendStatus(const QStringList &ids)
{
    for (int from = 0; from < ids.size(); from += 100) { // at most 100 per request
        const QStringList part = ids.mid(from, 100);
        QNetworkReply *r = request("GET", QStringLiteral("/api/users/status?ids=") + part.join(QLatin1Char(',')));
        connect(r, &QNetworkReply::finished, this, [this, r] {
            r->deleteLater();
            const QByteArray data = r->readAll();
            if (r->error() != QNetworkReply::NoError)
                return;
            bool changed = false;
            for (const QJsonValue &v : QJsonDocument::fromJson(data).array()) {
                const QJsonObject s = v.toObject();
                const QString id = s.value(QLatin1String("id")).toString();
                for (LichessFriend &f : m_friends)
                    if (f.id == id) {
                        const bool online = s.value(QLatin1String("online")).toBool();
                        const bool playing = s.value(QLatin1String("playing")).toBool();
                        changed = changed || online != f.online || playing != f.playing;
                        f.online = online;
                        f.playing = playing;
                    }
            }
            if (changed) {
                // online players first
                std::stable_sort(m_friends.begin(), m_friends.end(), [](const LichessFriend &a, const LichessFriend &b) {
                    return a.online > b.online;
                });
                emit friendsChanged();
            }
        });
    }
}

void LichessClient::challengePlayer(const QString &name, const SeekParams &params)
{
    SeekParams p = params;
    p.opponent = name;
    seek(p);
}

} // namespace mbc::net
