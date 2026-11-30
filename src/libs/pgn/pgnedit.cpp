// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - editing PGN databases.
#include "pgnedit.h"

#include "pgn.h"

#include <chesscore/notation.h>

#include <QFile>
#include <QSaveFile>

#include <algorithm>

namespace mbc::pgn {

namespace {

// Reads games of the index one after another with one open file.
class GameReader
{
public:
    explicit GameReader(const PgnIndex &index) : m_index(index)
    {
        if (!index.fileName().isEmpty()) {
            m_file.setFileName(index.fileName());
            m_open = m_file.open(QIODevice::ReadOnly);
        }
    }
    QByteArray raw(int i)
    {
        const GameInfo &g = m_index.info(i);
        if (m_index.fileName().isEmpty())
            return m_index.rawText().mid(g.offset, g.length);
        if (!m_open || !m_file.seek(g.offset))
            return QByteArray();
        return m_file.read(g.length);
    }
    bool game(int i, Game *out)
    {
        const QVector<Game> games = read(decode(raw(i)));
        if (games.isEmpty())
            return false;
        *out = games.first();
        return true;
    }

private:
    const PgnIndex &m_index;
    QFile m_file;
    bool m_open = false;
};

QString norm(const QString &s) { return s.simplified().toLower(); }


} // namespace

QString positionKey(const Position &position)
{
    const QStringList f = position.toFen().split(QLatin1Char(' '));
    return f.size() >= 2 ? f.at(0) + QLatin1Char(' ') + f.at(1) : position.toFen();
}

bool rewriteDatabase(const PgnIndex &index, const QSet<int> &remove, const QHash<int, Game> &replace,
                     QString *error)
{
    const QString fileName = index.fileName();
    auto fail = [error](const QString &e) {
        if (error)
            *error = e;
        return false;
    };
    if (fileName.isEmpty())
        return fail(QStringLiteral("no file"));
    QFile in(fileName);
    if (!in.open(QIODevice::ReadOnly))
        return fail(in.errorString());
    const QByteArray all = in.readAll();
    in.close();

    QByteArray out;
    out.reserve(all.size());
    if (index.size() > 0)
        out += all.left(index.info(0).offset); // text before the first game
    for (int i = 0; i < index.size(); ++i) {
        if (remove.contains(i))
            continue;
        const GameInfo &g = index.info(i);
        if (replace.contains(i)) {
            out += write(replace.value(i)).toUtf8();
            if (!out.endsWith("\n\n"))
                out += out.endsWith('\n') ? "\n" : "\n\n";
            continue;
        }
        QByteArray bytes = all.mid(g.offset, g.length);
        if (!bytes.endsWith('\n'))
            bytes += "\n\n"; // the last game of the file without a line end
        out += bytes;
    }

    // keep the old file as backup
    const QString backup = fileName + QStringLiteral(".bak");
    QFile::remove(backup);
    if (!QFile::copy(fileName, backup))
        return fail(QStringLiteral("could not write the backup %1").arg(backup));
    QSaveFile save(fileName);
    if (!save.open(QIODevice::WriteOnly))
        return fail(save.errorString());
    save.write(out);
    if (!save.commit())
        return fail(save.errorString());
    return true;
}

QVector<QVector<int>> findDuplicates(const PgnIndex &index, const EditProgress &progress, bool *cancelled)
{
    if (cancelled)
        *cancelled = false;
    // 1. candidates by tags and length, 2. same moves
    QHash<QString, QVector<int>> byTags;
    for (int i = 0; i < index.size(); ++i) {
        const GameInfo &g = index.info(i);
        const QString key = norm(g.white) + QLatin1Char('|') + norm(g.black) + QLatin1Char('|') + g.date.trimmed()
                            + QLatin1Char('|') + g.result.trimmed() + QLatin1Char('|') + QString::number(g.plies);
        byTags[key].append(i);
    }
    qint64 total = 0;
    for (const QVector<int> &c : std::as_const(byTags))
        if (c.size() > 1)
            total += c.size();
    GameReader reader(index);
    QVector<QVector<int>> groups;
    qint64 done = 0;
    for (const QVector<int> &candidates : std::as_const(byTags)) {
        if (candidates.size() < 2)
            continue;
        QHash<QString, QVector<int>> byMoves;
        for (int i : candidates) {
            Game game;
            const QString moves = reader.game(i, &game)
                                      ? game.startPosition().toFen() + QLatin1Char('|') + [&] {
                                            QStringList m;
                                            for (Game::NodeId id : game.mainLine())
                                                m << toUci(game.nodeMove(id));
                                            return m.join(QLatin1Char(' '));
                                        }()
                                      : QStringLiteral("?%1").arg(i);
            byMoves[moves].append(i);
            if (progress && !progress(++done, total)) {
                if (cancelled)
                    *cancelled = true;
                return {};
            }
        }
        for (QVector<int> g : std::as_const(byMoves))
            if (g.size() > 1) {
                std::sort(g.begin(), g.end());
                groups.append(g);
            }
    }
    std::sort(groups.begin(), groups.end(), [](const QVector<int> &a, const QVector<int> &b) {
        return a.first() < b.first();
    });
    return groups;
}

namespace {

// Pawns on their start squares: they can only leave them. A position that needs a pawn
// there can no longer come once it has left.
Bitboard homePawns(const Position &p)
{
    return (p.pieces(White, Pawn) & 0x000000000000FF00ULL) | (p.pieces(Black, Pawn) & 0x00FF000000000000ULL);
}

// Plays the main line of one game's PGN text (tags, then movetext) and reports whether
// it reaches the position. Comments, variations, NAGs and move numbers are skipped;
// no Game is built, and the scan stops as soon as the position cannot come any more.
bool mainLineReaches(const QByteArray &text, const QString &key, int pieces, Bitboard home)
{
    Position pos = Position::startPosition();
    int i = 0;
    const int n = text.size();
    // tags: only FEN matters
    while (i < n) {
        while (i < n && (text[i] == ' ' || text[i] == '\t' || text[i] == '\r' || text[i] == '\n'))
            ++i;
        if (i >= n || text[i] != '[')
            break;
        const int end = text.indexOf('\n', i);
        const QByteArray line = text.mid(i, end < 0 ? -1 : end - i);
        if (line.startsWith("[FEN ")) {
            const int a = line.indexOf('"'), b = line.lastIndexOf('"');
            if (a >= 0 && b > a && !pos.setFromFen(QString::fromLatin1(line.mid(a + 1, b - a - 1))))
                return false;
        }
        i = end < 0 ? n : end + 1;
    }
    auto possible = [&](const Position &p) {
        int count = 0;
        for (int sq = 0; sq < 64; ++sq)
            count += p.pieceAt(sq) != NoPiece;
        return count >= pieces && (homePawns(p) & home) == home;
    };
    if (!possible(pos))
        return false;
    if (positionKey(pos) == key)
        return true;
    int depth = 0; // variation depth
    while (i < n) {
        const char c = text[i];
        if (c == '{') {
            const int end = text.indexOf('}', i);
            i = end < 0 ? n : end + 1;
            continue;
        }
        if (c == ';') {
            const int end = text.indexOf('\n', i);
            i = end < 0 ? n : end + 1;
            continue;
        }
        if (c == '(') { ++depth; ++i; continue; }
        if (c == ')') { --depth; ++i; continue; }
        if (c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == '.') { ++i; continue; }
        int j = i;
        while (j < n && !QByteArray(" \n\r\t{}();").contains(text[j]))
            ++j;
        const QByteArray token = text.mid(i, j - i);
        i = j;
        if (depth > 0 || token.isEmpty())
            continue;
        const char f = token[0];
        if (f == '$' || (f >= '0' && f <= '9' && !token.startsWith("0-0")) || f == '*')
            continue; // NAG, move number, result
        if (token.startsWith('[')) // a tag line of the next game
            break;
        QByteArray san = token;
        const int dot = san.lastIndexOf('.'); // "12.e4"
        if (dot >= 0)
            san = san.mid(dot + 1);
        if (san.isEmpty())
            continue;
        const Move m = parseSan(pos, QString::fromLatin1(san));
        if (m.isNull())
            return false;
        pos.makeMove(m);
        if (!possible(pos))
            return false;
        if (positionKey(pos) == key)
            return true;
    }
    return false;
}

} // namespace

QVector<int> searchPosition(const PgnIndex &index, const Position &position, const EditProgress &progress,
                            bool *cancelled)
{
    if (cancelled)
        *cancelled = false;
    const QString key = positionKey(position);
    int pieces = 0;
    for (int sq = 0; sq < 64; ++sq)
        pieces += position.pieceAt(sq) != NoPiece;
    const Bitboard home = homePawns(position);
    GameReader reader(index);
    QVector<int> found;
    for (int i = 0; i < index.size(); ++i) {
        if (progress && (i % 256) == 0 && !progress(i, index.size())) {
            if (cancelled)
                *cancelled = true;
            return {};
        }
        if (mainLineReaches(reader.raw(i), key, pieces, home))
            found.append(i);
    }
    if (progress)
        progress(index.size(), index.size());
    return found;
}

} // namespace mbc::pgn
