// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - repertoire from the own mistakes (spaced repetition).
#include "repertoirereview.h"

#include "trainer.h"

#include <chesscore/notation.h>
#include <pgn/pgn.h>

#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QSettings>

#include <algorithm>

using namespace mbc;

namespace review {

namespace {

QString key(const QString &source, Color color)
{
    return QStringLiteral("training/review/%1/%2")
        .arg(QFileInfo(source).fileName(), color == White ? QStringLiteral("white") : QStringLiteral("black"));
}

// position without move counters
QString posKey(const QString &fen) { return fen.section(QLatin1Char(' '), 0, 3); }

void store(const QString &source, Color color, const QVector<Item> &list)
{
    QStringList out;
    for (const Item &i : list)
        out << QStringLiteral("%1|%2|%3|%4").arg(i.fen, i.move).arg(i.box).arg(i.due.toString(Qt::ISODate));
    QSettings s;
    if (out.isEmpty())
        s.remove(key(source, color));
    else
        s.setValue(key(source, color), out);
}

// All moves of a repertoire: position key -> UCI moves
QHash<QString, QSet<QString>> tree(const QString &path)
{
    QHash<QString, QSet<QString>> t;
    QVector<Game> games;
    if (!pgn::readFile(path, &games, nullptr))
        return t;
    for (const Game &g : games) {
        if (!(g.startPosition() == Position::startPosition()))
            continue;
        QVector<Game::NodeId> todo { Game::RootNode };
        while (!todo.isEmpty()) {
            const Game::NodeId id = todo.takeLast();
            for (Game::NodeId child : g.children(id)) {
                t[posKey(g.nodePosition(id).toFen())].insert(toUci(g.nodeMove(child)));
                todo.append(child);
            }
        }
    }
    return t;
}

} // namespace

int interval(int box)
{
    static const int days[] = { 1, 1, 3, 7, 21 };
    return days[qBound(0, box, 4)];
}

QVector<Item> items(const QString &source, Color color)
{
    QVector<Item> list;
    for (const QString &line : QSettings().value(key(source, color)).toStringList()) {
        const QStringList f = line.split(QLatin1Char('|'));
        if (f.size() != 4)
            continue;
        Item i;
        i.fen = f.at(0);
        i.move = f.at(1);
        i.box = qBound(1, f.at(2).toInt(), 4);
        i.due = QDate::fromString(f.at(3), Qt::ISODate);
        if (!i.due.isValid())
            i.due = QDate::currentDate();
        list.append(i);
    }
    return list;
}

int dueCount(const QString &source, Color color, const QDate &today)
{
    int n = 0;
    for (const Item &i : items(source, color))
        n += i.due <= today;
    return n;
}

Item nextDue(const QString &source, Color color, const QDate &today)
{
    Item best;
    for (const Item &i : items(source, color))
        if (i.due <= today && (best.fen.isEmpty() || i.due < best.due || (i.due == best.due && i.box < best.box)))
            best = i;
    return best;
}

bool contains(const QString &source, Color color, const Position &position)
{
    const QString k = posKey(position.toFen());
    for (const Item &i : items(source, color))
        if (posKey(i.fen) == k)
            return true;
    return false;
}

void recordMistake(const QString &source, Color color, const Position &position, const QString &uci)
{
    QVector<Item> list = items(source, color);
    const QString k = posKey(position.toFen());
    for (Item &i : list)
        if (posKey(i.fen) == k) {
            i.box = 1;
            i.move = uci;
            i.due = QDate::currentDate();
            store(source, color, list);
            return;
        }
    Item i;
    i.fen = position.toFen();
    i.move = uci;
    i.box = 1;
    i.due = QDate::currentDate();
    list.append(i);
    store(source, color, list);
}

void recordAnswer(const QString &source, Color color, const Position &position, bool correct, const QDate &today)
{
    QVector<Item> list = items(source, color);
    const QString k = posKey(position.toFen());
    for (int n = 0; n < list.size(); ++n) {
        Item &i = list[n];
        if (posKey(i.fen) != k)
            continue;
        if (!correct) {
            i.box = 1;
            i.due = today.addDays(interval(1));
        } else if (i.box >= 4) {
            list.removeAt(n); // learnt
        } else {
            ++i.box;
            i.due = today.addDays(interval(i.box));
        }
        store(source, color, list);
        return;
    }
}

void remove(const QString &source, Color color, const Position &position)
{
    QVector<Item> list = items(source, color);
    const QString k = posKey(position.toFen());
    list.erase(std::remove_if(list.begin(), list.end(), [&k](const Item &i) { return posKey(i.fen) == k; }), list.end());
    store(source, color, list);
}

void clear(const QString &source, Color color)
{
    QSettings().remove(key(source, color));
}

QStringList checkGame(const Game &game, Color player)
{
    QStringList names;
    const QVector<Game::NodeId> line = game.mainLine();
    if (!(game.startPosition() == Position::startPosition()) || line.size() < 4)
        return names;
    for (const training::Repertoire &r : training::repertoires()) {
        if (r.color >= 0 && Color(r.color) != player)
            continue;
        const QHash<QString, QSet<QString>> t = tree(r.path);
        Game::NodeId prev = Game::RootNode;
        for (Game::NodeId id : line) {
            const Position &pos = game.nodePosition(prev);
            const auto it = t.constFind(posKey(pos.toFen()));
            if (it == t.constEnd())
                break; // out of the repertoire (by the opponent, or the line ends)
            const QString uci = toUci(game.nodeMove(id));
            if (!it->contains(uci)) {
                // the player's own move, after following the line for at least two moves
                if (pos.sideToMove() == player && pos.fullmoveNumber() >= 3) {
                    recordMistake(r.path, player, pos, uci);
                    names << r.name;
                }
                break;
            }
            prev = id;
        }
    }
    return names;
}

} // namespace review
