// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - games between the players of the player management (players.h): a single
// game or a rated game (challenge), a match over several games, and tournaments as round
// robin (single or double) or Swiss system. Two players play at one board (or a DGT
// board); results come from the game on the board or are entered by hand (a game
// played on a wooden board).
// In a rated event both players' mbChess ratings change (rated::finishBetweenPlayers).
//
// Each event is a JSON file in <AppDataLocation>/events/<id>.json, its games are
// collected in <id>.pgn next to it.
// Later the online games may add players of another computer (an empty profile id with
// a name); the functions below only need ids and names.
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace events {

enum class Type { Game = 0, Match, RoundRobin, Swiss };

struct Pairing
{
    int round = 1;            // 1-based
    int board = 1;            // 1-based within the round
    QString white;            // player ids
    QString black;            // empty: bye (Swiss: one point, no game)
    double whiteScore = -1;   // 1, 0.5, 0; -1 = not played yet
    bool byHand = false;      // result entered by hand

    bool isBye() const { return black.isEmpty(); }
    bool played() const { return whiteScore >= 0; }
};

struct Event
{
    QString id;
    QString name;
    Type type = Type::Game;
    QStringList players;      // ids, in the order of the start list (Swiss: by rating)
    QStringList names;        // names at the start (players may be deleted later)
    bool rated = false;
    bool doubleRound = false; // round robin: everyone plays everyone twice
    int rounds = 1;           // Swiss: rounds; match: games
    qint64 baseMs = 0;        // time control (0: no clock)
    qint64 incrementMs = 0;
    QString created;          // ISO date
    int pairedRounds = 0;     // rounds with pairings (Swiss pairs round by round)
    QVector<Pairing> pairings;

    bool isValid() const { return !id.isEmpty(); }
    bool isTournament() const { return type == Type::RoundRobin || type == Type::Swiss; }
    int totalRounds() const;
    bool finished() const;            // all rounds paired and played
    bool roundComplete(int round) const;
    int nextOpenPairing() const;      // index of the first game not played, -1 if none
    QString playerName(const QString &id) const; // current name, or the one at the start
};

QString typeName(Type t);
QString statusText(const Event &e);   // "Round 2 of 5", "finished", ...
QString resultText(double whiteScore); // "1-0", "½-½", "0-1"
QString timeControlText(const Event &e);

// Time controls offered for events (minutes + increment in seconds; 0/0 = no clock)
struct TimeChoice
{
    int minutes, increment;
};
QVector<TimeChoice> timeChoices();

// A new event with its pairings (Swiss: the first round). colorFirst: in a game or
// match, true = players[0] has White in the first game.
Event create(const QString &name, Type type, const QStringList &playerIds, bool rated, int rounds,
             bool doubleRound, qint64 baseMs, qint64 incrementMs, bool colorFirst = true);

QVector<Event> all();                 // newest first
Event load(const QString &id);
bool save(const Event &e);
void remove(const QString &id);
QString folder();
QString pgnFile(const QString &id);
bool appendPgn(const QString &id, const QString &pgn);

// Records a result (the game was not played yet): statistics and, in a rated event, the
// ratings of both players change. Swiss: the next round is paired when this one is
// complete. Returns false if the pairing was played already.
bool setResult(Event &e, int index, double whiteScore, bool byHand);

// Swiss: pairs the next round (all games of the last one are played). False if all
// rounds are paired or the round is not complete.
bool pairNextRound(Event &e);

struct Standing
{
    QString id;
    QString name;
    double points = 0;
    int games = 0;
    int wins = 0;
    double buchholz = 0;      // sum of the opponents' points (Swiss)
    double sonneborn = 0;     // Sonneborn-Berger (round robin)
    int rank = 0;             // shared ranks for equal values
};
QVector<Standing> standings(const Event &e);

// Round robin crosstable: cell (row, column) as text ("1", "½", "0", two games: "1½")
QString crossCell(const Event &e, const QString &rowId, const QString &columnId);

// The JSON of an event file (the club server sends it to the other computers)
QJsonObject toJsonObject(const Event &e);
Event fromJsonObject(const QString &id, const QJsonObject &o);

} // namespace events
