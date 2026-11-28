// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - player management (menu File > Players and business card): several player
// profiles on one computer, one of them active. The active player's name goes into the
// PGN headers of new games (White/Black as "Last name, First name", Site = town), the
// mbChess rating of the rated games (ratedgame.*) and some settings (tutor, strength of
// the opponent) belong to each player, and each player has a game statistic.
// Other parts of mbChess (online games, invitations by e-mail, matches and tournaments
// between players: events.*) get the profiles through the functions below.
//
// Storage: QSettings, group "players": list (ids), active (id), showAtStart and
// players/<id>/... for each profile (fields, rated/..., stats/..., settings/...).
// Pictures are copied as PNG into <AppDataLocation>/players/<id>.png.
#pragma once

#include <QObject>
#include <QPixmap>
#include <QString>
#include <QVector>

namespace players {

enum Level { Beginner = 0, Casual, Club };
enum Salutation { NoSalutation = 0, Mr, Mrs };

struct Profile
{
    QString id;               // "p1", "p2", ... (empty: not stored yet)
    QString firstName;
    QString lastName;
    QString city;             // town: PGN tag "Site"
    QString club;
    QString email;            // for invitations (online games)
    QString computer;         // name of the computer (Fritz shows it on the card)
    int officialElo = 0;      // Elo / DWZ of the federation, 0 = none (PGN WhiteElo/BlackElo)
    Level level = Casual;
    Salutation salutation = NoSalutation;
    bool hasPicture = false;  // an own photo in <AppData>/players/<id>.png

    bool isValid() const { return !id.isEmpty(); }
    // "Michael Bergmann"; "Player" if both names are empty
    QString displayName() const;
    // PGN convention "Bergmann, Michael" (or the one name that is set)
    QString pgnName() const;
    // "Mr Bergmann" / "Michael" for greetings
    QString greetingName() const;
    QString initials() const;
};

// Called once at the start (main.cpp): creates the first profile if there is none and
// moves the rating of older versions (group "rated") to it.
void init();

QVector<Profile> all();                  // in the order of creation
Profile get(const QString &id);          // invalid profile if unknown
Profile active();                        // always valid after init()
QString activeId();
int count();
// Makes another player the active one: the settings that belong to each player
// (tutor, strength of the opponent) are swapped. notifier() then emits activeChanged().
void setActive(const QString &id);
// Stores the profile; a new one (empty id) gets an id. Returns the id.
QString save(Profile p);
// Removes a profile with its rating and statistic (not the last one).
bool remove(const QString &id);

// QSettings key of a value that belongs to this player: "players/<id>/<name>"
QString key(const QString &id, const QString &name);

// The card at the start of the program (checkbox "Don't show at start")
bool showAtStart();
void setShowAtStart(bool on);

// Pictures: the player's photo, or mbChess' picture with the initials; square
QPixmap picture(const Profile &p, int size, qreal dpr = 1.0);
QPixmap defaultPicture(int size, qreal dpr = 1.0);
QString picturePath(const QString &id);
// Copies an image file as the player's photo (cut to a square, 512 px). False if unreadable.
bool setPictureFromFile(const QString &id, const QString &file, QString *error = nullptr);
void removePicture(const QString &id);

QString levelName(Level l);
QString levelDescription(Level l);       // what the level presets
QString salutationName(Salutation s);
// Presets for a level: tutor on/off and its level, strength of the opponent in
// "New game", the start rating (only before the first rated game).
void applyLevelDefaults(const QString &id, Level l);

// Statistic: games against the computer and against other players
enum class Against { Computer, Player };
struct Stats
{
    int games = 0, wins = 0, draws = 0, losses = 0;
    double score() const { return wins + 0.5 * draws; }
};
Stats stats(const QString &id, Against against);
void addResult(const QString &id, Against against, double score); // 1, 0.5, 0
QString statsText(const Stats &s);       // "12 games: 5 won, 3 drawn, 4 lost"

class Notifier : public QObject
{
    Q_OBJECT
signals:
    void activeChanged();                // another player, or the active one was edited
    void profilesChanged();              // added, removed or edited
};
Notifier *notifier();

} // namespace players
