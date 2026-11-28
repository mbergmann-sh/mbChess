// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - a game over the network: the common interface of FICS, Lichess and mbChess'
// own protocol. A Session logs in to a server (or connects to another mbChess), finds an
// opponent and then reports the game: its start, the moves of both sides, the clocks and
// the end. The program passes the local player's moves on with sendMove().
//
// Moves are reported as the whole list of UCI moves since the start (movesChanged): the
// program compares it with its own game, adds what is new and starts again if the server
// took moves back. So it does not matter whether the server echoes the own moves.
#pragma once

#include <chesscore/game.h>
#include <chesscore/types.h>

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace mbc::net {

// A game that begins (or is already running when the session connects)
struct GameStart
{
    QString id;               // the server's number or id of the game
    QString white, black;     // names
    int whiteRating = 0, blackRating = 0;  // 0: none (guests)
    Color localColor = White; // the colour of the player at this mbChess
    QString startFen;         // empty: the normal start position
    QStringList moves;        // UCI moves played already (resumed games)
    qint64 baseMs = 0, incrementMs = 0;    // 0/0: no clock (correspondence)
    qint64 whiteMs = 0, blackMs = 0;       // the clocks now
    bool rated = false;
    QString event;            // PGN Event, e.g. "FICS unrated blitz game"
    QString site;             // PGN Site, e.g. "freechess.org"
};

// An open seek or a challenge someone sent (FICS seeks, Lichess challenges)
struct Offer
{
    QString id;               // what acceptOffer() needs
    QString player;
    int rating = 0;
    qint64 baseMs = 0, incrementMs = 0;
    bool rated = false;
    QString kind;             // "blitz", "lightning", "standard", ...
    QString color;            // "white", "black" or empty
    bool challenge = false;   // a challenge to us (otherwise a seek anyone can take)
    QString text() const;     // one line for lists
};

// What to look for: seek / challenge parameters
struct SeekParams
{
    int minutes = 10;
    int incrementSec = 0;
    bool rated = false;
    QString color;            // "white", "black" or empty (random)
    QString opponent;         // a direct challenge to this player, empty: open seek
};

class Session : public QObject
{
    Q_OBJECT
public:
    enum class State { Disconnected, Connecting, LoggingIn, Online, Playing };
    Q_ENUM(State)

    explicit Session(QObject *parent = nullptr);

    virtual QString serviceName() const = 0;   // "FICS", "Lichess", "mbChess"
    State state() const { return m_state; }
    bool isConnected() const { return m_state == State::Online || m_state == State::Playing; }
    bool inGame() const { return m_state == State::Playing; }
    QString userName() const { return m_userName; }
    const GameStart &game() const { return m_game; }
    const QStringList &moves() const { return m_moves; }
    const QVector<Offer> &offers() const { return m_offers; }

    // --- During a game ---
    virtual void sendMove(const QString &uci) = 0;
    virtual void resign() = 0;
    virtual void abort() = 0;            // without result (only in the first moves)
    virtual void offerDraw() = 0;        // also accepts an offer of the opponent
    virtual void declineDraw() = 0;
    // The clock of this side shows 0 here (FICS needs a "flag" claim, mbChess' own
    // protocol: the side whose time ran out says so).
    virtual void flagFell(Color side) { Q_UNUSED(side); }
    virtual bool canRematch() const { return false; }
    virtual void rematch() {}

    // --- Finding a game ---
    virtual void seek(const SeekParams &params) = 0;
    virtual void cancelSeek() = 0;
    virtual void acceptOffer(const QString &id) = 0;
    virtual void declineOffer(const QString &id) { Q_UNUSED(id); }

    // A line typed into the console: a server command (FICS) or a chat message.
    virtual void sendText(const QString &text) = 0;
    virtual void disconnectFromServer() = 0;

signals:
    void stateChanged(mbc::net::Session::State state);
    void gameStarted(const mbc::net::GameStart &game);
    void movesChanged(const QStringList &moves);
    // the clocks after a move or a resync; running: the side to move's clock runs
    void clocksChanged(qint64 whiteMs, qint64 blackMs, bool running);
    void gameEnded(mbc::Result result, const QString &reason);
    void drawOffered();                   // by the opponent
    void offersChanged();
    void seeking(bool on);
    // text for the console: server output, chat, notes of mbChess
    void message(const QString &text, int kind);
    void errorOccurred(const QString &text);

public:
    enum MessageKind { ServerText = 0, Chat, Info, Error, Own };

protected:
    void setState(State s);
    void setUserName(const QString &name) { m_userName = name; }
    void beginGame(const GameStart &g);   // state Playing, emits gameStarted
    void setMoves(const QStringList &moves);
    void finishGame(Result result, const QString &reason);  // back to Online
    void setOffers(const QVector<Offer> &offers);
    GameStart &mutableGame() { return m_game; }

private:
    State m_state = State::Disconnected;
    QString m_userName;
    GameStart m_game;
    QStringList m_moves;
    QVector<Offer> m_offers;
};

// Helpers shared by the protocols
// "e1h1" style castling (king takes rook, Chess960 notation) as "e1g1" if the position needs it
Move parseUciLenient(const Position &pos, const QString &uci);
// The UCI move that leads from 'before' to a position with the pieces of 'after'.
// Null if no legal move does. (FICS sends positions, not moves.)
Move moveBetween(const Position &before, const Position &after);

} // namespace mbc::net

Q_DECLARE_METATYPE(mbc::net::GameStart)
