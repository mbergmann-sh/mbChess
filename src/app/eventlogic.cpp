// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - the data side of matches and tournaments (events.h): pairings (Berger tables,
// Swiss system), results, forfeits, withdrawals, pauses, standings with tie-breaks,
// merging of results from several club computers and the JSON form. No files, no
// player management: the unit test tst_events uses this file alone.
#include "events.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>
#include <QtMath>

#include <algorithm>
#include <functional>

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

const char *ratingBaseKey(RatingBase b)
{
    switch (b) {
    case RatingBase::Elo: return "elo";
    case RatingBase::Dwz: return "dwz";
    case RatingBase::MbChess: return "mbchess";
    }
    return "elo";
}

RatingBase ratingBaseFromKey(const QString &k)
{
    if (k == QLatin1String("dwz"))
        return RatingBase::Dwz;
    if (k == QLatin1String("mbchess"))
        return RatingBase::MbChess;
    return RatingBase::Elo;
}

QJsonObject participantToJson(const Participant &p)
{
    QJsonObject o;
    auto put = [&o](const char *key, const QString &v) {
        if (!v.isEmpty())
            o.insert(QLatin1String(key), v);
    };
    put("name", p.name);
    put("title", p.title);
    put("club", p.club);
    put("fed", p.federation);
    put("fideId", p.fideId);
    put("born", p.birthYear);
    if (p.elo > 0)
        o.insert(QStringLiteral("elo"), p.elo);
    if (p.dwz > 0)
        o.insert(QStringLiteral("dwz"), p.dwz);
    if (p.withdrawnAfter >= 0)
        o.insert(QStringLiteral("withdrawnAfter"), p.withdrawnAfter);
    if (!p.pauses.isEmpty()) {
        QJsonArray a;
        for (int r : p.pauses)
            a.append(r);
        o.insert(QStringLiteral("pauses"), a);
    }
    return o;
}

Participant participantFromJson(const QJsonObject &o)
{
    Participant p;
    p.name = o.value(QStringLiteral("name")).toString();
    p.title = o.value(QStringLiteral("title")).toString();
    p.club = o.value(QStringLiteral("club")).toString();
    p.federation = o.value(QStringLiteral("fed")).toString();
    p.fideId = o.value(QStringLiteral("fideId")).toString();
    p.birthYear = o.value(QStringLiteral("born")).toString();
    p.elo = o.value(QStringLiteral("elo")).toInt();
    p.dwz = o.value(QStringLiteral("dwz")).toInt();
    p.withdrawnAfter = o.value(QStringLiteral("withdrawnAfter")).toInt(-1);
    for (const QJsonValue &v : o.value(QStringLiteral("pauses")).toArray())
        p.pauses << v.toInt();
    return p;
}

QStringList stringList(const QJsonValue &v)
{
    QStringList l;
    for (const QJsonValue &x : v.toArray())
        l << x.toString();
    return l;
}

// Keeps participants and names parallel to players
void normalize(Event &e)
{
    while (e.participants.size() < e.players.size()) {
        Participant p;
        p.name = e.names.value(int(e.participants.size()));
        e.participants << p;
    }
    e.participants.resize(e.players.size());
    while (e.names.size() < e.players.size())
        e.names << e.participants.at(int(e.names.size())).name;
    while (e.names.size() > e.players.size())
        e.names.removeLast();
    for (int i = 0; i < e.players.size(); ++i) {
        if (e.participants.at(i).name.isEmpty())
            e.participants[i].name = e.names.at(i);
        else
            e.names[i] = e.participants.at(i).name;
    }
}

// --- pairing ---

// Round robin by the circle method (Berger tables): with an odd number of players one
// is free in each round (no game). Second cycle with colours swapped.
void pairRoundRobin(Event &e)
{
    e.pairings.clear();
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
    e.rounds = qMax(1, roundsPerCycle * cycles);
    e.pairedRounds = e.rounds;
}

void pairMatch(Event &e, bool colorFirst)
{
    e.pairings.clear();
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
    int sameInRow = 0;         // how often lastColor in a row
    bool hadBye = false;       // pairing bye or forfeit win without a game
    QSet<QString> opponents;
};

QVector<SwissPlayer> swissPlayers(const Event &e)
{
    QVector<SwissPlayer> list;
    QHash<QString, int> index;
    for (int i = 0; i < e.players.size(); ++i) {
        SwissPlayer p;
        p.id = e.players.at(i);
        p.rating = ratingOf(e, p.id);
        p.startRank = i;
        index.insert(p.id, i);
        list << p;
    }
    auto color = [](SwissPlayer &p, int c) {
        p.colorBalance += c;
        p.sameInRow = p.lastColor == c ? p.sameInRow + 1 : 1;
        p.lastColor = c;
    };
    for (const Pairing &pr : e.pairings) {
        if (!index.contains(pr.white))
            continue;
        SwissPlayer &w = list[index.value(pr.white)];
        if (pr.isBye()) {
            if (!pr.absent)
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
        if (pr.played()) {
            w.points += pr.whiteScore;
            b.points += pr.blackScore();
        }
        if (pr.isForfeit()) {
            // no game: no colour; the winner had a point without playing
            if (pr.forfeit == Forfeit::WhiteWins)
                w.hadBye = true;
            else if (pr.forfeit == Forfeit::BlackWins)
                b.hadBye = true;
            continue;
        }
        color(w, 1);
        color(b, -1);
    }
    return list;
}

// The colour a player must or should get: +1 white, -1 black, 0 none.
// strong: |balance| >= 2 or twice the same colour in a row (absolute rule)
int colourWish(const SwissPlayer &p, bool *strong)
{
    *strong = false;
    if (p.colorBalance >= 2 || (p.lastColor == 1 && p.sameInRow >= 2)) {
        *strong = true;
        return -1;
    }
    if (p.colorBalance <= -2 || (p.lastColor == -1 && p.sameInRow >= 2)) {
        *strong = true;
        return 1;
    }
    if (p.colorBalance > 0)
        return -1;
    if (p.colorBalance < 0)
        return 1;
    return -p.lastColor;
}

bool colourConflict(const SwissPlayer &a, const SwissPlayer &b)
{
    bool sa, sb;
    const int wa = colourWish(a, &sa), wb = colourWish(b, &sb);
    return sa && sb && wa == wb;
}

// Swiss system (simplified Dutch rules): order by points, then by the start rank; a
// player who pauses gets a pause (pausePoints), the lowest player without a bye gets the
// bye (byePoints) if the number is odd; then each score group is paired top half against
// bottom half without repeating a game and without giving a player the same colour three
// times in a row or a colour difference of three. If that is impossible, the colour rule
// is dropped first, then players float to the neighbouring score group, and at the very
// end a repeat is allowed.
void pairSwissRound(Event &e)
{
    QVector<SwissPlayer> all = swissPlayers(e);
    std::stable_sort(all.begin(), all.end(), [](const SwissPlayer &a, const SwissPlayer &b) {
        if (a.points != b.points)
            return a.points > b.points;
        return a.startRank < b.startRank;
    });
    const int round = e.pairedRounds + 1;
    QVector<Pairing> extra; // pauses and the bye, after the games
    QVector<SwissPlayer> list;
    for (const SwissPlayer &p : all) {
        const Participant part = e.participant(p.id);
        if (part.withdrawnAfter >= 0 && round > part.withdrawnAfter)
            continue;
        if (part.pauses.contains(round)) {
            Pairing pause;
            pause.round = round;
            pause.white = p.id;
            pause.whiteScore = e.pausePoints;
            pause.absent = true;
            extra << pause;
            continue;
        }
        list << p;
    }
    if (list.size() % 2 == 1) {
        int byeIndex = int(list.size()) - 1;
        for (int i = int(list.size()) - 1; i >= 0; --i)
            if (!list.at(i).hadBye) {
                byeIndex = i;
                break;
            }
        Pairing bye;
        bye.round = round;
        bye.white = list.at(byeIndex).id;
        bye.whiteScore = e.byePoints;
        extra << bye;
        list.removeAt(byeIndex);
    }

    const int n = int(list.size());
    QVector<int> partner(n, -1);
    // score groups at the start of the pairing: the top half of a group meets the bottom
    // half in order (1-5, 2-6, 3-7, 4-8), as in the Dutch system
    QVector<int> groupStart(n, 0), groupSize(n, 1);
    for (int i = 0; i < n;) {
        int k = i;
        while (k < n && list.at(k).points == list.at(i).points)
            ++k;
        for (int j = i; j < k; ++j) {
            groupStart[j] = i;
            groupSize[j] = k - i;
        }
        i = k;
    }
    // candidates for player i: same score first, then the ideal partner of the group
    auto candidates = [&](int i, const QVector<bool> &used) {
        QVector<int> c;
        for (int k = 0; k < n; ++k)
            if (k != i && !used.at(k))
                c << k;
        const int half = qMax(1, groupSize.at(i) / 2);
        const int pos = i - groupStart.at(i);
        const int ideal = pos < half ? i + half : i - half;
        std::stable_sort(c.begin(), c.end(), [&](int a, int b) {
            const double da = qAbs(list.at(a).points - list.at(i).points);
            const double db = qAbs(list.at(b).points - list.at(i).points);
            if (da != db)
                return da < db;
            const int ea = qAbs(a - ideal), eb = qAbs(b - ideal);
            if (ea != eb)
                return ea < eb;
            return a > b; // the lower one first (it floats less)
        });
        return c;
    };
    int budget = 0; // keeps the search short with many players
    std::function<bool(QVector<bool> &, bool, bool)> solve = [&](QVector<bool> &used, bool allowRepeat,
                                                                 bool allowColour) -> bool {
        int i = 0;
        while (i < n && used.at(i))
            ++i;
        if (i == n)
            return true;
        if (++budget > 200000)
            return false;
        used[i] = true;
        for (int k : candidates(i, used)) {
            if (!allowRepeat && list.at(i).opponents.contains(list.at(k).id))
                continue;
            if (!allowColour && colourConflict(list.at(i), list.at(k)))
                continue;
            used[k] = true;
            partner[i] = k;
            partner[k] = i;
            if (solve(used, allowRepeat, allowColour))
                return true;
            used[k] = false;
            partner[i] = partner[k] = -1;
        }
        used[i] = false;
        return false;
    };
    bool done = false;
    for (int pass = 0; pass < 3 && !done; ++pass) {
        QVector<bool> used(n, false);
        partner.fill(-1);
        budget = 0;
        done = solve(used, pass == 2, pass >= 1);
    }
    if (!done) {
        // never happens with sane numbers: pair in order
        partner.fill(-1);
        for (int i = 0; i + 1 < n; i += 2) {
            partner[i] = i + 1;
            partner[i + 1] = i;
        }
    }
    QVector<Pairing> made;
    for (int i = 0; i < n; ++i) {
        const int k = partner.at(i);
        if (k < i)
            continue;
        const SwissPlayer &a = list.at(i), &b = list.at(k);
        // colour: a strong wish first, then the lower balance gets White, then the one
        // who had Black last, then the higher player alternating by round
        bool sa, sb;
        const int wa = colourWish(a, &sa), wb = colourWish(b, &sb);
        bool aWhite;
        if (sa != sb)
            aWhite = sa ? wa > 0 : wb < 0;
        else if (wa != wb && wa != 0 && wb != 0)
            aWhite = wa > 0;
        else if (a.colorBalance != b.colorBalance)
            aWhite = a.colorBalance < b.colorBalance;
        else if (a.lastColor != b.lastColor)
            aWhite = a.lastColor < b.lastColor;
        else
            aWhite = (round % 2 == 1) == (a.startRank % 2 == 0);
        Pairing p;
        p.round = round;
        p.white = aWhite ? a.id : b.id;
        p.black = aWhite ? b.id : a.id;
        made << p; // the strongest pairs first
    }
    int board = 0;
    for (Pairing &p : made) {
        p.board = ++board;
        e.pairings << p;
    }
    for (Pairing &p : extra) {
        p.board = ++board;
        e.pairings << p;
    }
    e.pairedRounds = round;
}

// Rounds of a round robin in which a player who withdrew plays no more: open games
// become forfeit wins of the opponents
void forfeitOpenGames(Event &e, const QString &id)
{
    for (Pairing &p : e.pairings) {
        if (p.played() || p.isBye())
            continue;
        if (p.white == id) {
            p.whiteScore = 0;
            p.forfeit = Forfeit::BlackWins;
            p.byHand = true;
            p.playingOn.clear();
        } else if (p.black == id) {
            p.whiteScore = 1;
            p.forfeit = Forfeit::WhiteWins;
            p.byHand = true;
            p.playingOn.clear();
        }
    }
}

void markFinished(Event &e)
{
    if (e.finished() && e.endDate.isEmpty())
        e.endDate = QDate::currentDate().toString(Qt::ISODate);
}

// FIDE table of rating differences for a score fraction (B.02 8.1.2)
int fideDp(double p)
{
    static const int table[51] = { 0,   7,   14,  21,  29,  36,  43,  50,  57,  65,  72,  80,  87,
                                   95,  102, 110, 117, 125, 133, 141, 149, 158, 166, 175, 184, 193,
                                   202, 211, 220, 230, 240, 251, 262, 273, 284, 296, 309, 322, 336,
                                   351, 366, 383, 401, 422, 444, 470, 501, 538, 589, 677, 800 };
    const int hundred = qBound(0, qRound(p * 100), 100);
    return hundred >= 50 ? table[hundred - 50] : -table[50 - hundred];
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

bool Event::roundStarted(int round) const
{
    for (const Pairing &p : pairings)
        if (p.round == round && p.played() && !p.isBye())
            return true;
    return false;
}

bool Event::started() const
{
    for (const Pairing &p : pairings)
        if (p.played() && !p.isBye())
            return true;
    return false;
}

int Event::currentRound() const
{
    const int open = nextOpenPairing();
    if (open >= 0)
        return pairings.at(open).round;
    return qMax(1, pairedRounds);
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

Participant Event::participant(const QString &id) const
{
    const int i = indexOf(id);
    if (i >= 0 && i < participants.size())
        return participants.at(i);
    Participant p;
    if (i >= 0 && i < names.size())
        p.name = names.at(i);
    return p;
}

QString Event::playerName(const QString &id) const
{
    const int i = indexOf(id);
    if (i >= 0 && i < participants.size() && !participants.at(i).name.isEmpty())
        return participants.at(i).name;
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

QString pointsText(double p)
{
    const int whole = int(p);
    const bool half = p - whole > 0.25;
    if (whole == 0 && half)
        return QStringLiteral("½");
    return half ? QStringLiteral("%1½").arg(whole) : QString::number(whole);
}

QString resultText(const Pairing &p)
{
    if (!p.played())
        return QString();
    if (p.isBye())
        return p.absent ? tr("pause (%1)").arg(pointsText(p.whiteScore)) : tr("bye (%1)").arg(pointsText(p.whiteScore));
    switch (p.forfeit) {
    case Forfeit::WhiteWins: return QStringLiteral("+:-");
    case Forfeit::BlackWins: return QStringLiteral("-:+");
    case Forfeit::Both: return QStringLiteral("-:-");
    case Forfeit::None: break;
    }
    return resultText(p.whiteScore);
}

QVector<TimeChoice> timeChoices()
{
    return { { 5, 3 }, { 10, 5 }, { 15, 10 }, { 30, 0 }, { 60, 30 }, { 90, 30 }, { 0, 0 } };
}

QString timeControlText(const Event &e)
{
    if (e.baseMs <= 0)
        return tr("no clock");
    return tr("%1 min + %2 s").arg(e.baseMs / 60000).arg(e.incrementMs / 1000);
}

QString ratingBaseName(RatingBase b)
{
    switch (b) {
    case RatingBase::Elo: return tr("Elo");
    case RatingBase::Dwz: return tr("DWZ");
    case RatingBase::MbChess: return tr("mbChess rating");
    }
    return QString();
}

QString newGuestId()
{
    return QStringLiteral("g-%1%2")
        .arg(QDateTime::currentMSecsSinceEpoch() % 0x1000000, 6, 16, QLatin1Char('0'))
        .arg(QRandomGenerator::global()->bounded(0x10000), 4, 16, QLatin1Char('0'));
}

bool isGuestId(const QString &id)
{
    return id.startsWith(QLatin1String("g-"));
}

int ratingOf(const Event &e, const QString &id)
{
    const Participant p = e.participant(id);
    switch (e.ratingBase) {
    case RatingBase::Elo:
        return p.elo > 0 ? p.elo : p.dwz > 0 ? p.dwz : p.mbchessElo;
    case RatingBase::Dwz:
        return p.dwz > 0 ? p.dwz : p.elo > 0 ? p.elo : p.mbchessElo;
    case RatingBase::MbChess:
        return p.mbchessElo > 0 ? p.mbchessElo : p.elo > 0 ? p.elo : p.dwz;
    }
    return 0;
}

Event createWith(const QString &name, Type type, const QStringList &ids, const QVector<Participant> &participants,
                 bool rated, int rounds, bool doubleRound, qint64 baseMs, qint64 incrementMs, bool colorFirst)
{
    Event e;
    // the club server (club.*) brings events of other computers: a random part keeps ids apart
    e.id = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"))
        + QStringLiteral("-%1").arg(QRandomGenerator::global()->bounded(0x10000), 4, 16, QLatin1Char('0'));
    e.name = name;
    e.type = type;
    e.players = ids;
    e.participants = participants;
    e.rated = rated;
    e.doubleRound = doubleRound;
    e.rounds = qMax(1, rounds);
    e.baseMs = baseMs;
    e.incrementMs = incrementMs;
    e.created = QDate::currentDate().toString(Qt::ISODate);
    e.tiebreaks = defaultTiebreaks(type);
    normalize(e);
    if (type == Type::Swiss) {
        // start list by rating, then by name
        QVector<int> order(int(e.players.size()));
        for (int i = 0; i < order.size(); ++i)
            order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&e](int a, int b) {
            const int ra = ratingOf(e, e.players.at(a)), rb = ratingOf(e, e.players.at(b));
            if (ra != rb)
                return ra > rb;
            return e.names.at(a).compare(e.names.at(b), Qt::CaseInsensitive) < 0;
        });
        QStringList p;
        QStringList n;
        QVector<Participant> part;
        for (int i : order) {
            p << e.players.at(i);
            n << e.names.at(i);
            part << e.participants.at(i);
        }
        e.players = p;
        e.names = n;
        e.participants = part;
    }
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
        e.rounds = qBound(1, rounds, qMax(1, int(e.players.size()) - 1 + int(e.players.size() % 2)));
        pairSwissRound(e);
        break;
    }
    return e;
}

bool applyResult(Event &e, int index, double whiteScore, bool byHand, Forfeit forfeit)
{
    if (index < 0 || index >= e.pairings.size() || e.pairings.at(index).played())
        return false;
    Pairing &p = e.pairings[index];
    if (p.isBye())
        return false;
    switch (forfeit) {
    case Forfeit::WhiteWins: whiteScore = 1; break;
    case Forfeit::BlackWins: whiteScore = 0; break;
    case Forfeit::Both: whiteScore = 0; break;
    case Forfeit::None: break;
    }
    p.whiteScore = whiteScore;
    p.byHand = byHand;
    p.forfeit = forfeit;
    p.playingOn.clear();
    if (e.type == Type::Swiss && e.roundComplete(e.pairedRounds))
        pairNextRound(e);
    markFinished(e);
    return true;
}

bool canCorrect(const Event &e, int index)
{
    if (index < 0 || index >= e.pairings.size())
        return false;
    const Pairing &p = e.pairings.at(index);
    if (!p.played() || p.isBye())
        return false;
    return e.type != Type::Swiss || p.round == e.pairedRounds;
}

bool correctResult(Event &e, int index, double whiteScore, Forfeit forfeit)
{
    if (!canCorrect(e, index))
        return false;
    Pairing &p = e.pairings[index];
    if (whiteScore < 0) {
        // back to "not played"
        p.whiteScore = -1;
        p.forfeit = Forfeit::None;
        p.byHand = false;
        e.endDate.clear();
        return true;
    }
    switch (forfeit) {
    case Forfeit::WhiteWins: whiteScore = 1; break;
    case Forfeit::BlackWins: whiteScore = 0; break;
    case Forfeit::Both: whiteScore = 0; break;
    case Forfeit::None: break;
    }
    p.whiteScore = whiteScore;
    p.forfeit = forfeit;
    p.byHand = true;
    if (e.type == Type::Swiss && e.roundComplete(e.pairedRounds))
        pairNextRound(e);
    markFinished(e);
    return true;
}

bool pairNextRound(Event &e)
{
    if (e.type != Type::Swiss || e.pairedRounds >= e.rounds || !e.roundComplete(e.pairedRounds))
        return false;
    pairSwissRound(e);
    // players without a game this round (all others paused or withdrew) are complete at once
    markFinished(e);
    return true;
}

bool canRepairRound(const Event &e)
{
    return e.type == Type::Swiss && e.pairedRounds >= 1 && !e.roundStarted(e.pairedRounds);
}

bool repairRound(Event &e)
{
    if (!canRepairRound(e))
        return false;
    const int round = e.pairedRounds;
    for (int i = int(e.pairings.size()) - 1; i >= 0; --i)
        if (e.pairings.at(i).round == round)
            e.pairings.removeAt(i);
    e.pairedRounds = round - 1;
    pairSwissRound(e);
    return true;
}

bool canEditPairing(const Event &e, int index)
{
    if (index < 0 || index >= e.pairings.size())
        return false;
    const Pairing &p = e.pairings.at(index);
    return e.isTournament() && !p.isBye() && !p.played() && !e.roundStarted(p.round);
}

bool swapColours(Event &e, int index)
{
    if (!canEditPairing(e, index))
        return false;
    std::swap(e.pairings[index].white, e.pairings[index].black);
    return true;
}

bool swapOpponents(Event &e, int a, int b)
{
    if (a == b || !canEditPairing(e, a) || !canEditPairing(e, b) || e.pairings.at(a).round != e.pairings.at(b).round)
        return false;
    std::swap(e.pairings[a].black, e.pairings[b].black);
    return true;
}

bool canAddParticipant(const Event &e)
{
    if (e.type == Type::RoundRobin)
        return !e.started();
    if (e.type == Type::Swiss)
        return e.pairedRounds < e.rounds || !e.roundStarted(e.pairedRounds);
    return false;
}

bool addParticipant(Event &e, const QString &id, const Participant &part)
{
    if (id.isEmpty() || e.players.contains(id) || !canAddParticipant(e))
        return false;
    normalize(e);
    e.players << id;
    e.names << part.name;
    e.participants << part;
    if (e.type == Type::RoundRobin) {
        pairRoundRobin(e);
    } else if (e.type == Type::Swiss) {
        // more players allow more rounds
        if (canRepairRound(e))
            repairRound(e);
    }
    return true;
}

bool canRemoveParticipant(const Event &e)
{
    if (e.type == Type::RoundRobin)
        return !e.started();
    if (e.type == Type::Swiss)
        return e.pairedRounds <= 1 && !e.started();
    return false;
}

bool removeParticipant(Event &e, const QString &id)
{
    const int i = e.indexOf(id);
    if (i < 0 || !canRemoveParticipant(e) || e.players.size() <= 2)
        return false;
    normalize(e);
    e.players.removeAt(i);
    e.names.removeAt(i);
    e.participants.removeAt(i);
    if (e.type == Type::RoundRobin) {
        pairRoundRobin(e);
    } else {
        e.pairings.clear();
        e.pairedRounds = 0;
        e.rounds = qBound(1, e.rounds, qMax(1, int(e.players.size()) - 1 + int(e.players.size() % 2)));
        pairSwissRound(e);
    }
    return true;
}

bool withdraw(Event &e, const QString &id)
{
    const int i = e.indexOf(id);
    if (i < 0 || !e.isTournament())
        return false;
    normalize(e);
    Participant &p = e.participants[i];
    if (p.withdrawn())
        return false;
    if (e.type == Type::Swiss) {
        // the open game of this round is lost by forfeit, no more pairings from the next round
        p.withdrawnAfter = e.pairedRounds;
        for (Pairing &pr : e.pairings) {
            if (pr.round != e.pairedRounds || pr.played())
                continue;
            if (pr.white == id || pr.black == id) {
                pr.whiteScore = pr.white == id ? 0 : 1;
                pr.forfeit = pr.white == id ? Forfeit::BlackWins : Forfeit::WhiteWins;
                pr.byHand = true;
                pr.playingOn.clear();
            }
        }
        if (e.roundComplete(e.pairedRounds))
            pairNextRound(e);
    } else {
        int last = 0;
        for (const Pairing &pr : e.pairings)
            if (pr.played() && (pr.white == id || pr.black == id))
                last = qMax(last, pr.round);
        p.withdrawnAfter = last;
        forfeitOpenGames(e, id);
    }
    markFinished(e);
    return true;
}

bool setPause(Event &e, const QString &id, int round, bool on)
{
    const int i = e.indexOf(id);
    if (i < 0 || e.type != Type::Swiss || round < 1 || round > e.rounds)
        return false;
    normalize(e);
    Participant &p = e.participants[i];
    if (round <= e.pairedRounds) {
        // the round is paired: only possible as long as it has no result, it is paired again
        if (round != e.pairedRounds || e.roundStarted(round))
            return false;
    }
    if (on && !p.pauses.contains(round))
        p.pauses << round;
    else if (!on)
        p.pauses.removeAll(round);
    else
        return false;
    std::sort(p.pauses.begin(), p.pauses.end());
    if (round == e.pairedRounds)
        repairRound(e);
    return true;
}

// --- tie-breaks ---

QStringList tiebreakKeys()
{
    return { QStringLiteral("bh"),   QStringLiteral("bh1"),  QStringLiteral("bhm"),  QStringLiteral("sb"),
             QStringLiteral("de"),   QStringLiteral("win"),  QStringLiteral("blk"),  QStringLiteral("prog"),
             QStringLiteral("aro"),  QStringLiteral("tpr") };
}

QStringList defaultTiebreaks(Type t)
{
    if (t == Type::Swiss)
        return { QStringLiteral("bh1"), QStringLiteral("bh"), QStringLiteral("sb"), QStringLiteral("de") };
    if (t == Type::RoundRobin)
        return { QStringLiteral("de"), QStringLiteral("sb"), QStringLiteral("win") };
    return { QStringLiteral("sb"), QStringLiteral("win") };
}

QString tiebreakName(const QString &k)
{
    if (k == QLatin1String("bh")) return tr("Buchholz");
    if (k == QLatin1String("bh1")) return tr("Buchholz cut 1");
    if (k == QLatin1String("bhm")) return tr("Median Buchholz");
    if (k == QLatin1String("sb")) return tr("Sonneborn-Berger");
    if (k == QLatin1String("de")) return tr("Direct encounter");
    if (k == QLatin1String("win")) return tr("Number of wins");
    if (k == QLatin1String("blk")) return tr("Games with Black");
    if (k == QLatin1String("prog")) return tr("Progressive score");
    if (k == QLatin1String("aro")) return tr("Average rating of opponents");
    if (k == QLatin1String("tpr")) return tr("Tournament performance");
    return k;
}

QString tiebreakShort(const QString &k)
{
    if (k == QLatin1String("bh")) return tr("BH");
    if (k == QLatin1String("bh1")) return tr("BH-1");
    if (k == QLatin1String("bhm")) return tr("BH-M");
    if (k == QLatin1String("sb")) return tr("SB");
    if (k == QLatin1String("de")) return tr("DE");
    if (k == QLatin1String("win")) return tr("Wins");
    if (k == QLatin1String("blk")) return tr("Black");
    if (k == QLatin1String("prog")) return tr("Prog");
    if (k == QLatin1String("aro")) return tr("ARO");
    if (k == QLatin1String("tpr")) return tr("Perf");
    return k;
}

QString tiebreakHelp(const QString &k)
{
    if (k == QLatin1String("bh"))
        return tr("Sum of the points of all opponents; a round without a game counts with the player's own points.");
    if (k == QLatin1String("bh1"))
        return tr("Buchholz without the weakest opponent.");
    if (k == QLatin1String("bhm"))
        return tr("Buchholz without the strongest and the weakest opponent.");
    if (k == QLatin1String("sb"))
        return tr("Points of the beaten opponents plus half the points of the opponents with a draw.");
    if (k == QLatin1String("de"))
        return tr("Points in the games among the players with the same points (only if they all played each other).");
    if (k == QLatin1String("win"))
        return tr("Games won over the board.");
    if (k == QLatin1String("blk"))
        return tr("Games played with Black.");
    if (k == QLatin1String("prog"))
        return tr("Sum of the points after each round: early points count more.");
    if (k == QLatin1String("aro"))
        return tr("Average rating of the opponents (games over the board).");
    if (k == QLatin1String("tpr"))
        return tr("Average rating of the opponents plus the FIDE difference for the score in percent.");
    return QString();
}

bool tiebreakIsRating(const QString &k)
{
    return k == QLatin1String("aro") || k == QLatin1String("tpr") || k == QLatin1String("win")
        || k == QLatin1String("blk");
}

QVector<Standing> standings(const Event &e)
{
    QHash<QString, int> index;
    QVector<Standing> list;
    const int rounds = qMax(e.pairedRounds, e.rounds);
    for (int i = 0; i < e.players.size(); ++i) {
        Standing s;
        s.id = e.players.at(i);
        s.name = e.playerName(s.id);
        s.startRank = i + 1;
        s.afterRound = QVector<double>(rounds, 0.0);
        index.insert(s.id, i);
        list << s;
    }
    // per player: (opponent index or -1 for a round without a game, own score, colour)
    struct Entry
    {
        int round;
        int opponent; // -1: no game (bye, pause, forfeit)
        double score;
        int colour;   // +1 white, -1 black
    };
    QVector<QVector<Entry>> entries(int(list.size()));
    QVector<QVector<double>> roundPoints(int(list.size()), QVector<double>(rounds, 0.0));
    for (const Pairing &p : e.pairings) {
        if (!p.played() || !index.contains(p.white))
            continue;
        const int wi = index.value(p.white);
        Standing &w = list[wi];
        w.points += p.whiteScore;
        if (p.round >= 1 && p.round <= rounds)
            roundPoints[wi][p.round - 1] += p.whiteScore;
        if (p.isBye()) {
            entries[wi] << Entry{ p.round, -1, p.whiteScore, 0 };
            continue;
        }
        if (!index.contains(p.black))
            continue;
        const int bi = index.value(p.black);
        Standing &b = list[bi];
        b.points += p.blackScore();
        if (p.round >= 1 && p.round <= rounds)
            roundPoints[bi][p.round - 1] += p.blackScore();
        if (p.isForfeit()) {
            entries[wi] << Entry{ p.round, -1, p.whiteScore, 0 };
            entries[bi] << Entry{ p.round, -1, p.blackScore(), 0 };
            continue;
        }
        entries[wi] << Entry{ p.round, bi, p.whiteScore, 1 };
        entries[bi] << Entry{ p.round, wi, p.blackScore(), -1 };
        w.games++;
        b.games++;
        if (p.whiteScore > 0.75) {
            w.wins++;
            b.losses++;
        } else if (p.whiteScore < 0.25) {
            b.wins++;
            w.losses++;
        } else {
            w.draws++;
            b.draws++;
        }
    }
    for (int i = 0; i < list.size(); ++i) {
        double sum = 0;
        for (int r = 0; r < rounds; ++r) {
            sum += roundPoints.at(i).at(r);
            list[i].afterRound[r] = sum;
        }
        if (e.pairedRounds < rounds)
            list[i].afterRound.resize(qMax(0, e.pairedRounds));
    }

    // Buchholz values: one value per round with a pairing in a Swiss tournament; a round
    // without a game counts the player's own points (FIDE: "virtual opponent").
    // Round robin and matches: opponents only.
    const bool swiss = e.type == Type::Swiss;
    auto opponentValues = [&](int i) {
        QVector<double> v;
        for (const Entry &en : entries.at(i)) {
            if (en.opponent >= 0)
                v << list.at(en.opponent).points;
            else if (swiss)
                v << list.at(i).points;
        }
        std::sort(v.begin(), v.end());
        return v;
    };
    // direct encounter within groups of the same points
    QHash<int, double> direct;
    {
        QHash<double, QVector<int>> groups;
        for (int i = 0; i < list.size(); ++i)
            groups[list.at(i).points] << i;
        for (auto it = groups.constBegin(); it != groups.constEnd(); ++it) {
            const QVector<int> &g = it.value();
            if (g.size() < 2)
                continue;
            QSet<int> members(g.cbegin(), g.cend());
            bool complete = true;
            for (int a : g) {
                QSet<int> met;
                for (const Entry &en : entries.at(a))
                    if (en.opponent >= 0 && members.contains(en.opponent))
                        met << en.opponent;
                if (met.size() != g.size() - 1)
                    complete = false;
            }
            for (int a : g) {
                double s = 0;
                if (complete)
                    for (const Entry &en : entries.at(a))
                        if (en.opponent >= 0 && members.contains(en.opponent))
                            s += en.score;
                direct.insert(a, s);
            }
        }
    }
    for (int i = 0; i < list.size(); ++i) {
        Standing &s = list[i];
        const QVector<double> opp = opponentValues(i);
        double bh = 0;
        for (double v : opp)
            bh += v;
        s.buchholz = bh;
        double bh1 = bh, bhm = bh;
        if (!opp.isEmpty())
            bh1 -= opp.constFirst();
        if (opp.size() >= 3)
            bhm -= opp.constFirst() + opp.constLast();
        double sb = 0;
        int black = 0;
        int ratingSum = 0, rated = 0;
        double ratedScore = 0;
        for (const Entry &en : entries.at(i)) {
            if (en.opponent < 0)
                continue;
            sb += en.score * list.at(en.opponent).points;
            if (en.colour < 0)
                ++black;
            const int r = ratingOf(e, list.at(en.opponent).id);
            if (r > 0) {
                ratingSum += r;
                ++rated;
                ratedScore += en.score;
            }
        }
        s.sonneborn = sb;
        double prog = 0;
        for (double v : s.afterRound)
            prog += v;
        const double aro = rated > 0 ? double(ratingSum) / rated : 0;
        const double tpr = rated > 0 ? qRound(aro) + fideDp(ratedScore / rated) : 0;
        for (const QString &k : e.tiebreaks) {
            double v = 0;
            if (k == QLatin1String("bh")) v = bh;
            else if (k == QLatin1String("bh1")) v = bh1;
            else if (k == QLatin1String("bhm")) v = bhm;
            else if (k == QLatin1String("sb")) v = sb;
            else if (k == QLatin1String("de")) v = direct.value(i, 0);
            else if (k == QLatin1String("win")) v = s.wins;
            else if (k == QLatin1String("blk")) v = black;
            else if (k == QLatin1String("prog")) v = prog;
            else if (k == QLatin1String("aro")) v = qRound(aro);
            else if (k == QLatin1String("tpr")) v = tpr;
            s.tiebreaks << v;
        }
    }
    auto less = [](const Standing &a, const Standing &b) {
        if (a.points != b.points)
            return a.points > b.points;
        for (int k = 0; k < a.tiebreaks.size() && k < b.tiebreaks.size(); ++k)
            if (qAbs(a.tiebreaks.at(k) - b.tiebreaks.at(k)) > 1e-9)
                return a.tiebreaks.at(k) > b.tiebreaks.at(k);
        return false;
    };
    std::stable_sort(list.begin(), list.end(), less);
    for (int i = 0; i < list.size(); ++i)
        list[i].rank = i > 0 && !less(list.at(i - 1), list.at(i)) ? list.at(i - 1).rank : i + 1;
    return list;
}

QString crossCell(const Event &e, const QString &rowId, const QString &columnId)
{
    if (rowId == columnId)
        return QStringLiteral("■");
    QString text;
    for (const Pairing &p : e.pairings) {
        double score = -1;
        bool forfeit = false;
        if (p.white == rowId && p.black == columnId) {
            score = p.whiteScore;
        } else if (p.black == rowId && p.white == columnId) {
            score = p.played() ? p.blackScore() : -1;
        } else {
            continue;
        }
        forfeit = p.isForfeit();
        if (score < 0)
            text += QStringLiteral("·");
        else if (forfeit)
            text += score > 0.75 ? QStringLiteral("+") : QStringLiteral("-");
        else
            text += score > 0.75 ? QStringLiteral("1") : score > 0.25 ? QStringLiteral("½") : QStringLiteral("0");
    }
    return text;
}

QString swissCell(const Event &e, const QString &id, int round)
{
    for (const Pairing &p : e.pairings) {
        if (p.round != round || (p.white != id && p.black != id))
            continue;
        if (p.isBye())
            return p.absent ? QStringLiteral("P%1").arg(p.played() ? pointsText(p.whiteScore) : QString())
                            : QStringLiteral("F%1").arg(p.played() ? pointsText(p.whiteScore) : QString());
        const bool white = p.white == id;
        const QString other = white ? p.black : p.white;
        QString text = QString::number(e.indexOf(other) + 1) + (white ? tr("w", "colour White") : tr("b", "colour Black"));
        if (!p.played())
            return text;
        const double s = white ? p.whiteScore : p.blackScore();
        if (p.isForfeit())
            return text + (s > 0.75 ? QStringLiteral("+") : QStringLiteral("-"));
        return text + (s > 0.75 ? QStringLiteral("1") : s > 0.25 ? QStringLiteral("½") : QStringLiteral("0"));
    }
    return QString();
}

bool mergeResults(Event &e, const Event &other)
{
    bool changed = false;
    for (int round = 1; round <= qMax(e.pairedRounds, other.pairedRounds); ++round) {
        // Swiss: a round the other computer paired and this one did not (it had the
        // results): take its pairings once this round's games here are known
        if (round > e.pairedRounds) {
            if (e.type != Type::Swiss || round != e.pairedRounds + 1 || !e.roundComplete(e.pairedRounds))
                break;
            for (const Pairing &p : other.pairings)
                if (p.round == round)
                    e.pairings << p;
            e.pairedRounds = round;
            changed = true;
            continue;
        }
        for (Pairing &p : e.pairings) {
            if (p.round != round || p.played())
                continue;
            for (const Pairing &o : other.pairings) {
                if (o.round != p.round || o.white != p.white || o.black != p.black)
                    continue;
                if (o.played()) {
                    p.whiteScore = o.whiteScore;
                    p.forfeit = o.forfeit;
                    p.byHand = o.byHand;
                    p.playingOn.clear();
                    changed = true;
                } else if (o.playingOn != p.playingOn && !o.playingOn.isEmpty()) {
                    p.playingOn = o.playingOn;
                    changed = true;
                }
                break;
            }
        }
    }
    // withdrawals and pauses from the other computer
    for (int i = 0; i < e.players.size() && i < e.participants.size(); ++i) {
        const int k = other.indexOf(e.players.at(i));
        if (k < 0 || k >= other.participants.size())
            continue;
        Participant &p = e.participants[i];
        const Participant &o = other.participants.at(k);
        if (!p.withdrawn() && o.withdrawn()) {
            p.withdrawnAfter = o.withdrawnAfter;
            changed = true;
        }
        for (int r : o.pauses)
            if (r > e.pairedRounds && !p.pauses.contains(r)) {
                p.pauses << r;
                changed = true;
            }
    }
    if (e.type == Type::Swiss && e.pairedRounds < e.rounds && e.roundComplete(e.pairedRounds))
        changed = pairNextRound(e) || changed;
    if (changed)
        markFinished(e);
    return changed;
}

QString mergePgn(const QString &a, const QString &b)
{
    // split into games at "[Event " at the start of a line
    auto split = [](const QString &text) {
        QStringList games;
        static const QRegularExpression start(QStringLiteral("(?m)^\\[Event "));
        QRegularExpressionMatchIterator it = start.globalMatch(text);
        QVector<int> starts;
        while (it.hasNext())
            starts << int(it.next().capturedStart());
        for (int i = 0; i < starts.size(); ++i) {
            const int end = i + 1 < starts.size() ? starts.at(i + 1) : int(text.size());
            const QString g = text.mid(starts.at(i), end - starts.at(i)).trimmed();
            if (!g.isEmpty())
                games << g;
        }
        return games;
    };
    QStringList result = split(a);
    QSet<QString> known;
    for (const QString &g : std::as_const(result))
        known << QString(g).remove(QRegularExpression(QStringLiteral("\\s+")));
    for (const QString &g : split(b)) {
        const QString key = QString(g).remove(QRegularExpression(QStringLiteral("\\s+")));
        if (!known.contains(key)) {
            known << key;
            result << g;
        }
    }
    return result.isEmpty() ? QString() : result.join(QStringLiteral("\n\n")) + QStringLiteral("\n\n");
}

// --- JSON ---

QJsonObject toJsonObject(const Event &ev)
{
    Event e = ev;
    normalize(e);
    QJsonObject o;
    o.insert(QStringLiteral("name"), e.name);
    o.insert(QStringLiteral("type"), QLatin1String(typeKey(e.type)));
    o.insert(QStringLiteral("players"), QJsonArray::fromStringList(e.players));
    o.insert(QStringLiteral("names"), QJsonArray::fromStringList(e.names));
    QJsonArray parts;
    for (const Participant &p : std::as_const(e.participants))
        parts.append(participantToJson(p));
    o.insert(QStringLiteral("participants"), parts);
    o.insert(QStringLiteral("rated"), e.rated);
    o.insert(QStringLiteral("doubleRound"), e.doubleRound);
    o.insert(QStringLiteral("rounds"), e.rounds);
    o.insert(QStringLiteral("baseMs"), double(e.baseMs));
    o.insert(QStringLiteral("incrementMs"), double(e.incrementMs));
    o.insert(QStringLiteral("created"), e.created);
    if (!e.site.isEmpty())
        o.insert(QStringLiteral("site"), e.site);
    if (!e.arbiter.isEmpty())
        o.insert(QStringLiteral("arbiter"), e.arbiter);
    if (!e.endDate.isEmpty())
        o.insert(QStringLiteral("endDate"), e.endDate);
    o.insert(QStringLiteral("ratingBase"), QLatin1String(ratingBaseKey(e.ratingBase)));
    o.insert(QStringLiteral("byePoints"), e.byePoints);
    o.insert(QStringLiteral("pausePoints"), e.pausePoints);
    o.insert(QStringLiteral("tiebreaks"), QJsonArray::fromStringList(e.tiebreaks));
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
        if (p.forfeit != Forfeit::None)
            po.insert(QStringLiteral("forfeit"), int(p.forfeit));
        if (p.absent)
            po.insert(QStringLiteral("absent"), true);
        if (!p.playingOn.isEmpty())
            po.insert(QStringLiteral("playingOn"), p.playingOn);
        list.append(po);
    }
    o.insert(QStringLiteral("pairings"), list);
    return o;
}

Event fromJsonObject(const QString &id, const QJsonObject &o)
{
    Event e;
    e.id = id;
    e.name = o.value(QStringLiteral("name")).toString();
    e.type = typeFromKey(o.value(QStringLiteral("type")).toString());
    e.players = stringList(o.value(QStringLiteral("players")));
    e.names = stringList(o.value(QStringLiteral("names")));
    for (const QJsonValue &v : o.value(QStringLiteral("participants")).toArray())
        e.participants << participantFromJson(v.toObject());
    e.rated = o.value(QStringLiteral("rated")).toBool();
    e.doubleRound = o.value(QStringLiteral("doubleRound")).toBool();
    e.rounds = qMax(1, o.value(QStringLiteral("rounds")).toInt(1));
    e.baseMs = qint64(o.value(QStringLiteral("baseMs")).toDouble());
    e.incrementMs = qint64(o.value(QStringLiteral("incrementMs")).toDouble());
    e.created = o.value(QStringLiteral("created")).toString();
    e.site = o.value(QStringLiteral("site")).toString();
    e.arbiter = o.value(QStringLiteral("arbiter")).toString();
    e.endDate = o.value(QStringLiteral("endDate")).toString();
    // older events: the start list was sorted by the mbChess rating
    e.ratingBase = o.contains(QStringLiteral("ratingBase"))
        ? ratingBaseFromKey(o.value(QStringLiteral("ratingBase")).toString())
        : RatingBase::MbChess;
    e.byePoints = o.value(QStringLiteral("byePoints")).toDouble(1.0);
    e.pausePoints = o.value(QStringLiteral("pausePoints")).toDouble(0.0);
    e.tiebreaks = o.contains(QStringLiteral("tiebreaks")) ? stringList(o.value(QStringLiteral("tiebreaks")))
                                                          : defaultTiebreaks(e.type);
    const QStringList known = tiebreakKeys();
    for (int i = int(e.tiebreaks.size()) - 1; i >= 0; --i)
        if (!known.contains(e.tiebreaks.at(i)))
            e.tiebreaks.removeAt(i);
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
        p.forfeit = Forfeit(qBound(0, po.value(QStringLiteral("forfeit")).toInt(), 3));
        p.absent = po.value(QStringLiteral("absent")).toBool();
        p.playingOn = po.value(QStringLiteral("playingOn")).toString();
        e.pairings << p;
    }
    normalize(e);
    return e;
}

} // namespace events
