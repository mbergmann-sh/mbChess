// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - the ranking list of the players (menu File > Ranking list of the players):
// the data behind the bar chart of rankingdialog.*.
//
// An Entry is everything the ranking knows of one player: name, club, the mbChess rating
// with its history, the official Elo/DWZ and the games against other players and against
// the computer. rank() sorts entries by one criterion and gives shared ranks.
//
// Where the entries come from is kept apart from the ranking itself: collect() asks
// every registered provider. The players of this computer (players.h, ratedgame.h) are
// always the first provider (rankingsource.cpp). A later synchronisation of the member
// database between the computers of a club only has to add a provider (or fill the
// player management itself); the ranking and the chart stay as they are.
// Entries of several providers with the same key() are merged (see merge()).
#pragma once

#include <QDate>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

namespace ranking {

struct Results
{
    int wins = 0, draws = 0, losses = 0;
    int games() const { return wins + draws + losses; }
    double points() const { return wins + 0.5 * draws; }
    // 0..100; -1 without games
    double percent() const { return games() > 0 ? 100.0 * points() / games() : -1.0; }
};

struct RatingPoint
{
    QDate date;
    int rating = 0;
};

struct Entry
{
    QString id;               // profile id of the player management ("p1", ...)
    QString origin;           // where the entry comes from: empty = this computer, else the computer's name
    QString name;             // "Michael Bergmann"
    QString club;
    QString city;
    int level = 1;            // players::Level
    int rating = 0;           // mbChess rating (rated games)
    int startRating = 0;      // the rating before the first rated game
    int ratedGames = 0;
    int officialElo = 0;      // Elo/DWZ of the federation, 0 = none
    Results vsPlayers;        // games between players (challenges, matches, tournaments)
    Results vsComputer;
    QVector<RatingPoint> history; // oldest first (the newest values the player management keeps)
    bool active = false;      // the player logged in on this computer

    // Identity of a player across computers: the id, plus the origin when it is another computer
    QString key() const { return origin.isEmpty() ? id : origin + QLatin1Char('/') + id; }
    int progress() const { return rating - startRating; }
};

enum class Criterion {
    Rating = 0,        // mbChess rating
    Progress,          // rating now minus start rating
    Official,          // Elo/DWZ of the federation
    Points,            // points against other players (club games, matches, tournaments)
    Percent,           // percentage against other players
    Games,             // games against other players (bar: won / drawn / lost)
    ComputerPercent,   // percentage against the computer
};
const int kCriterionCount = 7;

QString criterionName(Criterion c);
QString criterionDescription(Criterion c);
// The value of an entry by the criterion; false if the entry has none (no games, no Elo, ...)
bool value(const Entry &e, Criterion c, double *v);
// "1350", "+120", "7½", "64 %", "12"
QString valueText(Criterion c, double v);
// Criteria that need games: entries below minGames are not ranked
bool needsGames(Criterion c);
// The bar shows won / drawn / lost
bool isStacked(Criterion c);
// The results the bar of a stacked criterion is made of
Results resultsFor(const Entry &e, Criterion c);

struct Row
{
    Entry entry;
    double value = 0;
    bool ranked = false;      // false: no value (shown at the end, without a rank)
    int rank = 0;             // 1-based, equal values share a rank
};

// Sorted rows: ranked ones by value (higher first; equal values by name), then the
// players without a value by name. minGames applies to criteria that need games.
QVector<Row> rank(const QVector<Entry> &entries, Criterion c, int minGames = 1);

// Only the entries of one club ("" = all, kNoClub = players without a club)
QVector<Entry> filterClub(const QVector<Entry> &entries, const QString &club);
QString noClubKey();
QStringList clubs(const QVector<Entry> &entries); // sorted, without duplicates, without ""

// --- where the entries come from ---
using Provider = std::function<QVector<Entry>()>;
// Adds a provider (the one of this computer is there without this call). Returns its number.
int addProvider(const Provider &provider);
void removeProvider(int number);
// The registered providers (a copy), in the order they were added
QVector<Provider> providers();
// All entries of all providers, merged by key()
QVector<Entry> collect();
// Merging: the same key twice keeps the entry with more games (rated + against players),
// so a fresher copy of a player wins over an older one.
QVector<Entry> merge(const QVector<Entry> &a, const QVector<Entry> &b);

// The players of this computer (rankingsource.cpp)
QVector<Entry> localEntries();

} // namespace ranking
