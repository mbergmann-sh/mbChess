// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess book tool (developer tool, not part of the normal build): makes and merges
// PolyGlot opening books (.bin) from ChessBase books, game databases and repertoires,
// and measures how well a book covers a set of games.
//
//   mbchess-booktool ctg <book.ctg> <out.bin> [--plies N] [--min-games N]
//   mbchess-booktool games <out.bin> <games.pgn|games.cbh>... [--plies N] [--min-games N] [--popular]
//   mbchess-booktool repertoire <out.bin> <file.pgn>... [--plies N]
//   mbchess-booktool merge <out.bin> <in.bin>[=factor][!]... [--min-share P] [--max-plies N]
//   mbchess-booktool info <book.bin>
//   mbchess-booktool coverage <book.bin|.ctg> <games.pgn|games.cbh> [--max-games N]
//
// ctg:        walks the ChessBase book from the start position; moves with weight 0
//             ("don't play", ?, ??, ?!) and moves with fewer than N games are left out.
// games:      as BookBuilder (Crafty-like: frequency and score of the moves); with
//             --popular every move played often enough stays (see cmdPopular).
// repertoire: all moves of all variations count; a move's weight is the number of lines
//             that go through it.
// merge:      in every position the weights of each book are turned into shares (sum 1),
//             multiplied by the book's factor and added up; the result is scaled so that
//             the moves of a position share 10000. Moves below P per cent are dropped,
//             except those of books marked with "!" (e.g. own repertoires).
//             The learn field (games, score) is taken from the book with most games.
//             --max-plies keeps only positions reachable from the start within N plies
//             through moves of the merged book (drops orphaned entries).
#include <book/bookbuilder.h>
#include <book/ctgbook.h>
#include <book/polyglot.h>
#include <chesscore/game.h>
#include <chesscore/notation.h>
#include <chesscore/position.h>
#include <pgn/chessbase.h>
#include <pgn/pgn.h>

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSaveFile>
#include <QSet>
#include <QTextStream>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <functional>
#include <map>
#include <vector>

using namespace mbc;
using namespace mbc::book;

namespace {

QTextStream &out()
{
    static QTextStream s(stdout);
    return s;
}

struct Entry
{
    quint64 key;
    quint16 move;
    quint16 weight;
    quint32 learn;
};

std::vector<Entry> readBin(const QString &path)
{
    std::vector<Entry> v;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        out() << "cannot read " << path << Qt::endl;
        return v;
    }
    const QByteArray d = f.readAll();
    const uchar *p = reinterpret_cast<const uchar *>(d.constData());
    for (int i = 0; i + 16 <= d.size(); i += 16)
        v.push_back({ qFromBigEndian<quint64>(p + i), qFromBigEndian<quint16>(p + i + 8),
                      qFromBigEndian<quint16>(p + i + 10), qFromBigEndian<quint32>(p + i + 12) });
    return v;
}

bool writeBin(const QString &path, std::vector<Entry> &v)
{
    std::sort(v.begin(), v.end(), [](const Entry &a, const Entry &b) {
        return a.key != b.key ? a.key < b.key : a.weight > b.weight;
    });
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    for (const Entry &e : v)
        f.write(PolyglotBook::entry(e.key, e.move, e.weight, e.learn));
    if (!f.commit())
        return false;
    QSet<quint64> keys;
    for (const Entry &e : v)
        keys.insert(e.key);
    out() << path << ": " << keys.size() << " positions, " << v.size() << " entries, "
          << QFileInfo(path).size() / 1024 << " KB" << Qt::endl;
    return true;
}

int option(QStringList &args, const QString &name, int def)
{
    const int i = args.indexOf(name);
    if (i < 0 || i + 1 >= args.size())
        return def;
    const int v = args.at(i + 1).toInt();
    args.remove(i, 2);
    return v;
}

double optionF(QStringList &args, const QString &name, double def)
{
    const int i = args.indexOf(name);
    if (i < 0 || i + 1 >= args.size())
        return def;
    const double v = args.at(i + 1).toDouble();
    args.remove(i, 2);
    return v;
}

// --- ctg -------------------------------------------------------------------------

int cmdCtg(QStringList args)
{
    const int plies = option(args, QStringLiteral("--plies"), 30);
    const int minGames = option(args, QStringLiteral("--min-games"), 0);
    if (args.size() != 2)
        return 2;
    CtgBook book;
    QString error;
    if (!book.open(args[0], &error)) {
        out() << error << Qt::endl;
        return 1;
    }
    std::vector<Entry> entries;
    QSet<quint64> seen;
    std::deque<std::pair<Position, int>> todo;
    todo.emplace_back(Position::startPosition(), 0);
    while (!todo.empty()) {
        const Position pos = todo.front().first;
        const int ply = todo.front().second;
        todo.pop_front();
        const quint64 key = polyglotKey(pos);
        if (seen.contains(key))
            continue;
        seen.insert(key);
        for (const CtgMove &cm : book.moves(pos)) {
            const int w = cm.weight();
            if (w <= 0)
                continue;
            // few games: keep only moves the book author marked as main move or "!"
            if (cm.games() < minGames && !cm.after.mainMove && cm.nag != 1 && cm.nag != 3)
                continue;
            const quint32 games = quint32(qMin(cm.games(), 0xffff));
            const quint32 learn = cm.perMille() >= 0 ? games << 16 | quint32(cm.perMille()) : 0;
            entries.push_back({ key, encodeMove(pos, cm.move), quint16(w), learn });
            if (ply + 1 < plies && cm.found)
                todo.emplace_back(pos.after(cm.move), ply + 1);
        }
        if (seen.size() % 100000 == 0)
            out() << "  " << seen.size() << " positions..." << Qt::endl;
    }
    return writeBin(args[1], entries) ? 0 : 1;
}

// --- games -----------------------------------------------------------------------

// --popular: every move that was played often enough stays in the book (BookBuilder
// drops moves that scored clearly worse than the best one, which also removes main
// lines when a rare side line scored well). Weight: games * score^2; dropped: score
// below 25 % or less than 3 % of the games of the position.
int cmdPopular(const QStringList &files, const QString &target, int plies, int minGames)
{
    struct Stat { int games = 0; int points2 = 0; };
    QHash<quint64, QHash<quint16, Stat>> stats;
    int count = 0;
    const auto addGames = [&](const QString &text) {
        for (const Game &g : pgn::read(text)) {
            if (!(g.startPosition() == Position::startPosition()))
                continue;
            const Result r = g.result();
            if (r == Result::Unknown)
                continue;
            ++count;
            int ply = 0;
            for (Game::NodeId id : g.mainLine()) {
                if (ply++ >= plies)
                    break;
                const Position &pos = g.nodePosition(g.parent(id));
                const bool white = pos.sideToMove() == White;
                Stat &s = stats[polyglotKey(pos)][encodeMove(pos, g.nodeMove(id))];
                ++s.games;
                s.points2 += r == Result::Draw ? 1 : ((r == Result::WhiteWins) == white ? 2 : 0);
            }
        }
    };
    for (const QString &file : files) {
        QFile f(file);
        if (!f.open(QIODevice::ReadOnly)) {
            out() << "cannot read " << file << Qt::endl;
            return 1;
        }
        // in chunks of whole games, so that big files need little memory
        QByteArray chunk;
        while (!f.atEnd()) {
            const QByteArray line = f.readLine();
            if (line.startsWith("[Event ") && chunk.size() > (8 << 20)) {
                addGames(pgn::decode(chunk));
                chunk.clear();
            }
            chunk += line;
        }
        addGames(pgn::decode(chunk));
        out() << file << ": " << count << " games so far" << Qt::endl;
    }
    std::vector<Entry> v;
    for (auto it = stats.cbegin(); it != stats.cend(); ++it) {
        int total = 0;
        for (const Stat &s : it.value())
            total += s.games;
        for (auto m = it.value().cbegin(); m != it.value().cend(); ++m) {
            const Stat &s = m.value();
            const double score = s.points2 / (2.0 * s.games);
            if (s.games < minGames || score < 0.25 || s.games * 100 < total * 3)
                continue;
            const quint32 learn = quint32(qMin(s.games, 0xffff)) << 16 | quint32(std::lround(score * 1000));
            v.push_back({ it.key(), m.key(), quint16(qBound(1.0, s.games * score * score * 4, 65535.0)), learn });
        }
    }
    return writeBin(target, v) ? 0 : 1;
}

int cmdGames(QStringList args)
{
    const int plies = option(args, QStringLiteral("--plies"), 30);
    const int minGames = option(args, QStringLiteral("--min-games"), 3);
    const bool popular = args.removeAll(QStringLiteral("--popular")) > 0;
    if (args.size() < 2)
        return 2;
    if (popular)
        return cmdPopular(args.mid(1), args[0], plies, minGames);
    BookBuilder builder;
    builder.setMaxPly(plies);
    builder.setMinGames(minGames);
    for (int i = 1; i < args.size(); ++i) {
        QString file = args[i];
        QString error;
        if (file.endsWith(QLatin1String(".cbh"), Qt::CaseInsensitive)) {
            const QString pgn = file + QStringLiteral(".tmp.pgn");
            chessbase::ConvertResult r;
            if (!chessbase::convertToPgn(file, pgn, &r, &error)) {
                out() << error << Qt::endl;
                return 1;
            }
            file = pgn;
        }
        if (!builder.addPgnFile(file, &error)) {
            out() << error << Qt::endl;
            return 1;
        }
        out() << args[i] << ": " << builder.gameCount() << " games so far" << Qt::endl;
    }
    const QByteArray data = builder.polyglotData();
    QSaveFile f(args[0]);
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit())
        return 1;
    std::vector<Entry> v = readBin(args[0]);
    return writeBin(args[0], v) ? 0 : 1;
}

// --- repertoire --------------------------------------------------------------------

int cmdRepertoire(QStringList args)
{
    const int plies = option(args, QStringLiteral("--plies"), 40);
    if (args.size() < 2)
        return 2;
    // key -> move -> number of lines through it
    QHash<quint64, QHash<quint16, int>> lines;
    int games = 0;
    for (int i = 1; i < args.size(); ++i) {
        QVector<Game> list;
        QString error;
        if (!pgn::readFile(args[i], &list, &error)) {
            out() << error << Qt::endl;
            return 1;
        }
        for (const Game &g : list) {
            if (!(g.startPosition() == Position::startPosition()))
                continue;
            ++games;
            // leaves count once each; a node's count is the number of leaves below it
            std::function<int(Game::NodeId)> walk = [&](Game::NodeId n) -> int {
                const QVector<Game::NodeId> &kids = g.children(n);
                if (kids.isEmpty() || g.nodePly(n) >= plies)
                    return 1;
                int total = 0;
                for (Game::NodeId c : kids) {
                    const int below = walk(c);
                    const Position &pos = g.nodePosition(n);
                    lines[polyglotKey(pos)][encodeMove(pos, g.nodeMove(c))] += below;
                    total += below;
                }
                return total;
            };
            walk(Game::RootNode);
        }
    }
    std::vector<Entry> v;
    for (auto it = lines.cbegin(); it != lines.cend(); ++it)
        for (auto m = it.value().cbegin(); m != it.value().cend(); ++m)
            v.push_back({ it.key(), m.key(), quint16(qMin(m.value(), 65535)), 0 });
    out() << games << " games" << Qt::endl;
    return writeBin(args[0], v) ? 0 : 1;
}

// --- merge -------------------------------------------------------------------------

int cmdMerge(QStringList args)
{
    const double minShare = optionF(args, QStringLiteral("--min-share"), 0.0) / 100.0;
    const int maxPlies = option(args, QStringLiteral("--max-plies"), 0);
    if (args.size() < 2)
        return 2;
    struct Acc { double score = 0; quint32 learn = 0; int learnGames = -1; bool keep = false; };
    std::map<quint64, std::map<quint16, Acc>> merged;
    std::map<quint64, double> factorSum; // sum of factors of the books with the position
    for (int i = 1; i < args.size(); ++i) {
        QString path = args[i];
        double factor = 1.0;
        const bool keep = path.endsWith(QLatin1Char('!')); // never drop this book's moves
        if (keep)
            path.chop(1);
        const int eq = path.lastIndexOf(QLatin1Char('='));
        if (eq > 0) {
            factor = path.mid(eq + 1).toDouble();
            path = path.left(eq);
        }
        const std::vector<Entry> v = readBin(path);
        out() << path << ": " << v.size() << " entries, factor " << factor << Qt::endl;
        std::map<quint64, double> sums;
        for (const Entry &e : v)
            sums[e.key] += e.weight;
        for (const auto &s : sums)
            factorSum[s.first] += factor;
        for (const Entry &e : v) {
            const double sum = sums[e.key];
            if (sum <= 0)
                continue;
            Acc &a = merged[e.key][e.move];
            a.score += factor * e.weight / sum;
            a.keep = a.keep || keep;
            const int g = int(e.learn >> 16);
            if (e.learn && g > a.learnGames) {
                a.learnGames = g;
                a.learn = e.learn;
            }
        }
    }
    std::vector<Entry> result;
    for (const auto &pos : merged) {
        const double fs = factorSum[pos.first];
        for (const auto &m : pos.second) {
            const double share = m.second.score / fs; // share in this position, 0..1
            if (share < minShare && !m.second.keep)
                continue;
            result.push_back({ pos.first, m.first, quint16(qBound(1.0, std::round(share * 10000), 65535.0)),
                               m.second.learn });
        }
    }
    if (maxPlies > 0) {
        // keep only what can be reached from the start with book moves
        std::map<quint64, std::vector<quint16>> byKey;
        for (const Entry &e : result)
            byKey[e.key].push_back(e.move);
        QSet<quint64> reached;
        std::deque<std::pair<Position, int>> todo;
        todo.emplace_back(Position::startPosition(), 0);
        PolyglotBook dummy;
        while (!todo.empty()) {
            const Position pos = todo.front().first;
            const int ply = todo.front().second;
            todo.pop_front();
            const quint64 key = polyglotKey(pos);
            if (reached.contains(key))
                continue;
            reached.insert(key);
            if (ply >= maxPlies)
                continue;
            const auto it = byKey.find(key);
            if (it == byKey.end())
                continue;
            for (const Move &m : pos.legalMoves())
                if (std::find(it->second.begin(), it->second.end(), encodeMove(pos, m)) != it->second.end())
                    todo.emplace_back(pos.after(m), ply + 1);
        }
        std::vector<Entry> kept;
        for (const Entry &e : result)
            if (reached.contains(e.key))
                kept.push_back(e);
        out() << "reachable: " << kept.size() << " of " << result.size() << " entries" << Qt::endl;
        result.swap(kept);
    }
    return writeBin(args[0], result) ? 0 : 1;
}

// --- info / coverage -------------------------------------------------------------

int cmdInfo(QStringList args)
{
    if (args.size() != 1)
        return 2;
    PolyglotBook book;
    QString error;
    if (!book.open(args[0], &error)) {
        out() << error << Qt::endl;
        return 1;
    }
    std::vector<Entry> v = readBin(args[0]);
    QSet<quint64> keys;
    for (const Entry &e : v)
        keys.insert(e.key);
    out() << args[0] << ": " << keys.size() << " positions, " << v.size() << " entries" << Qt::endl;
    Position pos = Position::startPosition();
    for (const BookMove &b : book.moves(pos))
        out() << "  " << toUci(b.move) << " " << b.weight << Qt::endl;
    return 0;
}

int cmdCoverage(QStringList args)
{
    const int maxGames = option(args, QStringLiteral("--max-games"), 20000);
    if (args.size() < 2)
        return 2;
    QVector<PolyglotBook> books(args.size() - 1);
    QString error;
    for (int i = 0; i + 1 < args.size(); ++i)
        if (!books[i].open(args[i], &error)) {
            out() << args[i] << ": " << error << Qt::endl;
            return 1;
        }
    const QString gamesFile = args.last();
    QVector<Game> games;
    if (gamesFile.endsWith(QLatin1String(".cbh"), Qt::CaseInsensitive)) {
        chessbase::Database db;
        if (!db.open(gamesFile, &error)) {
            out() << error << Qt::endl;
            return 1;
        }
        // spread over the whole database
        const int step = qMax(1, db.count() / maxGames);
        for (int id = 1; id <= db.count() && games.size() < maxGames; id += step) {
            Game g;
            if (db.readGame(id, &g) == chessbase::Database::Status::Ok && g.startPosition() == Position::startPosition())
                games.append(g);
        }
    } else if (!pgn::readFile(gamesFile, &games, &error)) {
        out() << error << Qt::endl;
        return 1;
    }
    if (games.size() > maxGames)
        games.resize(maxGames);
    out() << games.size() << " games from " << gamesFile << Qt::endl;
    for (int b = 0; b < books.size(); ++b) {
        qint64 plies = 0;
        int atLeast[4] = {}; // games with >= 8, 12, 16, 20 plies in the book
        for (const Game &g : games) {
            Game copy = g;
            const QVector<Game::NodeId> line = copy.mainLine();
            int n = 0;
            Position pos = copy.startPosition();
            for (Game::NodeId id : line) {
                const Move m = copy.nodeMove(id);
                bool found = false;
                for (const BookMove &bm : books[b].moves(pos))
                    if (bm.move == m) {
                        found = true;
                        break;
                    }
                if (!found)
                    break;
                ++n;
                pos = copy.nodePosition(id);
            }
            plies += n;
            for (int k = 0; k < 4; ++k)
                if (n >= 8 + 4 * k)
                    ++atLeast[k];
        }
        const double g = qMax(1, int(games.size()));
        out() << QFileInfo(args[b]).fileName() << ": " << QString::number(plies / g, 'f', 1)
              << " plies in book on average; >=8: " << QString::number(100.0 * atLeast[0] / g, 'f', 0)
              << " %, >=12: " << QString::number(100.0 * atLeast[1] / g, 'f', 0)
              << " %, >=16: " << QString::number(100.0 * atLeast[2] / g, 'f', 0)
              << " %, >=20: " << QString::number(100.0 * atLeast[3] / g, 'f', 0) << " %" << Qt::endl;
    }
    return 0;
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QStringList args = app.arguments().mid(1);
    const QString cmd = args.isEmpty() ? QString() : args.takeFirst();
    int rc = 2;
    if (cmd == QLatin1String("ctg"))
        rc = cmdCtg(args);
    else if (cmd == QLatin1String("games"))
        rc = cmdGames(args);
    else if (cmd == QLatin1String("repertoire"))
        rc = cmdRepertoire(args);
    else if (cmd == QLatin1String("merge"))
        rc = cmdMerge(args);
    else if (cmd == QLatin1String("info"))
        rc = cmdInfo(args);
    else if (cmd == QLatin1String("coverage"))
        rc = cmdCoverage(args);
    if (rc == 2)
        out() << "usage: see the comment at the top of tools/booktool/main.cpp" << Qt::endl;
    return rc;
}
