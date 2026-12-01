// SPDX-License-Identifier: GPL-3.0-or-later
#include "events.h"

#include "players.h"
#include "ratedgame.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>
#include <functional>
#include <tuple>

namespace events {

namespace {

QString tr(const char *text, const char *disambiguation = nullptr, int n = -1)
{
    return QCoreApplication::translate("events", text, disambiguation, n);
}

const char *typeKey(Type t)
{
    switch (t) {
    case Type::Game: return "game";
    case Type::Match: return "match";
    case Type::RoundRobin: return "roundrobin";
    case Type::Swiss: return "swiss";
    }
    return "game";
}

Type typeFromKey(const QString &k)
{
    if (k == QLatin1String("match"))
        return Type::Match;
    if (k == QLatin1String("roundrobin"))
        return Type::RoundRobin;
    if (k == QLatin1String("swiss"))
        return Type::Swiss;
    return Type::Game;
}

QJsonObject toJson(const Event &e)
{
    QJsonObject o;
    o.insert(QStringLiteral("name"), e.name);
    o.insert(QStringLiteral("type"), QLatin1String(typeKey(e.type)));
    o.insert(QStringLiteral("players"), QJsonArray::fromStringList(e.players));
    o.insert(QStringLiteral("names"), QJsonArray::fromStringList(e.names));
    o.insert(QStringLiteral("rated"), e.rated);
    o.insert(QStringLiteral("doubleRound"), e.doubleRound);
    o.insert(QStringLiteral("rounds"), e.rounds);
    o.insert(QStringLiteral("baseMs"), double(e.baseMs));
    o.insert(QStringLiteral("incrementMs"), double(e.incrementMs));
    o.insert(QStringLiteral("created"), e.created);
    o.insert(QStringLiteral("pairedRounds"), e.pairedRounds);
    QJsonArray list;
    for (const Pairing &p : e.pairings) {
        QJsonObject po;
        po.insert(QStringLiteral("round"), p.round);
        po.insert(QStringLiteral("board"), p.board);
        po.insert(QStringLiteral("white"), p.white);
        po.insert(QStringLiteral("black"), p.black);
        po.insert(QStringLiteral("score"), p.whiteScore);
        if (p.byHand)
            po.insert(QStringLiteral("byHand"), true);
        list.append(po);
    }
    o.insert(QStringLiteral("pairings"), list);
    return o;
}

QStringList stringList(const QJsonValue &v)
{
    QStringList l;
    for (const QJsonValue &x : v.toArray())
        l << x.toString();
    return l;
}

Event fromJson(const QString &id, const QJsonObject &o)
{
    Event e;
    e.id = id;
    e.name = o.value(QStringLiteral("name")).toString();
    e.type = typeFromKey(o.value(QStringLiteral("type")).toString());
    e.players = stringList(o.value(QStringLiteral("players")));
    e.names = stringList(o.value(QStringLiteral("names")));
    e.rated = o.value(QStringLiteral("rated")).toBool();
    e.doubleRound = o.value(QStringLiteral("doubleRound")).toBool();
    e.rounds = qMax(1, o.value(QStringLiteral("rounds")).toInt(1));
    e.baseMs = qint64(o.value(QStringLiteral("baseMs")).toDouble());
    e.incrementMs = qint64(o.value(QStringLiteral("incrementMs")).toDouble());
    e.created = o.value(QStringLiteral("created")).toString();
    e.pairedRounds = o.value(QStringLiteral("pairedRounds")).toInt();
    for (const QJsonValue &v : o.value(QStringLiteral("pairings")).toArray()) {
        const QJsonObject po = v.toObject();
        Pairing p;
        p.round = po.value(QStringLiteral("round")).toInt(1);
        p.board = po.value(QStringLiteral("board")).toInt(1);
        p.white = po.value(QStringLiteral("white")).toString();
        p.black = po.value(QStringLiteral("black")).toString();
        p.whiteScore = po.value(QStringLiteral("score")).toDouble(-1);
        p.byHand = po.value(QStringLiteral("byHand")).toBool();
        e.pairings << p;
    }
    return e;
}

// --- pairing ---

// Round robin by the circle method (Berger tables): with an odd number of players one
// is free in each round (no game). Second cycle with colours swapped.
void pairRoundRobin(Event &e)
{
    QStringList ids = e.players;
    if (ids.size() % 2 == 1)
        ids << QString(); // free
    const int m = int(ids.size());
    const int roundsPerCycle = m - 1;
    QVector<QPair<QString, QString>> cycle; // (white, black) in round order
    QVector<int> roundOf;
    QStringList arr = ids;
    for (int r = 0; r < roundsPerCycle; ++r) {
        for (int i = 0; i < m / 2; ++i) {
            QString a = arr.at(i), b = arr.at(m - 1 - i);
            if (i == 0 ? r % 2 == 1 : i % 2 == 1)
                std::swap(a, b);
            if (a.isEmpty() || b.isEmpty())
                continue;
            cycle << qMakePair(a, b);
            roundOf << r + 1;
        }
        // rotate all but the last one
        const QString last = arr.takeLast();
        arr.insert(0, arr.takeLast());
        arr << last;
    }
    const int cycles = e.doubleRound ? 2 : 1;
    for (int c = 0; c < cycles; ++c) {
        int board = 0, lastRound = 0;
        for (int i = 0; i < cycle.size(); ++i) {
            Pairing p;
            p.round = roundOf.at(i) + c * roundsPerCycle;
            if (p.round != lastRound) {
                board = 0;
                lastRound = p.round;
            }
            p.board = ++board;
            p.white = c == 0 ? cycle.at(i).first : cycle.at(i).second;
            p.black = c == 0 ? cycle.at(i).second : cycle.at(i).first;
            e.pairings << p;
        }
    }
    e.rounds = roundsPerCycle * cycles;
    e.pairedRounds = e.rounds;
}

void pairMatch(Event &e, bool colorFirst)
{
    for (int g = 0; g < e.rounds; ++g) {
        Pairing p;
        p.round = g + 1;
        const bool firstWhite = (g % 2 == 0) == colorFirst;
        p.white = firstWhite ? e.players.at(0) : e.players.at(1);
        p.black = firstWhite ? e.players.at(1) : e.players.at(0);
        e.pairings << p;
    }
    e.pairedRounds = e.rounds;
}

struct SwissPlayer
{
    QString id;
    double points = 0;
    int rating = 0;
    int startRank = 0;
    int colorBalance = 0;      // whites - blacks
    int lastColor = 0;         // +1 white, -1 black, 0 none
    bool hadBye = false;
    QSet<QString> opponents;
};

QVector<SwissPlayer> swissPlayers(const Event &e)
{
    QVector<SwissPlayer> list;
    QHash<QString, int> index;
    for (int i = 0; i < e.players.size(); ++i) {
        SwissPlayer p;
        p.id = e.players.at(i);
        p.rating = rated::elo(p.id);
        p.startRank = i;
        index.insert(p.id, i);
        list << p;
    }
    for (const Pairing &pr : e.pairings) {
        if (!index.contains(pr.white))
            continue;
        SwissPlayer &w = list[index.value(pr.white)];
        if (pr.isBye()) {
            w.hadBye = true;
            if (pr.played())
                w.points += pr.whiteScore;
            continue;
        }
        if (!index.contains(pr.black))
            continue;
        SwissPlayer &b = list[index.value(pr.black)];
        w.opponents.insert(b.id);
        b.opponents.insert(w.id);
        w.colorBalance++;
        b.colorBalance--;
        w.lastColor = 1;
        b.lastColor = -1;
        if (pr.played()) {
            w.points += pr.whiteScore;
            b.points += 1.0 - pr.whiteScore;
        }
    }
    return list;
}

// Swiss system (simplified Dutch rules): order by points, then by the start rank; the
// lowest player without a bye gets the bye (one point) if the number is odd; then each
// score group is paired top half against bottom half without repeating a game. If that
// is impossible, players float to the neighbouring score group (and at the very end a
// repeat is allowed). White goes to the player who had it less often.
void pairSwissRound(Event &e)
{
    QVector<SwissPlayer> list = swissPlayers(e);
    std::stable_sort(list.begin(), list.end(), [](const SwissPlayer &a, const SwissPlayer &b) {
        if (a.points != b.points)
            return a.points > b.points;
        return a.startRank < b.startRank;
    });
    const int round = e.pairedRounds + 1;
    int board = 0;
    QVector<Pairing> made;
    Pairing bye;
    bool hasBye = false;
    if (list.size() % 2 == 1) {
        int byeIndex = int(list.size()) - 1;
        for (int i = int(list.size()) - 1; i >= 0; --i)
            if (!list.at(i).hadBye) {
                byeIndex = i;
                break;
            }
        bye.round = round;
        bye.white = list.at(byeIndex).id;
        bye.whiteScore = 1;
        hasBye = true;
        list.removeAt(byeIndex);
    }

    const int n = int(list.size());
    QVector<int> partner(n, -1);
    // candidates for player i: same score first, the "half a group further" player first
    auto candidates = [&](int i, const QVector<bool> &used) {
        int groupSize = 1;
        for (int k = 0; k < n; ++k)
            if (k != i && list.at(k).points == list.at(i).points && !used.at(k))
                ++groupSize;
        QVector<int> c;
        for (int k = 0; k < n; ++k)
            if (k != i && !used.at(k))
                c << k;
        const int half = groupSize / 2;
        std::stable_sort(c.begin(), c.end(), [&](int a, int b) {
            const double da = qAbs(list.at(a).points - list.at(i).points);
            const double db = qAbs(list.at(b).points - list.at(i).points);
            if (da != db)
                return da < db;
            return qAbs((a - i) - half) < qAbs((b - i) - half);
        });
        return c;
    };
    std::function<bool(QVector<bool> &, bool)> solve = [&](QVector<bool> &used, bool allowRepeat) -> bool {
        int i = 0;
        while (i < n && used.at(i))
            ++i;
        if (i == n)
            return true;
        used[i] = true;
        for (int k : candidates(i, used)) {
            if (!allowRepeat && list.at(i).opponents.contains(list.at(k).id))
                continue;
            used[k] = true;
            partner[i] = k;
            partner[k] = i;
            if (solve(used, allowRepeat))
                return true;
            used[k] = false;
            partner[i] = partner[k] = -1;
        }
        used[i] = false;
        return false;
    };
    QVector<bool> used(n, false);
    if (!solve(used, false)) {
        used.fill(false);
        partner.fill(-1);
        solve(used, true);
    }
    for (int i = 0; i < n; ++i) {
        const int k = partner.at(i);
        if (k < i)
            continue;
        const SwissPlayer &a = list.at(i), &b = list.at(k);
        // colour: the lower balance gets White, then the one who had Black last, then
        // the higher player alternating by round
        bool aWhite;
        if (a.colorBalance != b.colorBalance)
            aWhite = a.colorBalance < b.colorBalance;
        else if (a.lastColor != b.lastColor)
            aWhite = a.lastColor < b.lastColor;
        else
            aWhite = round % 2 == 1;
        Pairing p;
        p.round = round;
        p.white = aWhite ? a.id : b.id;
        p.black = aWhite ? b.id : a.id;
        made << p; // the strongest pairs first
    }
    if (hasBye)
        made << bye; // the bye last
    for (Pairing &p : made) {
        p.board = ++board;
        e.pairings << p;
    }
    e.pairedRounds = round;
}

} // namespace

// ---------------------------------------------------------------------------

int Event::totalRounds() const
{
    return rounds;
}

bool Event::roundComplete(int round) const
{
    for (const Pairing &p : pairings)
        if (p.round == round && !p.played())
            return false;
    return true;
}

bool Event::finished() const
{
    return pairedRounds >= rounds && nextOpenPairing() < 0;
}

int Event::nextOpenPairing() const
{
    for (int i = 0; i < pairings.size(); ++i)
        if (!pairings.at(i).played())
            return i;
    return -1;
}

QString Event::playerName(const QString &id) const
{
    const players::Profile p = players::get(id);
    if (p.isValid())
        return p.displayName();
    const int i = int(players.indexOf(id));
    return i >= 0 && i < names.size() ? names.at(i) : QCoreApplication::translate("events", "(deleted)");
}

QString typeName(Type t)
{
    switch (t) {
    case Type::Game: return tr("Game");
    case Type::Match: return tr("Match");
    case Type::RoundRobin: return tr("Round robin");
    case Type::Swiss: return tr("Swiss system");
    }
    return QString();
}

QString statusText(const Event &e)
{
    if (e.finished())
        return tr("finished");
    const int open = e.nextOpenPairing();
    if (e.type == Type::Game)
        return tr("not played yet");
    if (e.type == Type::Match)
        return tr("game %1 of %2").arg(open < 0 ? e.rounds : e.pairings.at(open).round).arg(e.rounds);
    const int round = open < 0 ? e.pairedRounds : e.pairings.at(open).round;
    return tr("round %1 of %2").arg(round).arg(e.rounds);
}

QString resultText(double s)
{
    if (s < 0)
        return QString();
    return s > 0.75 ? QStringLiteral("1-0") : s > 0.25 ? QStringLiteral("½-½") : QStringLiteral("0-1");
}

QVector<TimeChoice> timeChoices()
{
    return { { 5, 3 }, { 10, 5 }, { 15, 10 }, { 30, 0 }, { 60, 30 }, { 0, 0 } };
}

QString timeControlText(const Event &e)
{
    if (e.baseMs <= 0)
        return tr("no clock");
    return tr("%1 min + %2 s").arg(e.baseMs / 60000).arg(e.incrementMs / 1000);
}

Event create(const QString &name, Type type, const QStringList &playerIds, bool rated, int rounds, bool doubleRound,
             qint64 baseMs, qint64 incrementMs, bool colorFirst)
{
    Event e;
    // the club server (club.*) brings events of other computers: a random part keeps ids apart
    e.id = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"))
        + QStringLiteral("-%1").arg(QRandomGenerator::global()->bounded(0x10000), 4, 16, QLatin1Char('0'));
    e.name = name;
    e.type = type;
    e.players = playerIds;
    e.rated = rated;
    e.doubleRound = doubleRound;
    e.rounds = qMax(1, rounds);
    e.baseMs = baseMs;
    e.incrementMs = incrementMs;
    e.created = QDate::currentDate().toString(Qt::ISODate);
    if (type == Type::Swiss) {
        // start list by rating
        std::stable_sort(e.players.begin(), e.players.end(),
                         [](const QString &a, const QString &b) { return rated::elo(a) > rated::elo(b); });
    }
    for (const QString &id : std::as_const(e.players))
        e.names << players::get(id).displayName();
    switch (type) {
    case Type::Game:
        e.rounds = 1;
        pairMatch(e, colorFirst);
        break;
    case Type::Match:
        pairMatch(e, colorFirst);
        break;
    case Type::RoundRobin:
        pairRoundRobin(e);
        break;
    case Type::Swiss:
        e.rounds = qBound(1, rounds, qMax(1, int(e.players.size()) - 1 + (e.players.size() % 2)));
        pairSwissRound(e);
        break;
    }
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
    return fromJson(id, doc.object());
}

bool save(const Event &e)
{
    QDir().mkpath(folder());
    QSaveFile f(folder() + QLatin1Char('/') + e.id + QStringLiteral(".json"));
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(toJson(e)).toJson());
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

bool setResult(Event &e, int index, double whiteScore, bool byHand)
{
    if (index < 0 || index >= e.pairings.size() || e.pairings.at(index).played())
        return false;
    Pairing &p = e.pairings[index];
    p.whiteScore = whiteScore;
    p.byHand = byHand;
    if (!p.isBye()) {
        players::addResult(p.white, players::Against::Player, whiteScore);
        players::addResult(p.black, players::Against::Player, 1.0 - whiteScore);
        if (e.rated && players::get(p.white).isValid() && players::get(p.black).isValid())
            rated::finishBetweenPlayers(p.white, p.black, whiteScore);
    }
    if (e.type == Type::Swiss && e.roundComplete(e.pairedRounds))
        pairNextRound(e);
    return true;
}

bool pairNextRound(Event &e)
{
    if (e.type != Type::Swiss || e.pairedRounds >= e.rounds || !e.roundComplete(e.pairedRounds))
        return false;
    pairSwissRound(e);
    return true;
}

QVector<Standing> standings(const Event &e)
{
    QHash<QString, int> index;
    QVector<Standing> list;
    for (int i = 0; i < e.players.size(); ++i) {
        Standing s;
        s.id = e.players.at(i);
        s.name = e.playerName(s.id);
        index.insert(s.id, i);
        list << s;
    }
    for (const Pairing &p : e.pairings) {
        if (!p.played() || !index.contains(p.white))
            continue;
        Standing &w = list[index.value(p.white)];
        w.points += p.whiteScore;
        if (p.isBye())
            continue;
        if (!index.contains(p.black))
            continue;
        Standing &b = list[index.value(p.black)];
        b.points += 1.0 - p.whiteScore;
        w.games++;
        b.games++;
        if (p.whiteScore > 0.75)
            w.wins++;
        else if (p.whiteScore < 0.25)
            b.wins++;
    }
    // tie-breaks: Buchholz (opponents' points), Sonneborn-Berger (beaten opponents'
    // points, half of the drawn ones)
    for (const Pairing &p : e.pairings) {
        if (!p.played() || p.isBye() || !index.contains(p.white) || !index.contains(p.black))
            continue;
        Standing &w = list[index.value(p.white)];
        Standing &b = list[index.value(p.black)];
        const double wp = list.at(index.value(p.white)).points, bp = list.at(index.value(p.black)).points;
        w.buchholz += bp;
        b.buchholz += wp;
        w.sonneborn += p.whiteScore * bp;
        b.sonneborn += (1.0 - p.whiteScore) * wp;
    }
    const bool swiss = e.type == Type::Swiss;
    // sort keys: points, then Buchholz and Sonneborn-Berger (Swiss) or Sonneborn-Berger
    // and wins (round robin, match)
    auto keys = [swiss](const Standing &s) {
        return std::make_tuple(s.points, swiss ? s.buchholz : s.sonneborn, swiss ? s.sonneborn : double(s.wins));
    };
    std::stable_sort(list.begin(), list.end(), [&keys](const Standing &a, const Standing &b) { return keys(a) > keys(b); });
    for (int i = 0; i < list.size(); ++i)
        list[i].rank = i > 0 && keys(list.at(i - 1)) == keys(list.at(i)) ? list.at(i - 1).rank : i + 1;
    return list;
}

QString crossCell(const Event &e, const QString &rowId, const QString &columnId)
{
    if (rowId == columnId)
        return QStringLiteral("■");
    QString text;
    for (const Pairing &p : e.pairings) {
        double score = -1;
        if (p.white == rowId && p.black == columnId)
            score = p.whiteScore;
        else if (p.black == rowId && p.white == columnId)
            score = p.played() ? 1.0 - p.whiteScore : -1;
        else
            continue;
        text += score < 0 ? QStringLiteral("·") : score > 0.75 ? QStringLiteral("1") : score > 0.25 ? QStringLiteral("½")
                                                                                              : QStringLiteral("0");
    }
    return text;
}

QJsonObject toJsonObject(const Event &e)
{
    return toJson(e);
}

Event fromJsonObject(const QString &id, const QJsonObject &o)
{
    return fromJson(id, o);
}

} // namespace events
