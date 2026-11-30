// SPDX-License-Identifier: GPL-3.0-or-later
#include "ctgbook.h"

#include "polyglot.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSet>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <deque>
#include <vector>

namespace mbc::book {

namespace {

constexpr int kPage = 4096;

// Hash table of the .cto index (Gunderson's description).
const quint32 kHashBits[64] = {
    0x3100d2bf, 0x3118e3de, 0x34ab1372, 0x2807a847, 0x1633f566, 0x2143b359, 0x26d56488, 0x3b9e6f59,
    0x37755656, 0x3089ca7b, 0x18e92d85, 0x0cd0e9d8, 0x1a9e3b54, 0x3eaa902f, 0x0d9bfaae, 0x2f32b45b,
    0x31ed6102, 0x3d3c8398, 0x146660e3, 0x0f8d4b76, 0x02c77a5f, 0x146c8799, 0x1c47f51f, 0x249f8f36,
    0x24772043, 0x1fbc1e4d, 0x1e86b3fa, 0x37df36a6, 0x16ed30e4, 0x02c3148e, 0x216e5929, 0x0636b34e,
    0x317f9f56, 0x15f09d70, 0x131026fb, 0x38c784b1, 0x29ac3305, 0x2b485dc5, 0x3c049ddc, 0x35a9fbcd,
    0x31d5373b, 0x2b246799, 0x0a2923d3, 0x08a96e9d, 0x30031a9f, 0x08f525b5, 0x33611c06, 0x2409db98,
    0x0ca4feb2, 0x1000b71e, 0x30566e32, 0x39447d31, 0x194e3752, 0x08233a95, 0x0f38fe36, 0x29c7cd57,
    0x0f7b3a39, 0x328e8a16, 0x1e7d1388, 0x0fba78f5, 0x274c7e7c, 0x1e8be65c, 0x2fa0b0bb, 0x1eb6c371,
};

struct MoveCode
{
    int code;
    char piece;
    int nth;
    int forward;
    int right;
};
const MoveCode kMoveCodes[] = {
#include "ctgmoves.inc"
};

const MoveCode *moveCode(int code)
{
    static const std::vector<const MoveCode *> table = [] {
        std::vector<const MoveCode *> t(256, nullptr);
        for (const MoveCode &m : kMoveCodes)
            t[std::size_t(m.code)] = &m;
        return t;
    }();
    return table[std::size_t(code & 0xff)];
}

// The board as the book sees it: index row * 8 + file, row 0 = rank 8, upper case = the
// side to move, ' ' = empty.
struct Normalized
{
    char bb[64];
    bool invert = false;   // Black is to move in the real position
    bool flip = false;     // mirrored a <-> h
    bool castle = false;
    bool castleBits[4] = { false, false, false, false }; // opponent O-O, O-O-O, mover O-O, O-O-O
    int epFile = -1;
};

char pieceLetter(Piece p)
{
    static const char letters[] = "PNBRQKpnbrqk";
    return p == NoPiece ? ' ' : letters[int(p)];
}

char swapCase(char c)
{
    if (c >= 'a' && c <= 'z')
        return char(c - 'a' + 'A');
    if (c >= 'A' && c <= 'Z')
        return char(c - 'A' + 'a');
    return c;
}

Normalized normalize(const Position &pos)
{
    Normalized n;
    char bb[64];
    for (int sq = 0; sq < 64; ++sq)
        bb[(7 - rankOf(sq)) * 8 + fileOf(sq)] = pieceLetter(pos.pieceAt(sq));
    n.invert = pos.sideToMove() == Black;
    if (n.invert) {
        for (int r = 0; r < 8; ++r)
            for (int f = 0; f < 8; ++f)
                n.bb[(7 - r) * 8 + f] = swapCase(bb[r * 8 + f]);
    } else {
        std::copy(bb, bb + 64, n.bb);
    }
    const int c = pos.castlingRights();
    if (n.invert) {
        n.castleBits[0] = c & WhiteKingSide;
        n.castleBits[1] = c & WhiteQueenSide;
        n.castleBits[2] = c & BlackKingSide;
        n.castleBits[3] = c & BlackQueenSide;
    } else {
        n.castleBits[0] = c & BlackKingSide;
        n.castleBits[1] = c & BlackQueenSide;
        n.castleBits[2] = c & WhiteKingSide;
        n.castleBits[3] = c & WhiteQueenSide;
    }
    n.castle = c != NoCastling;
    // en passant only if a pawn of the side to move can really take
    if (pos.enPassantSquare() != NoSquare) {
        const int f = fileOf(pos.enPassantSquare());
        if ((f > 0 && n.bb[3 * 8 + f - 1] == 'P') || (f < 7 && n.bb[3 * 8 + f + 1] == 'P'))
            n.epFile = f;
    }
    if (!n.castle) {
        int king = -1;
        for (int i = 0; i < 64; ++i)
            if (n.bb[i] == 'K')
                king = i;
        if (king >= 0 && king % 8 < 4) {
            n.flip = true;
            for (int r = 0; r < 8; ++r)
                std::reverse(n.bb + r * 8, n.bb + r * 8 + 8);
            if (n.epFile >= 0)
                n.epFile = 7 - n.epFile;
        }
    }
    return n;
}

void appendCode(std::vector<bool> &bits, char c)
{
    const char *code = "0";
    switch (c) {
    case ' ': code = "0"; break;
    case 'P': code = "110"; break;
    case 'p': code = "111"; break;
    case 'R': code = "10110"; break;
    case 'r': code = "10111"; break;
    case 'B': code = "10100"; break;
    case 'b': code = "10101"; break;
    case 'N': code = "10010"; break;
    case 'n': code = "10011"; break;
    case 'Q': code = "100010"; break;
    case 'q': code = "100011"; break;
    case 'K': code = "100000"; break;
    case 'k': code = "100001"; break;
    default: break;
    }
    for (const char *p = code; *p; ++p)
        bits.push_back(*p == '1');
}

QByteArray encodeNormalized(const Normalized &n)
{
    std::vector<bool> bits;
    bits.reserve(200);
    for (int x = 0; x < 8; ++x)
        for (int y = 0; y < 8; ++y)
            appendCode(bits, n.bb[(7 - y) * 8 + x]);
    // The flags sit at the end of the last byte; the padding before them is odd, but it
    // is what the books contain.
    const int bitsLeft = 8 - int(bits.size() % 8); // 8 = on a byte boundary
    const bool ep = n.epFile >= 0;
    int right = ep ? 3 : 8;
    if (n.castle) {
        right += 4;
        if (right > 8)
            right %= 8;
    }
    int pad = 0;
    if (bitsLeft > right)
        pad = bitsLeft - right;
    else if (bitsLeft < right)
        pad = bitsLeft + 8 - right;
    if (bitsLeft == 8 && !n.castle && !ep)
        pad = 8;
    bits.insert(bits.end(), std::size_t(pad), false);
    if (ep) {
        bits.push_back(n.epFile & 4);
        bits.push_back(n.epFile & 2);
        bits.push_back(n.epFile & 1);
    }
    if (n.castle)
        for (bool b : n.castleBits)
            bits.push_back(b);
    while (bits.size() % 8)
        bits.push_back(false);

    QByteArray out(int(bits.size() / 8) + 1, '\0');
    for (std::size_t i = 0; i < bits.size(); ++i)
        if (bits[i])
            out[int(i / 8) + 1] = char(uchar(out[int(i / 8) + 1]) | (0x80 >> (i % 8)));
    uchar header = uchar(out.size());
    if (n.castle)
        header |= 0x40;
    if (ep)
        header |= 0x20;
    out[0] = char(header);
    return out;
}

quint32 be24(const uchar *p) { return quint32(p[0]) << 16 | quint32(p[1]) << 8 | p[2]; }
quint32 be32(const uchar *p) { return quint32(p[0]) << 24 | quint32(p[1]) << 16 | quint32(p[2]) << 8 | p[3]; }

CtgStats parseStats(const uchar *s)
{
    CtgStats st;
    st.games = int(be24(s));
    st.wins = int(be24(s + 3));
    st.losses = int(be24(s + 6));
    st.draws = int(be24(s + 9));
    st.ratedGames = int(be24(s + 16));
    st.ratingSum = qint64(be32(s + 19));
    st.mainMove = s[30] & 0x80;
    st.dontPlay = s[30] & 0x40;
    st.evaluation = s[32];
    return st;
}

// The real move of a book move code, or a null move.
Move decodeMove(const Position &pos, const Normalized &n, int code)
{
    const MoveCode *mc = moveCode(code);
    if (!mc)
        return Move::null();
    int count = mc->nth, fx = -1, fy = -1;
    for (int x = 0; x < 8 && fx < 0; ++x)
        for (int y = 0; y < 8; ++y)
            if (n.bb[(7 - y) * 8 + x] == mc->piece && --count == 0) {
                fx = x;
                fy = y;
                break;
            }
    if (fx < 0)
        return Move::null();
    int tx = (fx + mc->right + 8) % 8, ty = (fy + mc->forward + 8) % 8;
    if (n.flip) {
        fx = 7 - fx;
        tx = 7 - tx;
    }
    if (n.invert) {
        fy = 7 - fy;
        ty = 7 - ty;
    }
    const int from = makeSquare(fx, fy), to = makeSquare(tx, ty);
    for (const Move &m : pos.legalMoves())
        if (m.from() == from && m.to() == to && (!m.isPromotion() || m.promotion() == Queen))
            return m;
    return Move::null();
}

} // namespace

int CtgMove::perMille() const
{
    const int n = games();
    return n > 0 ? int((2LL * moverWins() + after.draws) * 500 / n) : -1;
}

int CtgMove::weight() const
{
    if (after.dontPlay || nag == 2 || nag == 4 || nag == 6)
        return 0;
    const int n = games();
    const double score = n > 0 ? (moverWins() + after.draws / 2.0) / n : 0.5;
    double w = std::sqrt(double(n) + 1.0) * score * score * 100.0;
    if (after.mainMove)
        w *= 4.0;
    if (nag == 1)
        w *= 2.0;
    else if (nag == 3)
        w *= 3.0;
    return int(qBound(1.0, w, 65535.0));
}

struct CtgBook::Data
{
    QFile ctg;
    QFile cto;
    const uchar *ctgMap = nullptr;
    qint64 ctgSize = 0;
    const uchar *ctoMap = nullptr;
    qint64 ctoSize = 0;
    quint32 low = 0;
    quint32 high = 0;
    QString path;
};

CtgBook::CtgBook() = default;
CtgBook::~CtgBook() = default;

bool CtgBook::open(const QString &path, QString *error)
{
    close();
    auto fail = [error](const QString &text) {
        if (error)
            *error = text;
        return false;
    };
    const QFileInfo info(path);
    const QString base = info.absolutePath() + QLatin1Char('/') + info.completeBaseName();
    // the companion files, also with other upper/lower case (as copied from Windows)
    auto companion = [&](const char *ext) {
        for (const QString &e : { QString::fromLatin1(ext), QString::fromLatin1(ext).toUpper() }) {
            const QString p = base + QLatin1Char('.') + e;
            if (QFileInfo::exists(p))
                return p;
        }
        return base + QLatin1Char('.') + QLatin1String(ext);
    };
    auto data = std::make_unique<Data>();
    data->ctg.setFileName(path);
    if (!data->ctg.open(QIODevice::ReadOnly))
        return fail(data->ctg.errorString());
    data->ctgSize = data->ctg.size();
    if (data->ctgSize < 2 * kPage)
        return fail(QStringLiteral("not a ChessBase book (.ctg too small)"));
    data->ctgMap = data->ctg.map(0, data->ctgSize);
    if (!data->ctgMap)
        return fail(data->ctg.errorString());

    data->cto.setFileName(companion("cto"));
    if (!data->cto.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("%1: %2").arg(QFileInfo(data->cto.fileName()).fileName(), data->cto.errorString()));
    data->ctoSize = data->cto.size();
    if (data->ctoSize < 20)
        return fail(QStringLiteral("the .cto file is too small"));
    data->ctoMap = data->cto.map(0, data->ctoSize);
    if (!data->ctoMap)
        return fail(data->cto.errorString());

    QFile ctb(companion("ctb"));
    if (ctb.open(QIODevice::ReadOnly)) {
        const QByteArray head = ctb.read(12);
        if (head.size() == 12) {
            data->low = qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(head.constData()) + 4);
            data->high = qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(head.constData()) + 8);
        }
    }
    if (data->high == 0) // no .ctb: the whole index
        data->high = quint32((data->ctoSize - 16) / 4);
    data->path = path;
    d = std::move(data);
    return true;
}

void CtgBook::close()
{
    d.reset();
}

bool CtgBook::isOpen() const
{
    return d != nullptr;
}

QString CtgBook::path() const
{
    return d ? d->path : QString();
}

int CtgBook::pageCount() const
{
    return d ? int(d->ctgSize / kPage) - 1 : 0;
}

QByteArray CtgBook::encode(const Position &pos)
{
    return encodeNormalized(normalize(pos));
}

quint32 CtgBook::hash(const QByteArray &encoded)
{
    quint32 h = 0;
    qint16 tmp = 0;
    for (const char c : encoded) {
        const int ch = uchar(c);
        tmp = qint16(tmp + ((0x0f - (ch & 0x0f)) << 2) + 1);
        h += kHashBits[tmp & 0x3f];
        tmp = qint16(tmp + ((0xf0 - (ch & 0xf0)) >> 2) + 1);
        h += kHashBits[tmp & 0x3f];
    }
    return h;
}

const uchar *CtgBook::find(const QByteArray &encoded) const
{
    if (!d || encoded.isEmpty())
        return nullptr;
    const uchar *key = reinterpret_cast<const uchar *>(encoded.constData());
    const int keyLen = int(encoded.size());
    const quint32 h = hash(encoded);
    for (quint32 mask = 0; mask < 0x7fffffffu; mask = 2 * mask + 1) {
        const quint32 slot = (h & mask) + mask;
        if (slot >= d->low) {
            const qint64 at = 16 + qint64(slot) * 4;
            if (at + 4 <= d->ctoSize) {
                const qint32 page = qint32(be32(d->ctoMap + at));
                const qint64 offset = (qint64(page) + 1) * kPage;
                if (page >= 0 && offset + kPage <= d->ctgSize) {
                    const uchar *p = d->ctgMap + offset;
                    const int end = qMin(int(p[2]) << 8 | p[3], kPage);
                    int i = 4;
                    while (i < end) {
                        const int len = p[i] & 0x1f;
                        if (len == 0 || i + len >= kPage)
                            break;
                        const int movesAt = i + len;
                        if (len == keyLen && std::equal(key, key + keyLen, p + i)) {
                            if (movesAt + p[movesAt] + 33 > kPage)
                                return nullptr;
                            return p + movesAt;
                        }
                        i = movesAt + p[movesAt] + 33;
                    }
                }
            }
        }
        if (slot >= d->high)
            break;
    }
    return nullptr;
}

bool CtgBook::contains(const Position &pos) const
{
    return find(encode(pos)) != nullptr;
}

bool CtgBook::stats(const Position &pos, CtgStats *stats) const
{
    const uchar *m = find(encode(pos));
    if (!m)
        return false;
    if (stats)
        *stats = parseStats(m + m[0]);
    return true;
}

QVector<CtgMove> CtgBook::moves(const Position &pos) const
{
    QVector<CtgMove> result;
    const Normalized n = normalize(pos);
    const uchar *m = find(encodeNormalized(n));
    if (!m)
        return result;
    const int count = m[0] >> 1;
    for (int i = 0; i < count; ++i) {
        CtgMove cm;
        cm.move = decodeMove(pos, n, m[1 + 2 * i]);
        if (cm.move.isNull())
            continue;
        cm.nag = m[2 + 2 * i] & 0x1f;
        const uchar *child = find(encode(pos.after(cm.move)));
        if (child) {
            cm.found = true;
            cm.after = parseStats(child + child[0]);
        }
        result.append(cm);
    }
    std::stable_sort(result.begin(), result.end(),
                     [](const CtgMove &a, const CtgMove &b) { return a.weight() > b.weight(); });
    return result;
}

bool convertCtgToPolyglot(const QString &ctgPath, const QString &binPath, int maxPlies,
                          CtgConvertResult *result, QString *error,
                          const std::function<bool(int positions)> &progress)
{
    CtgConvertResult res;
    CtgBook book;
    if (!book.open(ctgPath, error))
        return false;
    struct Entry { quint64 key; quint16 move; quint16 weight; quint32 learn; };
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
        const QVector<CtgMove> list = book.moves(pos);
        bool any = false;
        for (const CtgMove &cm : list) {
            const int w = cm.weight();
            if (w <= 0)
                continue;
            any = true;
            const quint32 games = quint32(qMin(cm.games(), 0xffff));
            const quint32 learn = cm.perMille() >= 0 ? games << 16 | quint32(cm.perMille()) : 0;
            entries.push_back({ key, encodeMove(pos, cm.move), quint16(w), learn });
            if (ply + 1 < maxPlies && cm.found)
                todo.emplace_back(pos.after(cm.move), ply + 1);
        }
        if (any)
            ++res.positions;
        if (progress && seen.size() % 1000 == 0 && !progress(res.positions)) {
            res.cancelled = true;
            if (result)
                *result = res;
            if (error)
                *error = QStringLiteral("cancelled");
            return false;
        }
    }
    std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
        return a.key != b.key ? a.key < b.key : a.weight > b.weight;
    });
    QSaveFile out(binPath);
    if (!out.open(QIODevice::WriteOnly)) {
        if (error)
            *error = out.errorString();
        return false;
    }
    for (const Entry &e : entries)
        out.write(PolyglotBook::entry(e.key, e.move, e.weight, e.learn));
    if (!out.commit()) {
        if (error)
            *error = out.errorString();
        return false;
    }
    res.entries = int(entries.size());
    if (result)
        *result = res;
    return true;
}

} // namespace mbc::book
