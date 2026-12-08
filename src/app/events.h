// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - games between players: a single game or a rated game (challenge), a match
// over several games, and tournaments as round robin (single or double) or Swiss system,
// also for a club evening: participants of the player management (players.h) and
// guests (other clubs) with Elo, DWZ, title and club; results from the game on the board
// (also a DGT board), by hand on a round sheet or as forfeits; withdrawals and pauses;
// standings with selectable tie-breaks.
// In a rated event both players' mbChess ratings change (rated::finishBetweenPlayers);
// guests have no mbChess rating.
//
// Each event is a JSON file in <AppDataLocation>/events/<id>.json, its games are
// collected in <id>.pgn next to it. The club server (clubsync.*) sends both to the other
// club computers; results of different boards entered on different computers are merged
// (mergeResults).
//
// The functions in eventlogic.cpp (pairings, standings, edits, JSON) use only the data
// of the event; events.cpp adds the files and the player management.
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace events {

enum class Type { Game = 0, Match, RoundRobin, Swiss };

// How a game ended without being played
enum class Forfeit { None = 0, WhiteWins = 1, BlackWins = 2, Both = 3 };

struct Pairing
{
    int round = 1;            // 1-based
    int board = 1;            // 1-based within the round
    QString white;            // player ids
    QString black;            // empty: bye or pause (Swiss: no game)
    double whiteScore = -1;   // 1, 0.5, 0; -1 = not played yet. Bye/pause: the points
    bool byHand = false;      // result entered by hand
    Forfeit forfeit = Forfeit::None; // +:-, -:+, -:-
    bool absent = false;      // bye: the player asked for a pause (not the pairing bye)
    QString playingOn;        // the computer this game is being played on right now

    bool isBye() const { return black.isEmpty(); }
    bool played() const { return whiteScore >= 0; }
    bool isForfeit() const { return forfeit != Forfeit::None; }
    bool isGame() const { return !isBye() && played() && !isForfeit(); } // over the board
    double blackScore() const { return forfeit == Forfeit::Both ? 0.0 : 1.0 - whiteScore; }
};

// One participant of an event, parallel to Event::players. A player of the player
// management has a profile id ("p3"), a guest an id of its own ("g-…").
struct Participant
{
    QString name;             // "First Last" as shown
    QString title;            // GM, IM, FM, WGM, CM, ...
    QString club;
    QString federation;       // FIDE country code, e.g. GER
    QString fideId;
    QString birthYear;
    int elo = 0;              // FIDE Elo (0: none)
    int dwz = 0;              // German DWZ (0: none)
    int mbchessElo = 0;       // mbChess rating of a profile (filled when loaded, not stored)
    int withdrawnAfter = -1;  // -1: plays; n: withdrew after round n (no games from n+1)
    QVector<int> pauses;      // Swiss: rounds the player sits out (asked for a pause)

    bool withdrawn() const { return withdrawnAfter >= 0; }
};

// What the start list and the rating calculations use
enum class RatingBase { Elo = 0, Dwz, MbChess };

struct Event
{
    QString id;
    QString name;
    Type type = Type::Game;
    QStringList players;      // ids, in the order of the start list (Swiss: by rating)
    QStringList names;        // names (players may be deleted later; guests: their name)
    QVector<Participant> participants; // parallel to players
    bool rated = false;
    bool doubleRound = false; // round robin: everyone plays everyone twice
    int rounds = 1;           // Swiss: rounds; match: games
    qint64 baseMs = 0;        // time control (0: no clock)
    qint64 incrementMs = 0;
    QString created;          // ISO date
    QString site;             // town of the tournament
    QString arbiter;
    QString endDate;          // ISO date, empty: not finished yet
    RatingBase ratingBase = RatingBase::Elo;
    double byePoints = 1.0;   // Swiss: points of the pairing bye
    double pausePoints = 0.0; // Swiss: points for an announced pause
    QStringList tiebreaks;    // keys of tiebreakKeys(), in order
    int pairedRounds = 0;     // rounds with pairings (Swiss pairs round by round)
    QVector<Pairing> pairings;

    bool isValid() const { return !id.isEmpty(); }
    bool isTournament() const { return type == Type::RoundRobin || type == Type::Swiss; }
    int totalRounds() const;
    bool finished() const;             // all rounds paired and played
    bool roundComplete(int round) const;
    bool roundStarted(int round) const; // a result of this round is there
    bool started() const;              // any result
    int currentRound() const;          // round of the first open game, else the last paired one
    int nextOpenPairing() const;       // index of the first game not played, -1 if none
    QString playerName(const QString &id) const; // name in this event
    int indexOf(const QString &id) const { return int(players.indexOf(id)); }
    Participant participant(const QString &id) const;
};

QString typeName(Type t);
QString statusText(const Event &e);    // "Round 2 of 5", "finished", ...
QString resultText(double whiteScore); // "1-0", "½-½", "0-1"
QString resultText(const Pairing &p);  // also "+:-", "-:+", "-:-", byes
QString pointsText(double points);     // "2½"
QString timeControlText(const Event &e);
QString ratingBaseName(RatingBase b);

// Time controls offered for events (minutes + increment in seconds; 0/0 = no clock)
struct TimeChoice
{
    int minutes, increment;
};
QVector<TimeChoice> timeChoices();

// --- data only (eventlogic.cpp) ---

QString newGuestId();
bool isGuestId(const QString &id);

// The rating of a participant for the start list and the rating calculations
int ratingOf(const Event &e, const QString &id);

// A new event with its pairings (Swiss: the first round, start list by rating).
// colorFirst: in a game or match, true = ids[0] has White in the first game.
Event createWith(const QString &name, Type type, const QStringList &ids, const QVector<Participant> &participants,
                 bool rated, int rounds, bool doubleRound, qint64 baseMs, qint64 incrementMs, bool colorFirst = true);

// Records a result in the event only (no statistics): see setResult below.
bool applyResult(Event &e, int index, double whiteScore, bool byHand, Forfeit forfeit = Forfeit::None);

// Changes a result that is there already (a mistake on the round sheet). Statistics and
// ratings stay as they are. Swiss: only while the next round is not paired.
bool canCorrect(const Event &e, int index);
bool correctResult(Event &e, int index, double whiteScore, Forfeit forfeit);

// Swiss: pairs the next round (all games of the last one are played). False if all
// rounds are paired or the round is not complete.
bool pairNextRound(Event &e);
// Swiss: pairs the current round again (no result in it yet), e.g. after a late entry
bool canRepairRound(const Event &e);
bool repairRound(Event &e);
// Before the first result of a round: swap the colours of a game, or the black players
// of two games of the same round
bool canEditPairing(const Event &e, int index);
bool swapColours(Event &e, int index);
bool swapOpponents(Event &e, int indexA, int indexB);

// Participants. Round robin: only before the first result (all games are paired again).
// Swiss: until the last round is paired; a late entry plays from the next round on.
bool canAddParticipant(const Event &e);
bool addParticipant(Event &e, const QString &id, const Participant &p);
bool canRemoveParticipant(const Event &e);
bool removeParticipant(Event &e, const QString &id);
// Withdraws a player: open games become forfeit wins of the opponents, a Swiss player
// is not paired any more.
bool withdraw(Event &e, const QString &id);
// Swiss: the player sits out this (not yet paired) round; on = false takes it back
bool setPause(Event &e, const QString &id, int round, bool on);

// Tie-breaks
QStringList tiebreakKeys();
QStringList defaultTiebreaks(Type t);
QString tiebreakName(const QString &key);  // "Buchholz", ...
QString tiebreakShort(const QString &key); // "BH", ...
QString tiebreakHelp(const QString &key);  // one sentence
bool tiebreakIsRating(const QString &key); // shown without decimals

struct Standing
{
    QString id;
    QString name;
    int startRank = 0;          // 1-based position in the start list
    double points = 0;
    int games = 0;              // games over the board
    int wins = 0;
    int draws = 0;
    int losses = 0;
    double buchholz = 0;        // sum of the opponents' points
    double sonneborn = 0;       // Sonneborn-Berger
    QVector<double> tiebreaks;  // values of Event::tiebreaks, in that order
    QVector<double> afterRound; // points after round 1, 2, ... (progress table)
    int rank = 0;               // shared ranks for equal values
};
QVector<Standing> standings(const Event &e);

// Round robin crosstable: cell (row, column) as text ("1", "½", "0", two games: "1½",
// forfeit: "+", "-")
QString crossCell(const Event &e, const QString &rowId, const QString &columnId);
// Swiss: the cell of a player in a round: "12w1" (opponent's start number, colour,
// result), "12w+" (forfeit), "F" (bye), "P" (pause), "" (not paired)
QString swissCell(const Event &e, const QString &id, int round);

// Results of the same event from two computers: results that only `other` has are
// taken over (a Swiss round is paired when it is complete then). True if `e` changed.
bool mergeResults(Event &e, const Event &other);
// The games of two PGN texts of the same event, without doubles
QString mergePgn(const QString &a, const QString &b);

// The JSON of an event file (the club server sends it to the other computers)
QJsonObject toJsonObject(const Event &e);
Event fromJsonObject(const QString &id, const QJsonObject &o);

// --- files and player management (events.cpp) ---

// Like createWith; profiles get their participant data (club, Elo) from the player management
Event create(const QString &name, Type type, const QStringList &playerIds, bool rated, int rounds,
             bool doubleRound, qint64 baseMs, qint64 incrementMs, bool colorFirst = true);
// Participant data of a profile (name, club, Elo, town)
Participant participantOfProfile(const QString &id);

QVector<Event> all();                 // newest first
Event load(const QString &id);
bool save(const Event &e);
void remove(const QString &id);
QString folder();
QString pgnFile(const QString &id);
bool appendPgn(const QString &id, const QString &pgn);

// Records a result (the game was not played yet): statistics and, in a rated event, the
// ratings of both players change (not for forfeits). Swiss: the next round is paired
// when this one is complete. Returns false if the pairing was played already.
bool setResult(Event &e, int index, double whiteScore, bool byHand, Forfeit forfeit = Forfeit::None);

} // namespace events
