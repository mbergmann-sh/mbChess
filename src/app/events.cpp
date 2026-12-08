// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - the files of matches and tournaments and their link to the player
// management (events.h); the data side is in eventlogic.cpp.
#include "events.h"

#include "players.h"
#include "ratedgame.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

namespace events {

namespace {

// Profiles: the current name and the mbChess rating; data the event does not have yet
// (an event of an older version) come from the profile
void fillFromProfiles(Event &e)
{
    for (int i = 0; i < e.players.size() && i < e.participants.size(); ++i) {
        const players::Profile p = players::get(e.players.at(i));
        if (!p.isValid())
            continue;
        Participant &part = e.participants[i];
        part.mbchessElo = rated::elo(p.id);
        if (part.name != p.displayName()) {
            part.name = p.displayName();
            e.names[i] = part.name;
        }
        if (part.club.isEmpty())
            part.club = p.club;
        if (part.elo <= 0 && p.officialElo > 0)
            part.elo = p.officialElo;
    }
}

} // namespace

Participant participantOfProfile(const QString &id)
{
    Participant part;
    const players::Profile p = players::get(id);
    if (!p.isValid())
        return part;
    part.name = p.displayName();
    part.club = p.club;
    part.elo = p.officialElo;
    part.mbchessElo = rated::elo(id);
    return part;
}

Event create(const QString &name, Type type, const QStringList &playerIds, bool rated, int rounds, bool doubleRound,
             qint64 baseMs, qint64 incrementMs, bool colorFirst)
{
    QVector<Participant> parts;
    for (const QString &id : playerIds)
        parts << participantOfProfile(id);
    Event e = createWith(name, type, playerIds, parts, rated, rounds, doubleRound, baseMs, incrementMs, colorFirst);
    // a challenge between profiles: the mbChess ratings count
    if (!e.isTournament())
        e.ratingBase = RatingBase::MbChess;
    return e;
}

QString folder()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/events");
}

QString pgnFile(const QString &id)
{
    return folder() + QLatin1Char('/') + id + QStringLiteral(".pgn");
}

QVector<Event> all()
{
    QVector<Event> list;
    const QDir dir(folder());
    for (const QFileInfo &fi : dir.entryInfoList({ QStringLiteral("*.json") }, QDir::Files, QDir::Name | QDir::Reversed)) {
        const Event e = load(fi.completeBaseName());
        if (e.isValid())
            list << e;
    }
    return list;
}

Event load(const QString &id)
{
    QFile f(folder() + QLatin1Char('/') + id + QStringLiteral(".json"));
    if (id.isEmpty() || !f.open(QIODevice::ReadOnly))
        return Event();
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return Event();
    Event e = fromJsonObject(id, doc.object());
    fillFromProfiles(e);
    return e;
}

bool save(const Event &e)
{
    QDir().mkpath(folder());
    QSaveFile f(folder() + QLatin1Char('/') + e.id + QStringLiteral(".json"));
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(toJsonObject(e)).toJson());
    return f.commit();
}

void remove(const QString &id)
{
    QFile::remove(folder() + QLatin1Char('/') + id + QStringLiteral(".json"));
    QFile::remove(pgnFile(id));
}

bool appendPgn(const QString &id, const QString &pgn)
{
    QDir().mkpath(folder());
    QFile f(pgnFile(id));
    if (!f.open(QIODevice::Append | QIODevice::Text))
        return false;
    QByteArray data = pgn.trimmed().toUtf8();
    data += "\n\n";
    return f.write(data) == data.size();
}

bool setResult(Event &e, int index, double whiteScore, bool byHand, Forfeit forfeit)
{
    if (index < 0 || index >= e.pairings.size())
        return false;
    const Pairing before = e.pairings.at(index);
    if (!applyResult(e, index, whiteScore, byHand, forfeit))
        return false;
    const Pairing &p = e.pairings.at(index);
    if (forfeit == Forfeit::None) {
        // statistics of profiles (guests have none)
        if (players::get(before.white).isValid())
            players::addResult(before.white, players::Against::Player, p.whiteScore);
        if (players::get(before.black).isValid())
            players::addResult(before.black, players::Against::Player, p.blackScore());
        if (e.rated && players::get(before.white).isValid() && players::get(before.black).isValid())
            rated::finishBetweenPlayers(before.white, before.black, p.whiteScore);
    }
    return true;
}

} // namespace events
