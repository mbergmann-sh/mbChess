// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - the ranking list: the players of this computer as ranking entries, and
// collect() over all providers (ranking.h).
#include "ranking.h"

#include "players.h"
#include "ratedgame.h"

#include <algorithm>

namespace ranking {

namespace {

Results toResults(const players::Stats &s)
{
    Results r;
    r.wins = s.wins;
    r.draws = s.draws;
    r.losses = s.losses;
    return r;
}

} // namespace

QVector<Entry> localEntries()
{
    QVector<Entry> out;
    const QString activeId = players::activeId();
    for (const players::Profile &p : players::all()) {
        Entry e;
        e.id = p.id;
        e.name = p.displayName();
        e.club = p.club;
        e.city = p.city;
        e.level = int(p.level);
        e.rating = rated::elo(p.id);
        e.startRating = rated::startElo(p.id);
        e.ratedGames = rated::games(p.id);
        e.officialElo = p.officialElo;
        e.vsPlayers = toResults(players::stats(p.id, players::Against::Player));
        e.vsComputer = toResults(players::stats(p.id, players::Against::Computer));
        e.active = p.id == activeId;
        const QVector<rated::Record> h = rated::history(p.id); // newest first
        for (auto it = h.crbegin(); it != h.crend(); ++it) {
            RatingPoint pt;
            pt.date = QDate::fromString(it->date, Qt::ISODate);
            pt.rating = it->eloAfter;
            e.history.append(pt);
        }
        // the start rating is the rating before the first game: the chart begins there
        // (unless the history kept only the newest games)
        if (e.ratedGames > 0 && e.ratedGames <= h.size() && !e.history.isEmpty()) {
            RatingPoint first;
            first.date = e.history.first().date;
            first.rating = e.startRating;
            e.history.prepend(first);
        }
        out.append(e);
    }
    return out;
}

QVector<Entry> collect()
{
    QVector<Entry> out = localEntries();
    // a copy: a provider may add or remove providers
    for (const Provider &p : providers())
        out = merge(out, p());
    return out;
}

} // namespace ranking
