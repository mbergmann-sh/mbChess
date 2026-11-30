// SPDX-License-Identifier: GPL-3.0-or-later
#include "chessbase.h"

#include "pgn.h"

#include <chesscore/notation.h>

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSaveFile>
#include <QSet>
#include <QVector>

#include <algorithm>
#include <array>
#include <vector>

namespace mbc::chessbase {

namespace {

#include "cbhtables.inc"

constexpr int kRecord = 46;

quint32 be16(const uchar *p) { return quint32(p[0]) << 8 | p[1]; }
quint32 be24(const uchar *p) { return quint32(p[0]) << 16 | quint32(p[1]) << 8 | p[2]; }
quint32 be32(const uchar *p) { return quint32(p[0]) << 24 | quint32(p[1]) << 16 | quint32(p[2]) << 8 | p[3]; }
qint32 le32(const uchar *p) { return qint32(quint32(p[0]) | quint32(p[1]) << 8 | quint32(p[2]) << 16 | quint32(p[3]) << 24); }

// Windows-1252 for 0x80..0x9f, Latin-1 above.
const ushort kCp1252High[32] = {
    0x20ac, 0x0081, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008d,
    0x017d, 0x008f, 0x0090, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a,
    0x0153, 0x009d, 0x017e, 0x0178,
};

bool validUtf8(const uchar *p, int n)
{
    int i = 0;
    while (i < n) {
        const uchar c = p[i];
        int extra = c < 0x80 ? 0 : (c & 0xe0) == 0xc0 ? 1 : (c & 0xf0) == 0xe0 ? 2 : (c & 0xf8) == 0xf0 ? 3 : -1;
        if (extra < 0 || (extra == 1 && c < 0xc2) || i + extra >= n + (extra == 0 ? 1 : 0))
            return false;
        for (int k = 1; k <= extra; ++k)
            if ((p[i + k] & 0xc0) != 0x80)
                return false;
        i += extra + 1;
    }
    return true;
}

// Texts of the classic format: single byte (Windows-1252), but ChessBase also writes
// UTF-8 into them. Up to the first zero byte.
QString decodeText(const uchar *p, int n)
{
    int end = 0;
    while (end < n && p[end] != 0)
        ++end;
    bool ascii = true;
    for (int i = 0; i < end && ascii; ++i)
        ascii = p[i] < 0x80;
    if (ascii)
        return QString::fromLatin1(reinterpret_cast<const char *>(p), end);
    if (validUtf8(p, end))
        return QString::fromUtf8(reinterpret_cast<const char *>(p), end);
    QString s;
    s.reserve(end);
    for (int i = 0; i < end; ++i)
        s += p[i] >= 0x80 && p[i] < 0xa0 ? QChar(kCp1252High[p[i] - 0x80]) : QChar(ushort(p[i]));
    return s;
}

// A file mapped into memory (the files can be large), or read if mapping fails.
struct MappedFile
{
    QFile file;
    QByteArray copy;
    const uchar *data = nullptr;
    qint64 size = 0;

    bool open(const QString &path)
    {
        file.setFileName(path);
        if (!file.open(QIODevice::ReadOnly))
            return false;
        size = file.size();
        if (size == 0)
            return true;
        data = file.map(0, size);
        if (!data) {
            copy = file.readAll();
            data = reinterpret_cast<const uchar *>(copy.constData());
            size = copy.size();
        }
        return true;
    }
    bool has(qint64 at, qint64 n) const { return at >= 0 && n >= 0 && at + n <= size; }
};

// The entity files (.cbp players, .cbt tournaments, .cbc annotators, .cbs sources):
// a 28-byte header (+4 extra bytes in newer files), then fixed-size records.
struct EntityFile
{
    MappedFile f;
    qint64 header = 0;
    qint64 record = 0;
    qint64 count = 0;

    bool open(const QString &path)
    {
        if (!f.open(path) || f.size < 28 || le32(f.data + 8) != 1234567890)
            return false;
        const int dataSize = le32(f.data + 12);
        const int extra = le32(f.data + 24);
        if (dataSize <= 0 || dataSize > 65536 || (extra != 0 && extra != 4))
            return false;
        header = 28 + extra;
        record = 9 + dataSize;
        count = (f.size - header) / record;
        return true;
    }
    // The data of record `id`, or null (deleted, missing).
    const uchar *data(quint32 id, int need) const
    {
        if (qint64(id) >= count || record - 9 < need)
            return nullptr;
        const uchar *r = f.data + header + qint64(id) * record;
        if (le32(r) == -999)
            return nullptr;
        return r + 9;
    }
};

// ---------------------------------------------------------------------------------------
// Moves

// cb squares count file by file: a1 = 0, a2 = 1, ..., h8 = 63.
int cbToSquare(int cb) { return makeSquare(cb / 8, cb % 8); }
int squareToCb(int sq) { return fileOf(sq) * 8 + rankOf(sq); }

// The piece lists of the compact move encoding: pieces of a kind are numbered in the
// order a scan a1, a2, ..., h8 finds them in the start position; a captured piece makes
// the ones after it move up, a pawn keeps its number all game.
struct Pieces
{
    struct Kind
    {
        std::array<int, 10> sq {};
        int len = 0;
        int find(int s) const
        {
            for (int i = 0; i < len; ++i)
                if (sq[std::size_t(i)] == s)
                    return i;
            return -1;
        }
        bool push(int s)
        {
            if (len >= 10)
                return false;
            sq[std::size_t(len++)] = s;
            return true;
        }
        bool remove(int s)
        {
            const int i = find(s);
            if (i < 0)
                return false;
            std::copy(sq.begin() + i + 1, sq.begin() + len, sq.begin() + i);
            --len;
            return true;
        }
        bool relocate(int from, int to)
        {
            const int i = find(from);
            if (i < 0)
                return false;
            sq[std::size_t(i)] = to;
            return true;
        }
    };
    Kind kinds[2][4];   // [color][queen, rook, bishop, knight]
    int pawns[2][8];    // cb square, -1 = gone

    static int kindIndex(PieceType t)
    {
        switch (t) {
        case Queen: return 0;
        case Rook: return 1;
        case Bishop: return 2;
        case Knight: return 3;
        default: return -1;
        }
    }

    bool scan(const Position &pos)
    {
        for (auto &c : pawns)
            std::fill(std::begin(c), std::end(c), -1);
        int next[2] = { 0, 0 };
        for (int cb = 0; cb < 64; ++cb) {
            const Piece p = pos.pieceAt(cbToSquare(cb));
            if (p == NoPiece)
                continue;
            const int side = int(colorOf(p));
            if (typeOf(p) == Pawn) {
                if (next[side] >= 8)
                    return false;
                pawns[side][next[side]++] = cb;
            } else if (kindIndex(typeOf(p)) >= 0 && !kinds[side][kindIndex(typeOf(p))].push(cb)) {
                return false;
            }
        }
        return true;
    }

    bool update(const Position &before, Move m)
    {
        const int me = int(before.sideToMove()), them = 1 - me;
        const int from = squareToCb(m.from()), to = squareToCb(m.to());
        const Piece moving = before.pieceAt(m.from());
        if (m.isCastling()) {
            const int rank = rankOf(m.from());
            const bool kingSide = m.flag() == Move::CastleKingSide;
            return kinds[me][1].relocate(squareToCb(makeSquare(kingSide ? 7 : 0, rank)),
                                         squareToCb(makeSquare(kingSide ? 5 : 3, rank)));
        }
        const Piece target = before.pieceAt(m.to());
        int takenAt = -1;
        PieceType takenType = NoPieceType;
        if (target != NoPiece && colorOf(target) != before.sideToMove()) {
            takenAt = to;
            takenType = typeOf(target);
        } else if (m.isEnPassant()) {
            takenAt = squareToCb(makeSquare(fileOf(m.to()), rankOf(m.from())));
            takenType = Pawn;
        }
        if (takenAt >= 0) {
            if (takenType == Pawn) {
                for (int &s : pawns[them])
                    if (s == takenAt)
                        s = -1;
            } else if (kindIndex(takenType) >= 0) {
                kinds[them][kindIndex(takenType)].remove(takenAt);
            }
        }
        if (typeOf(moving) == Pawn) {
            for (int &s : pawns[me]) {
                if (s != from)
                    continue;
                if (m.isPromotion()) {
                    s = -1;
                    return kindIndex(m.promotion()) >= 0 && kinds[me][kindIndex(m.promotion())].push(to);
                }
                s = to;
                return true;
            }
            return false;
        }
        const int k = kindIndex(typeOf(moving));
        return k < 0 || kinds[me][k].relocate(from, to);
    }
};

// One annotation item of a .cba record.
struct Item
{
    int position;   // stored move index, -1 = the game
    int type;
    const uchar *data;
    int size;
};

class Walker
{
public:
    Walker(Game *game, const uchar *table, bool pre)
        : m_game(game), m_table(table), m_pre(pre)
    {}

    bool setStart(QString *error)
    {
        if (!m_pieces.scan(m_game->startPosition())) {
            *error = QStringLiteral("too many pieces in the start position");
            return false;
        }
        return true;
    }

    // Compact encoding (modes 0, 4, 10): one byte per move, 235 + two bytes for others.
    bool compact(const uchar *s, int n, QString *error)
    {
        int i = 0;
        while (i < n) {
            const int v = translate(s[i++]);
            if (v == 236)
                continue;
            if (m_ended)
                break; // left-overs after the end of the game
            if (v == 254) {
                if (!startVariation(error))
                    return false;
            } else if (v == 255) {
                endLine();
            } else if (v == 235) {
                if (i + 2 > n)
                    return fail(error, QStringLiteral("a two-byte move runs past the record"));
                const int word = translate(s[i]) << 8 | translate(s[i + 1]);
                i += 2;
                if (!play(bySquares(word), error))
                    return false;
            } else if (v >= 237) {
                return fail(error, QStringLiteral("code %1 is not used").arg(v));
            } else {
                if (!play(byCode(v), error))
                    return false;
            }
        }
        if (!m_ended && n > 0)
            return fail(error, QStringLiteral("the game does not end"));
        return true;
    }

    // Simple encoding (mode 5): two bytes per move, flags for variations.
    bool simple(const uchar *s, int n, QString *error)
    {
        for (int i = 0; i + 1 < n && !m_ended; i += 2) {
            const int word = translate(s[i]) << 8 | translate(s[i + 1]);
            if ((word & 0x8000) && !startVariation(error))
                return false;
            if (!play(bySquares(word & 0x3fff), error))
                return false;
            if (word & 0x4000)
                endLine();
        }
        return true;
    }

    // The node of each move in stored order (annotations refer to it).
    const std::vector<Game::NodeId> &storedNodes() const { return m_stored; }

private:
    struct Saved
    {
        Game::NodeId node;
        Pieces pieces;
    };

    int translate(uchar b) const
    {
        const uchar n = uchar(m_stored.size());
        return m_pre ? m_table[uchar(b - n)] : uchar(m_table[b] - n);
    }

    bool fail(QString *error, const QString &text) const
    {
        *error = QStringLiteral("move %1: %2").arg(m_stored.size() + 1).arg(text);
        return false;
    }

    bool startVariation(QString *error)
    {
        if (m_branchNext)
            return fail(error, QStringLiteral("two variation starts in a row"));
        if (m_stack.size() > 1000)
            return fail(error, QStringLiteral("variations nested too deep"));
        m_branchNext = true;
        return true;
    }

    void endLine()
    {
        if (m_stack.empty()) {
            m_ended = true;
            return;
        }
        m_game->goToNode(m_stack.back().node);
        m_pieces = m_stack.back().pieces;
        m_stack.pop_back();
        m_branchNext = false;
    }

    struct Wanted
    {
        int from = -1, to = -1;           // squares
        PieceType promotion = NoPieceType;
        int castle = 0;                   // 1 = O-O, 2 = O-O-O
        bool null = false;
        QString problem;
    };

    Wanted step(int fromCb, int dFile, int dRank) const
    {
        Wanted w;
        const int file = ((fromCb / 8) + dFile) & 7, rank = ((fromCb % 8) + dRank) & 7;
        w.from = cbToSquare(fromCb);
        w.to = makeSquare(file, rank);
        return w;
    }

    Wanted byCode(int code) const
    {
        static const int king[8][2] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 1, -1 }, { 0, -1 }, { -1, -1 }, { -1, 0 }, { -1, 1 } };
        static const int knight[8][2] = { { 2, 1 }, { 1, 2 }, { -1, 2 }, { -2, 1 }, { -2, -1 }, { -1, -2 }, { 1, -2 }, { 2, -1 } };
        static const int queen[4][2] = { { 0, 1 }, { 1, 0 }, { 1, 1 }, { 1, -1 } };
        static const int rook[2][2] = { { 0, 1 }, { 1, 0 } };
        static const int bishop[2][2] = { { 1, 1 }, { 1, -1 } };
        const Position &pos = m_game->position();
        const Color us = pos.sideToMove();
        Wanted bad;
        if (code == 0) {
            bad.null = true;
            return bad;
        }
        if (code >= 1 && code <= 8) {
            const int k = pos.kingSquare(us);
            if (k == NoSquare) {
                bad.problem = QStringLiteral("no king");
                return bad;
            }
            return step(squareToCb(k), king[code - 1][0], king[code - 1][1]);
        }
        if (code == 9 || code == 10) {
            Wanted w;
            w.castle = code == 9 ? 1 : 2;
            return w;
        }
        int kind = -1, index = 0, df = 0, dr = 0;
        auto line = [&](int k, const int (*dirs)[2]) {
            const int s = k % 7 + 1;
            df = dirs[k / 7][0] * s;
            dr = dirs[k / 7][1] * s;
        };
        if (code <= 38) { kind = 0; index = 0; line(code - 11, queen); }
        else if (code <= 52) { kind = 1; index = 0; line(code - 39, rook); }
        else if (code <= 66) { kind = 1; index = 1; line(code - 53, rook); }
        else if (code <= 80) { kind = 2; index = 0; line(code - 67, bishop); }
        else if (code <= 94) { kind = 2; index = 1; line(code - 81, bishop); }
        else if (code <= 102) { kind = 3; index = 0; df = knight[code - 95][0]; dr = knight[code - 95][1]; }
        else if (code <= 110) { kind = 3; index = 1; df = knight[code - 103][0]; dr = knight[code - 103][1]; }
        else if (code <= 142) {
            const int pawn = (code - 111) / 4, how = (code - 111) % 4;
            const int f = us == White ? 1 : -1;
            static const int moves[4][2] = { { 0, 1 }, { 0, 2 }, { 1, 1 }, { -1, 1 } };
            const int from = m_pieces.pawns[int(us)][pawn];
            if (from < 0) {
                bad.problem = QStringLiteral("no pawn number %1").arg(pawn + 1);
                return bad;
            }
            return step(from, moves[how][0] * f, moves[how][1] * f);
        }
        else if (code <= 170) { kind = 0; index = 1; line(code - 143, queen); }
        else if (code <= 198) { kind = 0; index = 2; line(code - 171, queen); }
        else if (code <= 212) { kind = 1; index = 2; line(code - 199, rook); }
        else if (code <= 226) { kind = 2; index = 2; line(code - 213, bishop); }
        else if (code <= 234) { kind = 3; index = 2; df = knight[code - 227][0]; dr = knight[code - 227][1]; }
        else {
            bad.problem = QStringLiteral("code %1 is not a move").arg(code);
            return bad;
        }
        const Pieces::Kind &k = m_pieces.kinds[int(us)][kind];
        if (index >= k.len) {
            static const char *names[] = { "queen", "rook", "bishop", "knight" };
            bad.problem = QStringLiteral("no %1 number %2").arg(QLatin1String(names[kind])).arg(index + 1);
            return bad;
        }
        return step(k.sq[std::size_t(index)], df, dr);
    }

    Wanted bySquares(int v) const
    {
        Wanted w;
        const int from = v & 63, to = (v >> 6) & 63;
        if (from == to) {
            if ((v & 0x0fff) == 0)
                w.null = true;
            else
                w.problem = QStringLiteral("a move from a square to itself");
            return w;
        }
        w.from = cbToSquare(from);
        w.to = cbToSquare(to);
        const Position &pos = m_game->position();
        const Piece p = pos.pieceAt(w.from);
        if (typeOf(p) == Pawn && (rankOf(w.to) == 0 || rankOf(w.to) == 7)) {
            static const PieceType promo[4] = { Queen, Rook, Bishop, Knight };
            w.promotion = promo[(v >> 12) & 3];
        }
        return w;
    }

    bool play(const Wanted &w, QString *error)
    {
        if (!w.problem.isEmpty())
            return fail(error, w.problem);
        if (w.null)
            return fail(error, QStringLiteral("null moves are not supported"));
        const Position &pos = m_game->position();
        // The move with the flags the move generator gives it; addMove() checks that it is
        // legal (one move generation per move instead of two).
        Move found;
        const Color us = pos.sideToMove();
        if (w.castle) {
            const int king = pos.kingSquare(us);
            if (king == NoSquare)
                return fail(error, QStringLiteral("castling without a king"));
            found = Move(king, makeSquare(w.castle == 1 ? 6 : 2, rankOf(king)), NoPieceType,
                         w.castle == 1 ? Move::CastleKingSide : Move::CastleQueenSide);
        } else {
            const PieceType type = typeOf(pos.pieceAt(w.from));
            const int df = fileOf(w.to) - fileOf(w.from), dr = rankOf(w.to) - rankOf(w.from);
            if (type == King && dr == 0 && (df == 2 || df == -2))
                found = Move(w.from, w.to, NoPieceType, df > 0 ? Move::CastleKingSide : Move::CastleQueenSide);
            else if (type == Pawn && df != 0 && pos.pieceAt(w.to) == NoPiece)
                found = Move(w.from, w.to, NoPieceType, Move::EnPassant);
            else if (type == Pawn && (dr == 2 || dr == -2))
                found = Move(w.from, w.to, NoPieceType, Move::DoublePush);
            else if (type == Pawn && (rankOf(w.to) == 0 || rankOf(w.to) == 7))
                found = Move(w.from, w.to, w.promotion == NoPieceType ? Queen : w.promotion);
            else
                found = Move(w.from, w.to);
        }
        const Game::NodeId before = m_game->currentNode();
        const Position posBefore = pos;
        const Pieces piecesBefore = m_pieces;
        if (!m_game->addMove(found)) {
            if (found.isCastling())
                return fail(error, QStringLiteral("castling is not possible"));
            return fail(error, QStringLiteral("illegal move %1-%2").arg(squareName(found.from()), squareName(found.to())));
        }
        if (!m_pieces.update(posBefore, found))
            return fail(error, QStringLiteral("piece lists out of step"));
        m_stored.push_back(m_game->currentNode());
        if (m_branchNext) {
            m_stack.push_back({ before, piecesBefore });
            m_branchNext = false;
        }
        return true;
    }

    Game *m_game;
    const uchar *m_table;
    bool m_pre;
    Pieces m_pieces;
    std::vector<Saved> m_stack;
    std::vector<Game::NodeId> m_stored;
    bool m_branchNext = false;
    bool m_ended = false;
};

// The 28-byte start position of a set-up game.
bool decodeStart(const uchar *s, Position *pos, QString *error)
{
    Position p;
    int bit = 0;
    const uchar *board = s + 4;
    auto next = [&]() { const int b = (board[bit / 8] >> (7 - bit % 8)) & 1; ++bit; return b; };
    for (int cb = 0; cb < 64; ++cb) {
        if (bit >= 24 * 8) {
            *error = QStringLiteral("start position: board runs past its 24 bytes");
            return false;
        }
        if (next() == 0)
            continue;
        if (bit + 4 > 24 * 8) {
            *error = QStringLiteral("start position: board runs past its 24 bytes");
            return false;
        }
        const Color color = next() ? Black : White;
        const int code = next() << 2 | next() << 1 | next();
        static const PieceType types[8] = { NoPieceType, King, Queen, Knight, Bishop, Rook, Pawn, NoPieceType };
        if (types[code] == NoPieceType) {
            *error = QStringLiteral("start position: piece code %1").arg(code);
            return false;
        }
        p.setPiece(cbToSquare(cb), makePiece(color, types[code]));
    }
    p.setSideToMove((s[1] & 0x10) ? Black : White);
    int castling = NoCastling;
    if (s[2] & 1) castling |= WhiteQueenSide;
    if (s[2] & 2) castling |= WhiteKingSide;
    if (s[2] & 4) castling |= BlackQueenSide;
    if (s[2] & 8) castling |= BlackKingSide;
    p.setCastlingRights(castling);
    const int ep = s[1] & 0x0f;
    if (ep >= 1 && ep <= 8)
        p.setEnPassantSquare(makeSquare(ep - 1, p.sideToMove() == White ? 5 : 2));
    p.setMoveCounters(0, qMax(1, int(s[3])));
    QString why;
    if (!p.isValid(&why)) {
        *error = QStringLiteral("start position: %1").arg(why);
        return false;
    }
    *pos = p;
    return true;
}

QString squareText(int n) // annotation squares: 1 = a1, 2 = a2, ..., 9 = b1
{
    if (n < 1 || n > 64)
        return QString();
    return QString(QChar(char('a' + (n - 1) / 8))) + QChar(char('1' + (n - 1) % 8));
}

QChar colourLetter(int c)
{
    switch (c) {
    case 2: return QLatin1Char('G');
    case 3: return QLatin1Char('Y');
    case 4: return QLatin1Char('R');
    case 7: return QLatin1Char('B');
    case 8: return QLatin1Char('C');
    case 9: return QLatin1Char('O');
    default: return QChar();
    }
}

int languageRank(int nation, bool german)
{
    // 53 German, 42 English, 0 any language
    if (nation == (german ? 53 : 42))
        return 0;
    if (nation == 0)
        return 1;
    if (nation == (german ? 42 : 53))
        return 2;
    return 3;
}

} // namespace

// ---------------------------------------------------------------------------------------

struct Database::Data
{
    MappedFile cbh, cbg, cba;
    bool hasCba = false;
    EntityFile players, tournaments, annotators, sources;
    int count = 0;
    bool german = true;
};

Database::Database() = default;
Database::~Database() = default;

bool Database::open(const QString &path, QString *error)
{
    close();
    auto fail = [error](const QString &text) {
        if (error)
            *error = text;
        return false;
    };
    const QFileInfo info(path);
    const QString base = info.absolutePath() + QLatin1Char('/') + info.completeBaseName();
    auto file = [&](const char *ext) {
        for (const QString &e : { QString::fromLatin1(ext), QString::fromLatin1(ext).toUpper() })
            if (QFileInfo::exists(base + QLatin1Char('.') + e))
                return base + QLatin1Char('.') + e;
        return base + QLatin1Char('.') + QLatin1String(ext);
    };
    auto data = std::make_unique<Data>();
    if (!data->cbh.open(path))
        return fail(data->cbh.file.errorString());
    if (data->cbh.size < kRecord || data->cbh.size % kRecord != 0 || be16(data->cbh.data + 3) != kRecord)
        return fail(QStringLiteral("not a ChessBase database (.cbh)"));
    data->count = int(data->cbh.size / kRecord) - 1;
    if (!data->cbg.open(file("cbg")))
        return fail(QStringLiteral("%1: %2").arg(QFileInfo(file("cbg")).fileName(), data->cbg.file.errorString()));
    data->hasCba = data->cba.open(file("cba"));
    if (!data->players.open(file("cbp")))
        return fail(QStringLiteral("%1 cannot be read").arg(QFileInfo(file("cbp")).fileName()));
    data->tournaments.open(file("cbt"));
    data->annotators.open(file("cbc"));
    data->sources.open(file("cbs"));
    d = std::move(data);
    return true;
}

void Database::close()
{
    d.reset();
}

bool Database::isOpen() const
{
    return d != nullptr;
}

int Database::count() const
{
    return d ? d->count : 0;
}

void Database::setLanguage(const QString &iso)
{
    if (d)
        d->german = !iso.startsWith(QLatin1String("en"));
}

Database::Status Database::readGame(int id, Game *game, QString *error) const
{
    QString dummy;
    if (!error)
        error = &dummy;
    if (!d || id < 1 || id > d->count) {
        *error = QStringLiteral("no game %1").arg(id);
        return Status::Damaged;
    }
    const uchar *h = d->cbh.data + qint64(id) * kRecord;
    if ((h[0] & 1) == 0 || (h[0] & 2) || (h[0] & 0x80))
        return Status::Skipped; // past the end, a text, deleted

    // moves
    const qint64 movesAt = be32(h + 1);
    if (!d->cbg.has(movesAt, 4)) {
        *error = QStringLiteral("game %1: moves out of range").arg(id);
        return Status::Damaged;
    }
    const uchar *rec = d->cbg.data + movesAt;
    const int size = int(be24(rec + 1));
    if (size < 4 || !d->cbg.has(movesAt, size)) {
        *error = QStringLiteral("game %1: moves out of range").arg(id);
        return Status::Damaged;
    }
    const int flags = rec[0];
    if (flags & 0x80)
        return Status::Skipped; // a text
    const int mode = flags & 0x3f;
    if (mode == 10 || mode == 11)
        return Status::Skipped; // Chess960
    int at = 4;
    Position start = Position::startPosition();
    if (flags & 0x40) {
        if (size < at + 28) {
            *error = QStringLiteral("game %1: start position cut off").arg(id);
            return Status::Damaged;
        }
        if (!decodeStart(rec + at, &start, error)) {
            *error = QStringLiteral("game %1: %2").arg(id).arg(*error);
            return Status::Damaged;
        }
        at += 28;
    }

    *game = Game(start);
    // tags
    auto name = [&](const EntityFile &f, quint32 eid, int offset, int len) {
        const uchar *p = f.data(eid, offset + len);
        return p ? decodeText(p + offset, len).trimmed() : QString();
    };
    auto player = [&](quint32 eid) {
        const QString last = name(d->players, eid, 0, 30), first = name(d->players, eid, 30, 20);
        if (first.isEmpty())
            return last.isEmpty() ? QStringLiteral("?") : last;
        return last + QStringLiteral(", ") + first;
    };
    game->setTag(QStringLiteral("White"), player(be24(h + 9)));
    game->setTag(QStringLiteral("Black"), player(be24(h + 12)));
    const QString event = name(d->tournaments, be24(h + 15), 0, 40);
    const QString site = name(d->tournaments, be24(h + 15), 40, 30);
    game->setTag(QStringLiteral("Event"), event.isEmpty() ? QStringLiteral("?") : event);
    game->setTag(QStringLiteral("Site"), site.isEmpty() ? QStringLiteral("?") : site);
    const QString annotator = name(d->annotators, be24(h + 18), 0, 45);
    if (!annotator.isEmpty())
        game->setTag(QStringLiteral("Annotator"), annotator);
    const QString source = name(d->sources, be24(h + 21), 0, 25);
    if (!source.isEmpty() && source != QLatin1String("?"))
        game->setTag(QStringLiteral("Source"), source);
    const quint32 date = be24(h + 24);
    const int year = int((date >> 9) & 0xfff), month = int((date >> 5) & 15), day = int(date & 31);
    auto part = [](int v, int width) {
        return v > 0 ? QString::number(v).rightJustified(width, QLatin1Char('0')) : QString(width, QLatin1Char('?'));
    };
    game->setTag(QStringLiteral("Date"), part(year, 4) + QLatin1Char('.') + part(month, 2) + QLatin1Char('.') + part(day, 2));
    const int round = h[29], subround = h[30];
    game->setTag(QStringLiteral("Round"), round == 0 ? QStringLiteral("?")
                                         : subround > 0 ? QStringLiteral("%1.%2").arg(round).arg(subround)
                                                        : QString::number(round));
    switch (h[27]) {
    case 0: case 4: game->setResult(Result::BlackWins); break;
    case 1: case 5: game->setResult(Result::Draw); break;
    case 2: case 6: game->setResult(Result::WhiteWins); break;
    default: game->setResult(Result::Unknown); break;
    }
    const int whiteElo = int(be16(h + 31)), blackElo = int(be16(h + 33));
    if (whiteElo > 0)
        game->setTag(QStringLiteral("WhiteElo"), QString::number(whiteElo));
    if (blackElo > 0)
        game->setTag(QStringLiteral("BlackElo"), QString::number(blackElo));
    const int eco = int(be16(h + 35));
    if (eco >= 128 && eco < 64128) {
        const int code = eco / 128 - 1;
        game->setTag(QStringLiteral("ECO"), QStringLiteral("%1%2").arg(QChar(char('A' + code / 100)))
                                                .arg(code % 100, 2, 10, QLatin1Char('0')));
    }

    // the moves
    const uchar *table = mode == 0 ? kMode0 : mode == 4 ? kMode4 : mode == 5 ? kMode5 : nullptr;
    if (!table) {
        *error = QStringLiteral("game %1: unknown move encoding %2").arg(id).arg(mode);
        return Status::Damaged;
    }
    Walker walker(game, table, mode == 0);
    QString moveError;
    bool ok = walker.setStart(&moveError);
    if (ok)
        ok = mode == 5 ? walker.simple(rec + at, size - at, &moveError) : walker.compact(rec + at, size - at, &moveError);

    // annotations
    const qint64 annAt = be32(h + 5);
    if (d->hasCba && annAt > 0 && d->cba.has(annAt, 14)) {
        const uchar *a = d->cba.data + annAt;
        const qint64 recSize = be32(a + 10);
        if (be24(a) == quint32(id) && recSize >= 14 && d->cba.has(annAt, recSize)) {
            const std::vector<Game::NodeId> &stored = walker.storedNodes();
            const QVector<Game::NodeId> main = game->mainLine();
            const Game::NodeId last = main.isEmpty() ? Game::RootNode : main.last();
            QVector<Item> items;
            for (qint64 i = 14; i + 6 <= recSize;) {
                const int len = int(be16(a + i + 4));
                if (len < 6 || i + len > recSize)
                    break;
                const quint32 raw = be24(a + i);
                const int position = int(raw & 0x800000 ? raw | 0xff000000u : raw);
                items.append({ position, a[i + 3], a + i + 6, len - 6 });
                i += len;
            }
            auto nodeOf = [&](int position, bool before) -> Game::NodeId {
                if (position < 0)
                    return Game::RootNode;
                if (position >= int(stored.size()))
                    return last;
                const Game::NodeId n = stored[std::size_t(position)];
                return before ? game->parent(n) : n; // a text before a move goes to the move before
            };
            // texts: per node the one in the best language
            QHash<Game::NodeId, QPair<int, QString>> texts;
            QHash<Game::NodeId, QString> graphics;
            QHash<Game::NodeId, QVector<int>> nags;
            for (const Item &it : items) {
                if (it.type == 0x02 || it.type == 0x82) {
                    if (it.size < 2)
                        continue;
                    const QString text = decodeText(it.data + 2, it.size - 2).simplified();
                    if (text.isEmpty())
                        continue;
                    const Game::NodeId n = nodeOf(it.position, it.type == 0x82);
                    const int rank = languageRank(it.data[1], d->german);
                    auto found = texts.find(n);
                    if (found == texts.end() || rank < found->first)
                        texts.insert(n, { rank, text });
                    else if (rank == found->first)
                        found->second += QLatin1Char(' ') + text;
                } else if (it.type == 0x03) {
                    const Game::NodeId n = nodeOf(it.position, false);
                    if (n == Game::RootNode)
                        continue;
                    QVector<int> &list = nags[n];
                    const int order[3] = { 2, 0, 1 }; // prefix, move, position
                    for (int k : order)
                        if (k < it.size && it.data[k] != 0)
                            list.append(it.data[k]);
                } else if (it.type == 0x04 || it.type == 0x05) {
                    const int step = it.type == 0x04 ? 2 : 3;
                    QStringList marks;
                    for (int k = 0; k + step <= it.size; k += step) {
                        const QChar c = colourLetter(it.data[k]);
                        const QString s1 = squareText(it.data[k + 1]);
                        const QString s2 = step == 3 ? squareText(it.data[k + 2]) : QString();
                        if (c.isNull() || s1.isEmpty() || (step == 3 && s2.isEmpty()))
                            continue;
                        marks << QString(c) + s1 + s2;
                    }
                    if (!marks.isEmpty())
                        graphics[nodeOf(it.position, false)] += QStringLiteral("[%%1 %2]")
                            .arg(it.type == 0x04 ? QStringLiteral("csl") : QStringLiteral("cal"), marks.join(QLatin1Char(',')));
                }
            }
            for (auto it = nags.cbegin(); it != nags.cend(); ++it)
                game->setNags(it.key(), it.value());
            QSet<Game::NodeId> nodes;
            for (auto it = texts.cbegin(); it != texts.cend(); ++it)
                nodes.insert(it.key());
            for (auto it = graphics.cbegin(); it != graphics.cend(); ++it)
                nodes.insert(it.key());
            for (const Game::NodeId n : nodes) {
                QString c = graphics.value(n);
                const QString t = texts.value(n).second;
                if (!t.isEmpty())
                    c += (c.isEmpty() ? QString() : QStringLiteral(" ")) + t;
                game->setComment(n, c);
            }
        }
    }
    game->goToStart();
    if (!ok) {
        *error = QStringLiteral("game %1: %2").arg(id).arg(moveError);
        return Status::Damaged;
    }
    return Status::Ok;
}

bool convertToPgn(const QString &cbhPath, const QString &pgnPath, ConvertResult *result, QString *error,
                  const std::function<bool(int, int)> &progress, const QString &language)
{
    ConvertResult res;
    Database db;
    if (!db.open(cbhPath, error))
        return false;
    db.setLanguage(language);
    QSaveFile out(pgnPath);
    if (!out.open(QIODevice::WriteOnly)) {
        if (error)
            *error = out.errorString();
        return false;
    }
    const int total = db.count();
    for (int id = 1; id <= total; ++id) {
        Game game;
        QString why;
        const Database::Status st = db.readGame(id, &game, &why);
        if (st == Database::Status::Skipped) {
            ++res.skipped;
        } else {
            if (st == Database::Status::Damaged) {
                ++res.damaged;
                if (game.mainLine().isEmpty() && game.tags().isEmpty())
                    continue;
            }
            out.write(pgn::write(game).toUtf8());
            out.write("\n");
            ++res.games;
        }
        if (progress && (id % 200 == 0 || id == total) && !progress(id, total)) {
            res.cancelled = true;
            out.cancelWriting();
            if (result)
                *result = res;
            if (error)
                *error = QStringLiteral("cancelled");
            return false;
        }
    }
    if (!out.commit()) {
        if (error)
            *error = out.errorString();
        return false;
    }
    if (result)
        *result = res;
    return true;
}

} // namespace mbc::chessbase
