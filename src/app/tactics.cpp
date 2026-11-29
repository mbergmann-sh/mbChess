// SPDX-License-Identifier: GPL-3.0-or-later
#include "tactics.h"

#include <chesscore/attacks.h>
#include <chesscore/notation.h>

#include <QCoreApplication>

#include <algorithm>

using namespace mbc;

namespace tactics {

namespace {

QString tr(const char *text, const char *disambiguation = nullptr)
{
    return QCoreApplication::translate("tactics", text, disambiguation);
}

int value(PieceType t)
{
    static const int v[] = { 1, 3, 3, 5, 9, 100, 0 };
    return v[t];
}

// "the knight" (subject)
QString subject(PieceType t)
{
    switch (t) {
    case Pawn: return QCoreApplication::translate("tactics", "the pawn", "subject");
    case Knight: return QCoreApplication::translate("tactics", "the knight", "subject");
    case Bishop: return QCoreApplication::translate("tactics", "the bishop", "subject");
    case Rook: return QCoreApplication::translate("tactics", "the rook", "subject");
    case Queen: return QCoreApplication::translate("tactics", "the queen", "subject");
    case King: return QCoreApplication::translate("tactics", "the king", "subject");
    default: return QString();
    }
}

// "the knight" (object)
QString object(PieceType t)
{
    switch (t) {
    case Pawn: return QCoreApplication::translate("tactics", "the pawn", "object");
    case Knight: return QCoreApplication::translate("tactics", "the knight", "object");
    case Bishop: return QCoreApplication::translate("tactics", "the bishop", "object");
    case Rook: return QCoreApplication::translate("tactics", "the rook", "object");
    case Queen: return QCoreApplication::translate("tactics", "the queen", "object");
    case King: return QCoreApplication::translate("tactics", "the king", "object");
    default: return QString();
    }
}

// "king" (a bare noun in a list)
QString noun(PieceType t)
{
    switch (t) {
    case Pawn: return tr("pawn");
    case Knight: return tr("knight");
    case Bishop: return tr("bishop");
    case Rook: return tr("rook");
    case Queen: return tr("queen");
    case King: return tr("king");
    default: return QString();
    }
}

// "pinned to the king"
QString pinnedTo(PieceType t)
{
    switch (t) {
    case Knight: return tr("pinned to the knight");
    case Bishop: return tr("pinned to the bishop");
    case Rook: return tr("pinned to the rook");
    case Queen: return tr("pinned to the queen");
    case King: return tr("pinned to the king");
    default: return QString();
    }
}

QString list(const QList<PieceType> &types)
{
    QStringList names;
    for (PieceType t : types)
        names << noun(t);
    if (names.size() < 2)
        return names.join(QString());
    const QString last = names.takeLast();
    return tr("%1 and %2").arg(names.join(QStringLiteral(", ")), last);
}

Bitboard attackersOf(const Position &pos, int sq, Color by)
{
    const Bitboard occ = pos.occupancy();
    return (attacks::pawn(~by, sq) & pos.pieces(by, Pawn)) | (attacks::knight(sq) & pos.pieces(by, Knight))
        | (attacks::king(sq) & pos.pieces(by, King))
        | (attacks::bishop(sq, occ) & (pos.pieces(by, Bishop) | pos.pieces(by, Queen)))
        | (attacks::rook(sq, occ) & (pos.pieces(by, Rook) | pos.pieces(by, Queen)));
}

// the squares the piece on sq attacks
Bitboard attacksFrom(const Position &pos, int sq)
{
    const Piece pc = pos.pieceAt(sq);
    const Bitboard occ = pos.occupancy();
    switch (typeOf(pc)) {
    case Pawn: return attacks::pawn(colorOf(pc), sq);
    case Knight: return attacks::knight(sq);
    case Bishop: return attacks::bishop(sq, occ);
    case Rook: return attacks::rook(sq, occ);
    case Queen: return attacks::queen(sq, occ);
    case King: return attacks::king(sq);
    default: return 0;
    }
}

int cheapest(const Position &pos, Bitboard attackers)
{
    int best = 1000;
    while (attackers) {
        const int sq = popLsb(attackers);
        best = qMin(best, value(typeOf(pos.pieceAt(sq))));
    }
    return best;
}

// the piece on sq can be won: attacked and not protected, or attacked by something cheaper
bool hanging(const Position &pos, int sq)
{
    const Piece pc = pos.pieceAt(sq);
    if (pc == NoPiece)
        return false;
    const Color c = colorOf(pc);
    const Bitboard att = attackersOf(pos, sq, ~c);
    if (!att)
        return false;
    if (!attackersOf(pos, sq, c))
        return true;
    return cheapest(pos, att) < value(typeOf(pc));
}

// a target worth attacking: the king, something more valuable, or an unprotected piece
bool worthy(const Position &pos, int target, PieceType attacker)
{
    const Piece pc = pos.pieceAt(target);
    const PieceType t = typeOf(pc);
    if (t == King)
        return true;
    if (value(t) > value(attacker))
        return true;
    return value(t) >= 3 && !attackersOf(pos, target, colorOf(pc));
}

Finding make(Motif m, const QString &text)
{
    Finding f;
    f.motif = m;
    f.text = text;
    return f;
}

Finding mateMotif(const Position &after, Move m)
{
    const Color mover = ~after.sideToMove();
    const Color victim = after.sideToMove();
    const int k = after.kingSquare(victim);
    const PieceType t = typeOf(after.pieceAt(m.to()));
    if (k == NoSquare)
        return {};
    const Bitboard around = attacks::king(k);
    if (t == Knight && (around & ~after.occupancy(victim)) == 0)
        return make(Motif::SmotheredMate, tr("That is a <b>smothered mate</b>: the king is walled in by its own pieces."));
    const int back = victim == White ? 0 : 7;
    if ((t == Rook || t == Queen) && rankOf(k) == back && rankOf(m.to()) == back) {
        const int ahead = victim == White ? 1 : 6;
        Bitboard front = 0;
        for (Bitboard b = around; b;) {
            const int sq = popLsb(b);
            if (rankOf(sq) == ahead)
                front |= squareBB(sq);
        }
        if (front && (front & ~after.occupancy(victim)) == 0)
            return make(Motif::BackRankMate, tr("That is a <b>back rank mate</b>: the king is locked in behind its own pawns."));
    }
    Q_UNUSED(mover);
    return {};
}

} // namespace

QString name(Motif m)
{
    switch (m) {
    case Motif::Fork: return tr("fork");
    case Motif::DoubleAttack: return tr("double attack");
    case Motif::Pin: return tr("pin");
    case Motif::Skewer: return tr("skewer");
    case Motif::DiscoveredCheck: return tr("discovered check");
    case Motif::DoubleCheck: return tr("double check");
    case Motif::DiscoveredAttack: return tr("discovered attack");
    case Motif::SmotheredMate: return tr("smothered mate");
    case Motif::BackRankMate: return tr("back rank mate");
    default: return QString();
    }
}

Finding analyse(const Position &pos, Move m)
{
    if (m.isNull() || !pos.isLegal(m))
        return {};
    const Color us = pos.sideToMove();
    const Color them = ~us;
    const Position after = pos.after(m);
    const int to = m.to();
    const PieceType t = typeOf(after.pieceAt(to));

    if (after.isCheckmate()) {
        const Finding f = mateMotif(after, m);
        if (f.motif != Motif::None)
            return f;
    }

    const int k = after.kingSquare(them);
    if (k != NoSquare && after.inCheck()) {
        const Bitboard checkers = attackersOf(after, k, us);
        if (popCount(checkers) >= 2)
            return make(Motif::DoubleCheck, tr("That is a <b>double check</b>: two pieces give check at once, only a king move helps."));
        if (!(checkers & squareBB(to))) {
            const int checker = lsb(checkers);
            return make(Motif::DiscoveredCheck, tr("That is a <b>discovered check</b>: %1 moves out of the way and %2 gives check.")
                                                    .arg(subject(t), object(typeOf(after.pieceAt(checker)))));
        }
    }

    const bool safe = !hanging(after, to);

    // fork / double attack
    if (safe && t != King) {
        QList<PieceType> targets;
        for (Bitboard b = attacksFrom(after, to) & after.occupancy(them); b;) {
            const int sq = popLsb(b);
            if (worthy(after, sq, t))
                targets << typeOf(after.pieceAt(sq));
        }
        if (targets.size() >= 2) {
            std::sort(targets.begin(), targets.end(), [](PieceType a, PieceType b) { return value(a) > value(b); });
            if (t == Knight || t == Pawn)
                return make(Motif::Fork, tr("That is a <b>fork</b>: %1 attacks %2 at the same time.").arg(subject(t), list(targets)));
            return make(Motif::DoubleAttack, tr("That is a <b>double attack</b>: %1 attacks %2 at the same time.").arg(subject(t), list(targets)));
        }
    }

    // pin and skewer: look along the lines of a long-range piece
    if (safe && (t == Bishop || t == Rook || t == Queen)) {
        static const int dirs[8][2] = { { 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (int d = 0; d < 8; ++d) {
            if ((t == Bishop && d >= 4) || (t == Rook && d < 4))
                continue;
            int first = NoSquare;
            int f = fileOf(to), r = rankOf(to);
            while (true) {
                f += dirs[d][0];
                r += dirs[d][1];
                if (f < 0 || f > 7 || r < 0 || r > 7)
                    break;
                const int sq = makeSquare(f, r);
                const Piece pc = after.pieceAt(sq);
                if (pc == NoPiece)
                    continue;
                if (colorOf(pc) != them)
                    break;
                if (first == NoSquare) {
                    first = sq;
                    continue;
                }
                const PieceType front = typeOf(after.pieceAt(first));
                const PieceType back = typeOf(pc);
                if (front != King && value(back) > value(front) && (back == King || value(back) > value(t)))
                    return make(Motif::Pin, tr("That is a <b>pin</b>: %1 is %2.").arg(subject(front), pinnedTo(back)));
                if ((front == King || (value(front) > value(back) && value(front) >= 5)) && value(back) >= 3
                    && (value(back) >= value(t) || !attackersOf(after, sq, them)))
                    return make(Motif::Skewer, tr("That is a <b>skewer</b>: %1 has to move away, and %2 behind it is lost.")
                                                   .arg(subject(front), subject(back)));
                break;
            }
        }
    }

    // discovered attack: moving away uncovers an attack of another piece
    {
        Bitboard ownSliders = (after.pieces(us, Bishop) | after.pieces(us, Rook) | after.pieces(us, Queen)) & ~squareBB(to);
        const bool ownThreat = after.inCheck() || [&] {
            for (Bitboard b = attacksFrom(after, to) & after.occupancy(them); b;) {
                const int sq = popLsb(b);
                if (worthy(after, sq, t))
                    return true;
            }
            return false;
        }();
        while (ownThreat && ownSliders) {
            const int s = popLsb(ownSliders);
            const PieceType st = typeOf(after.pieceAt(s));
            const Bitboard fresh = attacksFrom(after, s) & ~attacksFrom(pos, s) & after.occupancy(them) & ~squareBB(k);
            for (Bitboard b = fresh; b;) {
                const int sq = popLsb(b);
                if (worthy(after, sq, st) && sq != to)
                    return make(Motif::DiscoveredAttack, tr("That is a <b>discovered attack</b>: %1 moves away, and suddenly %2 attacks %3.")
                                                             .arg(subject(t), subject(st), object(typeOf(after.pieceAt(sq)))));
            }
        }
    }
    return {};
}

Finding analyseLine(const Position &pos, const QStringList &uci, int maxPlies)
{
    if (uci.isEmpty())
        return {};
    const Move first = parseUci(pos, uci.constFirst());
    Finding f = analyse(pos, first);
    if (f.motif != Motif::None)
        return f;
    // a mate at the end of the line
    Position p = pos;
    for (int i = 0; i < uci.size() && i < maxPlies; ++i) {
        const Move m = parseUci(p, uci.at(i));
        if (m.isNull())
            break;
        const Position next = p.after(m);
        if (next.isCheckmate())
            return mateMotif(next, m);
        p = next;
    }
    return {};
}

} // namespace tactics
