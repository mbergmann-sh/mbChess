// SPDX-License-Identifier: GPL-3.0-or-later
#include "position.h"

#include "attacks.h"

#include <QStringList>

namespace mbc {

const char *const Position::StartFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

namespace {

// Zobrist keys. Own fixed-seed generator; Polyglot book keys live in the book module.
struct Zobrist
{
    std::uint64_t piece[12][64];
    std::uint64_t castling[16];
    std::uint64_t epFile[8];
    std::uint64_t side;

    Zobrist()
    {
        std::uint64_t state = 0x6D62436865737321ULL; // "mbChess!"
        auto next = [&state]() {                     // splitmix64
            std::uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
            return z ^ (z >> 31);
        };
        for (auto &p : piece)
            for (auto &k : p)
                k = next();
        for (auto &k : castling)
            k = next();
        for (auto &k : epFile)
            k = next();
        side = next();
    }
};

const Zobrist &zobrist()
{
    static const Zobrist z;
    return z;
}

const char kPieceChars[] = "PNBRQKpnbrqk";

Piece pieceFromChar(QChar c)
{
    const int idx = QString::fromLatin1(kPieceChars).indexOf(c);
    return idx < 0 ? NoPiece : Piece(idx);
}

void addPromotions(MoveList &moves, int from, int to)
{
    moves.emplace_back(from, to, Queen);
    moves.emplace_back(from, to, Rook);
    moves.emplace_back(from, to, Bishop);
    moves.emplace_back(from, to, Knight);
}

} // namespace

QString squareName(int sq)
{
    if (!isValidSquare(sq))
        return QStringLiteral("-");
    return QString(QChar('a' + fileOf(sq))) + QChar('1' + rankOf(sq));
}

int parseSquare(const QString &name)
{
    if (name.size() != 2)
        return NoSquare;
    const int f = name.at(0).toLower().unicode() - 'a';
    const int r = name.at(1).unicode() - '1';
    if (f < 0 || f > 7 || r < 0 || r > 7)
        return NoSquare;
    return makeSquare(f, r);
}

Position::Position()
{
    clear();
}

Position Position::startPosition()
{
    Position p;
    p.setFromFen(QString::fromLatin1(StartFen));
    return p;
}

void Position::clear()
{
    for (auto &b : m_bb)
        b = 0;
    m_occ[White] = m_occ[Black] = 0;
    for (auto &p : m_board)
        p = NoPiece;
    m_side = White;
    m_castling = NoCastling;
    m_epSquare = NoSquare;
    m_halfmove = 0;
    m_fullmove = 1;
    computeHash();
}

void Position::putPiece(Piece p, int sq)
{
    m_board[sq] = p;
    m_bb[p] |= squareBB(sq);
    m_occ[colorOf(p)] |= squareBB(sq);
}

void Position::removePiece(int sq)
{
    const Piece p = m_board[sq];
    if (p == NoPiece)
        return;
    m_bb[p] &= ~squareBB(sq);
    m_occ[colorOf(p)] &= ~squareBB(sq);
    m_board[sq] = NoPiece;
}

void Position::computeHash()
{
    const Zobrist &z = zobrist();
    std::uint64_t h = 0;
    for (int sq = 0; sq < 64; ++sq)
        if (m_board[sq] != NoPiece)
            h ^= z.piece[m_board[sq]][sq];
    h ^= z.castling[m_castling];
    if (m_epSquare != NoSquare)
        h ^= z.epFile[fileOf(m_epSquare)];
    if (m_side == Black)
        h ^= z.side;
    m_hash = h;
}

int Position::kingSquare(Color c) const
{
    const Bitboard k = m_bb[makePiece(c, King)];
    return k ? lsb(k) : NoSquare;
}

void Position::setPiece(int sq, Piece p)
{
    if (!isValidSquare(sq))
        return;
    removePiece(sq);
    if (p != NoPiece)
        putPiece(p, sq);
    m_castling &= possibleCastlingRights();
    setEnPassantSquare(m_epSquare);
}

void Position::setSideToMove(Color c)
{
    m_side = c;
    setEnPassantSquare(m_epSquare);
}

void Position::setCastlingRights(int rights)
{
    m_castling = rights & possibleCastlingRights();
    computeHash();
}

void Position::setEnPassantSquare(int sq)
{
    // valid only behind a pawn of the side that just moved, with both squares free
    if (isValidSquare(sq)) {
        const bool white = m_side == White;
        const int pawnSq = white ? sq - 8 : sq + 8;
        const int fromSq = white ? sq + 8 : sq - 8;
        if (rankOf(sq) != (white ? 5 : 2) || m_board[pawnSq] != makePiece(~m_side, Pawn)
            || m_board[sq] != NoPiece || m_board[fromSq] != NoPiece)
            sq = NoSquare;
    } else {
        sq = NoSquare;
    }
    m_epSquare = sq;
    computeHash();
}

void Position::setMoveCounters(int halfmove, int fullmove)
{
    m_halfmove = qMax(0, halfmove);
    m_fullmove = qMax(1, fullmove);
}

int Position::possibleCastlingRights() const
{
    int r = NoCastling;
    for (int i = 0; i < 4; ++i) {
        const Color c = Color(i / 2);
        if (m_board[m_castleKing[c]] == makePiece(c, King) && m_board[m_castleRook[i]] == makePiece(c, Rook))
            r |= 1 << i;
    }
    return r;
}

int Position::castlingKeep(int sq) const
{
    int keep = AllCastling;
    for (int i = 0; i < 4; ++i)
        if (sq == m_castleRook[i])
            keep &= ~(1 << i);
    if (sq == m_castleKing[White])
        keep &= ~(WhiteKingSide | WhiteQueenSide);
    if (sq == m_castleKing[Black])
        keep &= ~(BlackKingSide | BlackQueenSide);
    return keep;
}

void Position::setChess960(bool on)
{
    m_chess960 = on;
    if (!on) {
        // normal chess: only e1/e8 and a/h rooks can castle
        for (int i = 0; i < 4; ++i) {
            const Color c = Color(i / 2);
            const int king = c == White ? 4 : 60;
            const int rook = (c == White ? 0 : 56) + (i % 2 == 0 ? 7 : 0);
            if (m_castleKing[c] != king || m_castleRook[i] != rook)
                m_castling &= ~(1 << i);
        }
        m_castleKing[0] = 4;
        m_castleKing[1] = 60;
        m_castleRook[0] = 7;
        m_castleRook[1] = 0;
        m_castleRook[2] = 63;
        m_castleRook[3] = 56;
    }
    computeHash();
}

namespace {
int castlingIndex(Color c, Move m)
{
    return int(c) * 2 + (m.flag() == Move::CastleQueenSide ? 1 : 0);
}
} // namespace

int Position::castlingRookSquare(Move m) const
{
    return m.isCastling() ? m_castleRook[castlingIndex(colorOf(m_board[m.from()]), m)] : NoSquare;
}

int Position::castlingKingTarget(Move m) const
{
    if (!m.isCastling())
        return m.to();
    const int rank = rankOf(m.from());
    return makeSquare(m.flag() == Move::CastleKingSide ? 6 : 2, rank);
}

int Position::castlingRookTarget(Move m) const
{
    if (!m.isCastling())
        return NoSquare;
    const int rank = rankOf(m.from());
    return makeSquare(m.flag() == Move::CastleKingSide ? 5 : 3, rank);
}

Position Position::chess960Start(int number)
{
    if (number < 0 || number > 959) {
        static std::uint64_t seed = 0x3960ULL ^ std::uint64_t(reinterpret_cast<std::uintptr_t>(&seed));
        seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        number = int((seed >> 33) % 960);
    }
    // Scharnagl numbering: bishops, queen, knights, then R K R in the free squares
    char rank[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    int n = number;
    rank[(n % 4) * 2 + 1] = 'B';
    n /= 4;
    rank[(n % 4) * 2] = 'B';
    n /= 4;
    auto freeSquare = [&rank](int index) {
        for (int f = 0; f < 8; ++f)
            if (!rank[f] && index-- == 0)
                return f;
        return -1;
    };
    rank[freeSquare(n % 6)] = 'Q';
    n /= 6;
    static const int knights[10][2] = { { 0, 1 }, { 0, 2 }, { 0, 3 }, { 0, 4 }, { 1, 2 },
                                        { 1, 3 }, { 1, 4 }, { 2, 3 }, { 2, 4 }, { 3, 4 } };
    const int k1 = freeSquare(knights[n][0]);
    const int k2 = freeSquare(knights[n][1]);
    rank[k1] = 'N';
    rank[k2] = 'N';
    const char rest[] = "RKR";
    for (int i = 0; i < 3; ++i)
        rank[freeSquare(0)] = rest[i];
    QString white = QString::fromLatin1(rank, 8);
    const QString fen = white.toLower() + QStringLiteral("/pppppppp/8/8/8/8/PPPPPPPP/") + white
        + QStringLiteral(" w KQkq - 0 1");
    Position p;
    p.setFromFen(fen);
    p.setChess960(true);
    return p;
}

int Position::chess960Number(const Position &pos)
{
    for (int n = 0; n < 960; ++n) {
        Position s = chess960Start(n);
        if (s.toFen().section(QLatin1Char(' '), 0, 0) == pos.toFen().section(QLatin1Char(' '), 0, 0))
            return n;
    }
    return -1;
}

bool Position::isValid(QString *error) const
{
    Position p;
    return p.setFromFen(toFen(), error);
}

bool Position::setFromFen(const QString &fen, QString *error)
{
    auto fail = [error](const QString &msg) {
        if (error)
            *error = msg;
        return false;
    };

    const QStringList f = fen.simplified().split(QLatin1Char(' '));
    if (f.size() != 4 && f.size() != 6)
        return fail(QStringLiteral("FEN must have 4 or 6 fields"));

    Position p;

    // 1. Piece placement
    const QStringList ranks = f.at(0).split(QLatin1Char('/'));
    if (ranks.size() != 8)
        return fail(QStringLiteral("FEN must describe 8 ranks"));
    for (int i = 0; i < 8; ++i) {
        const int rank = 7 - i;
        int file = 0;
        for (const QChar c : ranks.at(i)) {
            if (c.isDigit()) {
                file += c.digitValue();
            } else {
                const Piece pc = pieceFromChar(c);
                if (pc == NoPiece)
                    return fail(QStringLiteral("Invalid piece character '%1'").arg(c));
                if (file > 7)
                    return fail(QStringLiteral("Rank %1 is too long").arg(rank + 1));
                if (typeOf(pc) == Pawn && (rank == 0 || rank == 7))
                    return fail(QStringLiteral("Pawn on first or last rank"));
                p.putPiece(pc, makeSquare(file, rank));
                ++file;
            }
            if (file > 8)
                return fail(QStringLiteral("Rank %1 is too long").arg(rank + 1));
        }
        if (file != 8)
            return fail(QStringLiteral("Rank %1 does not have 8 squares").arg(rank + 1));
    }
    if (popCount(p.m_bb[WhiteKing]) != 1 || popCount(p.m_bb[BlackKing]) != 1)
        return fail(QStringLiteral("Each side needs exactly one king"));
    // no game gets there, and engines with fixed piece lists crash on it
    if (popCount(p.m_occ[White]) > 16 || popCount(p.m_occ[Black]) > 16)
        return fail(QStringLiteral("More than 16 pieces on one side"));

    // 2. Side to move
    if (f.at(1) == QLatin1String("w"))
        p.m_side = White;
    else if (f.at(1) == QLatin1String("b"))
        p.m_side = Black;
    else
        return fail(QStringLiteral("Side to move must be 'w' or 'b'"));

    // 3. Castling rights: KQkq (the outermost rook on that side), or the rook's file
    //    (Shredder-FEN / X-FEN, Chess960). Rights without king or rook are dropped.
    if (f.at(2) != QLatin1String("-")) {
        bool detected960 = false;
        for (const QChar c : f.at(2)) {
            const char ch = char(c.unicode());
            const Color color = (ch >= 'a' && ch <= 'z') ? Black : White;
            const char up = char(QChar(c).toUpper().unicode());
            const int backRank = color == White ? 0 : 7;
            const int king = p.kingSquare(color);
            if (king == NoSquare || rankOf(king) != backRank)
                continue;
            const Piece rook = makePiece(color, Rook);
            int rookSq = NoSquare;
            bool kingSide = true;
            if (up == 'K' || up == 'Q') {
                kingSide = up == 'K';
                if (kingSide) {
                    for (int file = 7; file > fileOf(king); --file)
                        if (p.m_board[makeSquare(file, backRank)] == rook) { rookSq = makeSquare(file, backRank); break; }
                } else {
                    for (int file = 0; file < fileOf(king); ++file)
                        if (p.m_board[makeSquare(file, backRank)] == rook) { rookSq = makeSquare(file, backRank); break; }
                }
            } else if (up >= 'A' && up <= 'H') {
                const int file = up - 'A';
                if (p.m_board[makeSquare(file, backRank)] == rook && file != fileOf(king)) {
                    rookSq = makeSquare(file, backRank);
                    kingSide = file > fileOf(king);
                }
                detected960 = true;
            } else if (c != QLatin1Char('-')) {
                return fail(QStringLiteral("Invalid castling field"));
            }
            if (rookSq == NoSquare)
                continue;
            const int index = int(color) * 2 + (kingSide ? 0 : 1);
            p.m_castling |= 1 << index;
            p.m_castleRook[index] = std::int8_t(rookSq);
            p.m_castleKing[color] = std::int8_t(king);
            if (fileOf(king) != 4 || fileOf(rookSq) != (kingSide ? 7 : 0))
                detected960 = true;
        }
        if (detected960)
            p.m_chess960 = true;
    }

    // 4. En passant square
    if (f.at(3) != QLatin1String("-")) {
        const int ep = parseSquare(f.at(3));
        if (ep == NoSquare || rankOf(ep) != (p.m_side == White ? 5 : 2))
            return fail(QStringLiteral("Invalid en passant square"));
        p.m_epSquare = ep;
    }

    // 5./6. Clocks
    if (f.size() == 6) {
        bool ok1 = false, ok2 = false;
        p.m_halfmove = f.at(4).toInt(&ok1);
        p.m_fullmove = f.at(5).toInt(&ok2);
        if (!ok1 || !ok2 || p.m_halfmove < 0 || p.m_fullmove < 1)
            return fail(QStringLiteral("Invalid move counters"));
    }

    // The side that just moved must not be in check.
    if (p.isSquareAttacked(p.kingSquare(~p.m_side), p.m_side))
        return fail(QStringLiteral("The side not to move is in check"));

    // An en passant square without the pawn that has just made its double step is dropped:
    // a pawn could "capture" nothing there.
    p.setEnPassantSquare(p.m_epSquare); // computes the hash, too
    *this = p;
    return true;
}

QString Position::toFen() const
{
    QString s;
    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            const Piece p = m_board[makeSquare(file, rank)];
            if (p == NoPiece) {
                ++empty;
                continue;
            }
            if (empty) {
                s += QString::number(empty);
                empty = 0;
            }
            s += QLatin1Char(kPieceChars[p]);
        }
        if (empty)
            s += QString::number(empty);
        if (rank)
            s += QLatin1Char('/');
    }
    s += m_side == White ? QLatin1String(" w ") : QLatin1String(" b ");
    QString c;
    for (int i = 0; i < 4; ++i) {
        if (!(m_castling & (1 << i)))
            continue;
        const Color color = Color(i / 2);
        QChar letter = QLatin1Char(i % 2 == 0 ? 'K' : 'Q');
        if (m_chess960) {
            // X-FEN: the rook's file if another rook stands further out on that side
            const int rook = m_castleRook[i];
            const int step = i % 2 == 0 ? 1 : -1;
            for (int file = fileOf(rook) + step; file >= 0 && file < 8; file += step)
                if (m_board[makeSquare(file, rankOf(rook))] == makePiece(color, Rook))
                    letter = QLatin1Char(char('A' + fileOf(rook)));
        }
        c += color == White ? letter : letter.toLower();
    }
    s += c.isEmpty() ? QStringLiteral("-") : c;
    s += QLatin1Char(' ') + squareName(m_epSquare);
    s += QStringLiteral(" %1 %2").arg(m_halfmove).arg(m_fullmove);
    return s;
}

bool Position::isSquareAttacked(int sq, Color by) const
{
    if (sq == NoSquare)
        return false;
    const Bitboard occ = occupancy();
    if (attacks::pawn(~by, sq) & pieces(by, Pawn))
        return true;
    if (attacks::knight(sq) & pieces(by, Knight))
        return true;
    if (attacks::king(sq) & pieces(by, King))
        return true;
    if (attacks::bishop(sq, occ) & (pieces(by, Bishop) | pieces(by, Queen)))
        return true;
    if (attacks::rook(sq, occ) & (pieces(by, Rook) | pieces(by, Queen)))
        return true;
    return false;
}

bool Position::isCapture(Move m) const
{
    return m.isEnPassant() || (!m.isCastling() && m_board[m.to()] != NoPiece);
}

void Position::generatePseudoLegal(MoveList &moves) const
{
    const Color us = m_side;
    const Color them = ~us;
    const Bitboard own = m_occ[us];
    const Bitboard enemy = m_occ[them];
    const Bitboard occ = own | enemy;

    // Pawns
    const int up = us == White ? 8 : -8;
    const int startRank = us == White ? 1 : 6;
    const int promoRank = us == White ? 7 : 0;
    Bitboard pawns = pieces(us, Pawn);
    while (pawns) {
        const int from = popLsb(pawns);
        const int one = from + up;
        if (!(occ & squareBB(one))) {
            if (rankOf(one) == promoRank) {
                addPromotions(moves, from, one);
            } else {
                moves.emplace_back(from, one);
                const int two = one + up;
                if (rankOf(from) == startRank && !(occ & squareBB(two)))
                    moves.emplace_back(from, two, NoPieceType, Move::DoublePush);
            }
        }
        Bitboard caps = attacks::pawn(us, from) & enemy;
        while (caps) {
            const int to = popLsb(caps);
            if (rankOf(to) == promoRank)
                addPromotions(moves, from, to);
            else
                moves.emplace_back(from, to);
        }
        if (m_epSquare != NoSquare && (attacks::pawn(us, from) & squareBB(m_epSquare)))
            moves.emplace_back(from, m_epSquare, NoPieceType, Move::EnPassant);
    }

    // Pieces
    for (PieceType pt : { Knight, Bishop, Rook, Queen, King }) {
        Bitboard bb = pieces(us, pt);
        while (bb) {
            const int from = popLsb(bb);
            Bitboard targets = 0;
            switch (pt) {
            case Knight: targets = attacks::knight(from); break;
            case Bishop: targets = attacks::bishop(from, occ); break;
            case Rook:   targets = attacks::rook(from, occ); break;
            case Queen:  targets = attacks::queen(from, occ); break;
            default:     targets = attacks::king(from); break;
            }
            targets &= ~own;
            while (targets)
                moves.emplace_back(from, popLsb(targets));
        }
    }

    // Castling: king and rook go to g/f (c/d); all squares between their start and end
    // squares must be free (but for these two pieces), the king's squares not attacked.
    for (int side = 0; side < 2; ++side) {
        const int index = int(us) * 2 + side;
        if (!(m_castling & (1 << index)))
            continue;
        const int kingFrom = m_castleKing[us];
        const int rookFrom = m_castleRook[index];
        if (m_board[kingFrom] != makePiece(us, King) || m_board[rookFrom] != makePiece(us, Rook))
            continue;
        const int rank = rankOf(kingFrom);
        const int kingTo = makeSquare(side == 0 ? 6 : 2, rank);
        const int rookTo = makeSquare(side == 0 ? 5 : 3, rank);
        const Bitboard others = occ & ~(squareBB(kingFrom) | squareBB(rookFrom));
        bool ok = true;
        auto span = [](int a, int b) {
            Bitboard bb = 0;
            for (int sq = qMin(a, b); sq <= qMax(a, b); ++sq)
                bb |= squareBB(sq);
            return bb;
        };
        if (others & (span(kingFrom, kingTo) | span(rookFrom, rookTo)))
            ok = false;
        if (ok && isSquareAttacked(kingFrom, them))
            ok = false;
        if (ok) {
            Position tmp(*this);
            tmp.removePiece(rookFrom);
            tmp.removePiece(kingFrom);
            for (int sq = qMin(kingFrom, kingTo); sq <= qMax(kingFrom, kingTo) && ok; ++sq)
                if (tmp.isSquareAttacked(sq, them))
                    ok = false;
        }
        if (ok)
            moves.emplace_back(kingFrom, m_chess960 ? rookFrom : kingTo, NoPieceType,
                               side == 0 ? Move::CastleKingSide : Move::CastleQueenSide);
    }
}

MoveList Position::legalMoves() const
{
    MoveList pseudo;
    pseudo.reserve(64);
    generatePseudoLegal(pseudo);

    MoveList legal;
    legal.reserve(pseudo.size());
    for (const Move m : pseudo) {
        const Position next = after(m);
        if (!next.isSquareAttacked(next.kingSquare(m_side), next.m_side))
            legal.push_back(m);
    }
    return legal;
}

bool Position::isLegal(Move m) const
{
    if (m.isNull())
        return false;
    for (const Move l : legalMoves())
        if (l == m)
            return true;
    return false;
}

void Position::makeMove(Move m)
{
    const int from = m.from();
    const int to = m.to();
    const Piece moving = m_board[from];
    const Color us = m_side;

    ++m_halfmove;
    if (typeOf(moving) == Pawn)
        m_halfmove = 0;

    if (m.isCastling()) {
        const int rookFrom = m_castleRook[int(us) * 2 + (m.flag() == Move::CastleQueenSide ? 1 : 0)];
        const int kingTo = castlingKingTarget(m);
        const int rookTo = castlingRookTarget(m);
        const Piece rook = m_board[rookFrom];
        removePiece(from);
        removePiece(rookFrom);
        putPiece(moving, kingTo);
        putPiece(rook, rookTo);
        m_castling &= castlingKeep(from) & castlingKeep(rookFrom);
        m_epSquare = NoSquare;
        if (us == Black)
            ++m_fullmove;
        m_side = ~us;
        computeHash();
        return;
    }

    if (m.isEnPassant()) {
        removePiece(us == White ? to - 8 : to + 8);
        m_halfmove = 0;
    } else if (m_board[to] != NoPiece) {
        removePiece(to);
        m_halfmove = 0;
    }

    removePiece(from);
    putPiece(m.isPromotion() ? makePiece(us, m.promotion()) : moving, to);

    m_castling &= castlingKeep(from) & castlingKeep(to);
    m_epSquare = m.flag() == Move::DoublePush ? (from + to) / 2 : NoSquare;
    if (us == Black)
        ++m_fullmove;
    m_side = ~us;
    computeHash();
}

int Position::enPassantTarget() const
{
    if (m_epSquare == NoSquare || !(attacks::pawn(~m_side, m_epSquare) & pieces(m_side, Pawn)))
        return NoSquare;
    for (const Move m : legalMoves())
        if (m.isEnPassant())
            return m_epSquare;
    return NoSquare;
}

bool Position::isCheckmate() const
{
    return inCheck() && legalMoves().empty();
}

bool Position::isStalemate() const
{
    return !inCheck() && legalMoves().empty();
}

bool Position::isInsufficientMaterial() const
{
    for (Color c : { White, Black })
        if (pieces(c, Pawn) | pieces(c, Rook) | pieces(c, Queen))
            return false;

    const Bitboard knights = pieces(White, Knight) | pieces(Black, Knight);
    const Bitboard bishops = pieces(White, Bishop) | pieces(Black, Bishop);
    if (popCount(knights | bishops) <= 1)
        return true;
    if (knights)
        return false;
    // Only bishops left: draw if all of them stand on squares of one colour.
    constexpr Bitboard darkSquares = 0xAA55AA55AA55AA55ULL;
    return !(bishops & darkSquares) || !(bishops & ~darkSquares);
}

GameStatus Position::status() const
{
    if (legalMoves().empty())
        return inCheck() ? GameStatus::Checkmate : GameStatus::Stalemate;
    if (isInsufficientMaterial())
        return GameStatus::InsufficientMaterial;
    if (isFiftyMoveDraw())
        return GameStatus::FiftyMoveRule;
    return GameStatus::Ongoing;
}

bool Position::operator==(const Position &o) const
{
    for (int sq = 0; sq < 64; ++sq)
        if (m_board[sq] != o.m_board[sq])
            return false;
    return m_side == o.m_side && m_castling == o.m_castling && m_epSquare == o.m_epSquare
        && m_halfmove == o.m_halfmove && m_fullmove == o.m_fullmove;
}

std::uint64_t perft(const Position &pos, int depth)
{
    if (depth <= 0)
        return 1;
    const MoveList moves = pos.legalMoves();
    if (depth == 1)
        return moves.size();
    std::uint64_t nodes = 0;
    for (const Move m : moves)
        nodes += perft(pos.after(m), depth - 1);
    return nodes;
}

} // namespace mbc
