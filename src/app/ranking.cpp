// SPDX-License-Identifier: GPL-3.0-or-later
#include "ranking.h"

#include <QCoreApplication>
#include <QHash>
#include <QMap>
#include <QtMath>

#include <algorithm>

namespace ranking {

QString criterionName(Criterion c)
{
    switch (c) {
    case Criterion::Rating:
        return QCoreApplication::translate("ranking", "mbChess rating");
    case Criterion::Progress:
        return QCoreApplication::translate("ranking", "Progress of the rating");
    case Criterion::Official:
        return QCoreApplication::translate("ranking", "Elo/DWZ");
    case Criterion::Points:
        return QCoreApplication::translate("ranking", "Points against players");
    case Criterion::Percent:
        return QCoreApplication::translate("ranking", "Percentage against players");
    case Criterion::Games:
        return QCoreApplication::translate("ranking", "Games against players");
    case Criterion::ComputerPercent:
        return QCoreApplication::translate("ranking", "Percentage against the computer");
    }
    return QString();
}

QString criterionDescription(Criterion c)
{
    switch (c) {
    case Criterion::Rating:
        return QCoreApplication::translate("ranking", "The rating of the rated games in mbChess (against the computer "
                                                      "and between players).");
    case Criterion::Progress:
        return QCoreApplication::translate("ranking", "How much the mbChess rating has changed since the first rated game.");
    case Criterion::Official:
        return QCoreApplication::translate("ranking", "The rating of the federation from the business card. "
                                                      "Players without one are listed at the end.");
    case Criterion::Points:
        return QCoreApplication::translate("ranking", "Points from the games between the players: challenges, matches "
                                                      "and tournaments (win 1, draw ½).");
    case Criterion::Percent:
        return QCoreApplication::translate("ranking", "Points per game against other players in percent.");
    case Criterion::Games:
        return QCoreApplication::translate("ranking", "Games against other players: won (green), drawn (grey), lost (red).");
    case Criterion::ComputerPercent:
        return QCoreApplication::translate("ranking", "Points per game against the computer in percent.");
    }
    return QString();
}

bool needsGames(Criterion c)
{
    return c == Criterion::Points || c == Criterion::Percent || c == Criterion::Games
        || c == Criterion::ComputerPercent;
}

bool isStacked(Criterion c)
{
    return c == Criterion::Games || c == Criterion::Points;
}

Results resultsFor(const Entry &e, Criterion c)
{
    return c == Criterion::ComputerPercent ? e.vsComputer : e.vsPlayers;
}

bool value(const Entry &e, Criterion c, double *v)
{
    double x = 0;
    bool ok = true;
    switch (c) {
    case Criterion::Rating:
        x = e.rating;
        break;
    case Criterion::Progress:
        x = e.progress();
        ok = e.ratedGames > 0;
        break;
    case Criterion::Official:
        x = e.officialElo;
        ok = e.officialElo > 0;
        break;
    case Criterion::Points:
        x = e.vsPlayers.points();
        ok = e.vsPlayers.games() > 0;
        break;
    case Criterion::Percent:
        x = e.vsPlayers.percent();
        ok = e.vsPlayers.games() > 0;
        break;
    case Criterion::Games:
        x = e.vsPlayers.games();
        ok = x > 0;
        break;
    case Criterion::ComputerPercent:
        x = e.vsComputer.percent();
        ok = e.vsComputer.games() > 0;
        break;
    }
    if (v)
        *v = x;
    return ok;
}

QString valueText(Criterion c, double v)
{
    switch (c) {
    case Criterion::Rating:
    case Criterion::Official:
    case Criterion::Games:
        return QString::number(qRound(v));
    case Criterion::Progress: {
        const int p = qRound(v);
        return p > 0 ? QStringLiteral("+%1").arg(p) : p < 0 ? QStringLiteral("−%1").arg(-p) : QStringLiteral("±0");
    }
    case Criterion::Points: {
        const int whole = int(v + 0.001);
        const bool half = v - whole > 0.25;
        if (!half)
            return QString::number(whole);
        return whole == 0 ? QStringLiteral("½") : QStringLiteral("%1½").arg(whole);
    }
    case Criterion::Percent:
    case Criterion::ComputerPercent:
        return QStringLiteral("%1 %").arg(qRound(v));
    }
    return QString();
}

namespace {

int gamesFor(const Entry &e, Criterion c)
{
    return resultsFor(e, c).games();
}

bool nameLess(const Entry &a, const Entry &b)
{
    const int cmp = QString::localeAwareCompare(a.name, b.name);
    return cmp != 0 ? cmp < 0 : a.key() < b.key();
}

} // namespace

QVector<Row> rank(const QVector<Entry> &entries, Criterion c, int minGames)
{
    QVector<Row> ranked, rest;
    for (const Entry &e : entries) {
        Row r;
        r.entry = e;
        r.ranked = value(e, c, &r.value);
        if (r.ranked && needsGames(c) && gamesFor(e, c) < qMax(1, minGames))
            r.ranked = false;
        (r.ranked ? ranked : rest).append(r);
    }
    std::sort(ranked.begin(), ranked.end(), [](const Row &a, const Row &b) {
        if (!qFuzzyCompare(a.value + 1.0, b.value + 1.0))
            return a.value > b.value;
        return nameLess(a.entry, b.entry);
    });
    std::sort(rest.begin(), rest.end(), [](const Row &a, const Row &b) { return nameLess(a.entry, b.entry); });
    for (int i = 0; i < ranked.size(); ++i) {
        if (i > 0 && qFuzzyCompare(ranked[i].value + 1.0, ranked[i - 1].value + 1.0))
            ranked[i].rank = ranked[i - 1].rank;
        else
            ranked[i].rank = i + 1;
    }
    return ranked + rest;
}

QString noClubKey()
{
    return QStringLiteral("\x01noclub");
}

QVector<Entry> filterClub(const QVector<Entry> &entries, const QString &club)
{
    if (club.isEmpty())
        return entries;
    QVector<Entry> out;
    for (const Entry &e : entries) {
        const QString own = e.club.trimmed();
        if (club == noClubKey() ? own.isEmpty() : own.compare(club, Qt::CaseInsensitive) == 0)
            out.append(e);
    }
    return out;
}

QStringList clubs(const QVector<Entry> &entries)
{
    QMap<QString, QString> byLower; // the first spelling wins
    for (const Entry &e : entries) {
        const QString c = e.club.trimmed();
        if (!c.isEmpty() && !byLower.contains(c.toLower()))
            byLower.insert(c.toLower(), c);
    }
    QStringList out = byLower.values();
    std::sort(out.begin(), out.end(), [](const QString &a, const QString &b) { return QString::localeAwareCompare(a, b) < 0; });
    return out;
}

// ---------------------------------------------------------------------------
// Providers

namespace {

struct Registry
{
    QMap<int, Provider> providers;
    int next = 1;
};

Registry &registry()
{
    static Registry r;
    return r;
}

int weight(const Entry &e)
{
    return e.ratedGames + e.vsPlayers.games();
}

} // namespace

int addProvider(const Provider &provider)
{
    Registry &r = registry();
    const int n = r.next++;
    r.providers.insert(n, provider);
    return n;
}

void removeProvider(int number)
{
    registry().providers.remove(number);
}

QVector<Provider> providers()
{
    QVector<Provider> out;
    for (const Provider &p : std::as_const(registry().providers))
        out.append(p);
    return out;
}

QVector<Entry> merge(const QVector<Entry> &a, const QVector<Entry> &b)
{
    QVector<Entry> out = a;
    QHash<QString, int> index;
    for (int i = 0; i < out.size(); ++i)
        index.insert(out[i].key(), i);
    for (const Entry &e : b) {
        const auto it = index.constFind(e.key());
        if (it == index.constEnd()) {
            index.insert(e.key(), out.size());
            out.append(e);
        } else if (weight(e) > weight(out[*it])) {
            const bool active = out[*it].active;
            out[*it] = e;
            out[*it].active = out[*it].active || active;
        }
    }
    return out;
}

} // namespace ranking
