// SPDX-License-Identifier: GPL-3.0-or-later
#include "schoolengine.h"

#include <chesscore/attacks.h>
#include <chesscore/kpk.h>

#include <QElapsedTimer>
#include <QRandomGenerator>

#include <algorithm>
#include <climits>

using namespace mbc;

namespace school {

namespace {

constexpr int kMate = 30000;
const int kValue[6] = { 100, 320, 330, 500, 900, 0 };

int centerDistance(int sq)
{
    const int f = fileOf(sq), r = rankOf(sq);
    return qMax(qAbs(2 * f - 7), qAbs(2 * r - 7)) / 2;   // 0 (centre) .. 3 (edge)
}

int kingDistance(int a, int b)
{
    return qMax(qAbs(fileOf(a) - fileOf(b)), qAbs(rankOf(a) - rankOf(b)));
}

// From the point of view of the side to move.
int evaluate(const Position &pos, bool pawnRace)
{
    int score[2] = { 0, 0 };
    int material[2] = { 0, 0 };
    for (int sq = 0; sq < 64; ++sq) {
        const Piece pc = pos.pieceAt(sq);
        if (pc == NoPiece)
            continue;
        const Color c = colorOf(pc);
        const PieceType t = typeOf(pc);
        material[c] += kValue[t];
        score[c] += kValue[t];
        switch (t) {
        case Pawn: {
            const int adv = c == White ? rankOf(sq) - 1 : 6 - rankOf(sq);   // 0..5
            score[c] += (pawnRace ? 12 : 4) * adv * adv;
            break;
        }
        case Knight:
        case Bishop:
            score[c] += 10 * (3 - centerDistance(sq));
            break;
        default:
            break;
        }
    }
    for (int c = 0; c < 2; ++c) {
        const int k = pos.kingSquare(Color(c));
        if (k == NoSquare)
            continue;
        const bool endgame = material[c ^ 1] < 1400;
        if (endgame) {
            score[c] += 12 * (3 - centerDistance(k));
            // the side that is far ahead brings its king to the other one
            const int ok = pos.kingSquare(Color(c ^ 1));
            if (ok != NoSquare && material[c] > material[c ^ 1] + 300)
                score[c] += 8 * (7 - kingDistance(k, ok)) + 10 * centerDistance(ok);
        }
    }
    const Color us = pos.sideToMove();
    return score[us] - score[~us];
}

struct Searcher
{
    const QSet<quint64> *history;
    QSet<quint64> path;
    bool pawnRace;
    QElapsedTimer clock;
    int timeMs;
    bool stopped = false;
    qint64 nodes = 0;

    bool timeUp()
    {
        if ((++nodes & 1023) == 0 && clock.elapsed() > timeMs)
            stopped = true;
        return stopped;
    }

    int quiesce(const Position &pos, int alpha, int beta, int ply)
    {
        if (timeUp())
            return 0;
        const int stand = evaluate(pos, pawnRace);
        if (stand >= beta)
            return stand;
        alpha = qMax(alpha, stand);
        if (ply > 12)
            return stand;
        MoveList moves = pos.legalMoves();
        for (const Move &m : moves) {
            if (!pos.isCapture(m) && !m.isPromotion())
                continue;
            const int v = -quiesce(pos.after(m), -beta, -alpha, ply + 1);
            if (stopped)
                return 0;
            if (v >= beta)
                return v;
            alpha = qMax(alpha, v);
        }
        return alpha;
    }

    int order(const Position &pos, Move m) const
    {
        int s = 0;
        const Piece victim = pos.pieceAt(m.to());
        if (victim != NoPiece)
            s += 10 * kValue[typeOf(victim)] - kValue[typeOf(pos.pieceAt(m.from()))] / 10;
        if (m.isPromotion())
            s += 8000;
        return s;
    }

    int negamax(const Position &pos, int depth, int alpha, int beta, int ply, Move *best)
    {
        if (timeUp())
            return 0;
        if (ply > 0 && (history->contains(pos.hash()) || path.contains(pos.hash())))
            return 0;
        MoveList moves = pos.legalMoves();
        if (moves.empty())
            return pos.inCheck() ? -kMate + ply : 0;
        if (pos.isInsufficientMaterial() || pos.isFiftyMoveDraw())
            return 0;
        if (depth <= 0)
            return quiesce(pos, alpha, beta, ply);
        std::stable_sort(moves.begin(), moves.end(), [&](Move a, Move b) { return order(pos, a) > order(pos, b); });
        if (best && !best->isNull()) {
            auto it = std::find(moves.begin(), moves.end(), *best);
            if (it != moves.end())
                std::rotate(moves.begin(), it, it + 1);
        }
        path.insert(pos.hash());
        int bestValue = -kMate - 1;
        Move bestMove;
        for (const Move &m : moves) {
            const Position next = pos.after(m);
            const int ext = next.inCheck() ? 1 : 0;
            const int v = -negamax(next, depth - 1 + (ply < 6 ? ext : 0), -beta, -alpha, ply + 1, nullptr);
            if (stopped)
                break;
            if (v > bestValue) {
                bestValue = v;
                bestMove = m;
            }
            alpha = qMax(alpha, v);
            if (alpha >= beta)
                break;
        }
        path.remove(pos.hash());
        if (best && !stopped)
            *best = bestMove;
        return bestValue;
    }
};

} // namespace

Move search(const Position &pos, const QSet<quint64> &history, int timeMs, int maxDepth, bool pawnRace)
{
    const MoveList moves = pos.legalMoves();
    if (moves.empty())
        return Move();
    if (moves.size() == 1)
        return moves.front();
    Searcher s;
    s.history = &history;
    s.pawnRace = pawnRace;
    s.timeMs = timeMs;
    s.clock.start();
    Move best;
    for (int depth = 1; depth <= maxDepth; ++depth) {
        Move m = best;
        const int v = s.negamax(pos, depth, -kMate - 1, kMate + 1, 0, &m);
        if (s.stopped)
            break;
        best = m;
        if (qAbs(v) > kMate - 100)
            break;
        if (s.clock.elapsed() * 3 > timeMs)
            break;
    }
    return best.isNull() ? moves.front() : best;
}

int distance(const Position &pos, int racer, const QVector<int> &targets)
{
    if (racer == NoSquare)
        return -1;
    const Piece pc = pos.pieceAt(racer);
    if (pc == NoPiece)
        return -1;
    const Color c = colorOf(pc);
    const PieceType t = typeOf(pc);
    QVector<bool> isTarget(64, false);
    for (int sq : targets)
        isTarget[sq] = true;
    if (isTarget[racer])
        return 0;

    // forbidden squares
    Position empty = pos;            // the racer removed, so that it does not shield squares
    empty.setPiece(racer, NoPiece);
    QVector<bool> forbidden(64, false);
    for (int sq = 0; sq < 64; ++sq) {
        const Piece there = pos.pieceAt(sq);
        if (there != NoPiece && colorOf(there) == c && sq != racer) {
            forbidden[sq] = true;    // own pieces block
            continue;
        }
        if (!empty.isSquareAttacked(sq, ~c))
            continue;
        if (t == King || !empty.isSquareAttacked(sq, c))
            forbidden[sq] = true;
    }
    const Bitboard occ = pos.occupancy() & ~squareBB(racer);
    QVector<int> dist(64, -1);
    QVector<int> queue { racer };
    dist[racer] = 0;
    for (int i = 0; i < queue.size(); ++i) {
        const int from = queue.at(i);
        Bitboard to = 0;
        switch (t) {
        case Knight: to = attacks::knight(from); break;
        case Bishop: to = attacks::bishop(from, occ); break;
        case Rook: to = attacks::rook(from, occ); break;
        case Queen: to = attacks::queen(from, occ); break;
        case King: to = attacks::king(from); break;
        case Pawn: {
            const int step = c == White ? 8 : -8;
            const int one = from + step;
            if (one >= 0 && one < 64 && pos.pieceAt(one) == NoPiece) {
                to |= squareBB(one);
                const int startRank = c == White ? 1 : 6;
                if (rankOf(from) == startRank && pos.pieceAt(one + step) == NoPiece)
                    to |= squareBB(one + step);
            }
            break;
        }
        default: break;
        }
        while (to) {
            const int sq = popLsb(to);
            if (dist[sq] >= 0 || forbidden[sq])
                continue;
            dist[sq] = dist[from] + 1;
            if (isTarget[sq])
                return dist[sq];
            queue.append(sq);
        }
    }
    return -1;
}

Move raceMove(const Position &pos, int racer, const QVector<int> &targets, bool moverIsRacer,
              const QSet<quint64> &history)
{
    const MoveList moves = pos.legalMoves();
    if (moves.empty())
        return Move();
    constexpr int kFar = 99;
    auto dist = [&](const Position &p, int sq) {
        const int d = distance(p, sq, targets);
        return d < 0 ? kFar : d;
    };
    Move best;
    int bestScore = INT_MIN;
    for (const Move &m : moves) {
        const Position p1 = pos.after(m);
        int r1 = racer;
        if (moverIsRacer && m.from() == racer)
            r1 = m.to();
        if (!moverIsRacer && m.to() == racer)
            r1 = NoSquare;          // the piece is taken
        if (moverIsRacer && targets.contains(r1))
            return m;               // there
        if (!moverIsRacer && targets.contains(m.to()) && m.to() != racer)
            continue;               // the defender does not sit on the targets
        int worst = moverIsRacer ? -1 : kFar + 1;
        const MoveList replies = p1.legalMoves();
        for (const Move &r : replies) {
            const Position p2 = p1.after(r);
            int r2 = r1;
            if (!moverIsRacer && r.from() == r1)
                r2 = r.to();
            if (moverIsRacer && r.to() == r1)
                r2 = NoSquare;
            const int d = r2 == NoSquare ? kFar : dist(p2, r2);
            if (moverIsRacer)
                worst = qMax(worst, d);
            else
                worst = qMin(worst, d);
        }
        if (replies.empty())
            worst = r1 == NoSquare ? kFar : dist(p1, r1);
        int score = (moverIsRacer ? -worst : worst) * 100;
        // material: do not give away pieces
        int ours = 0, theirs = 0;
        for (int sq = 0; sq < 64; ++sq) {
            const Piece pc = p1.pieceAt(sq);
            if (pc == NoPiece)
                continue;
            (colorOf(pc) == pos.sideToMove() ? ours : theirs) += kValue[typeOf(pc)];
        }
        score += (ours - theirs) / 10;
        // stay near the targets (defender) / the racer
        const int k = p1.kingSquare(pos.sideToMove());
        if (k != NoSquare && !targets.isEmpty()) {
            int near = 9;
            for (int t : targets)
                near = qMin(near, kingDistance(k, t));
            score -= near * 3;
        }
        if (history.contains(p1.hash()))
            score -= 1;
        score = score * 4 + int(QRandomGenerator::global()->bounded(3));   // a little variety
        if (score > bestScore) {
            bestScore = score;
            best = m;
        }
    }
    return best.isNull() ? moves.front() : best;
}

Move kpkMove(const Position &pos, const QSet<quint64> &history)
{
    if (kpk::probe(pos) == kpk::Result::Unknown)
        return Move();
    const Color strong = kpk::strongSide(pos);
    const bool weAreStrong = pos.sideToMove() == strong;
    const MoveList moves = pos.legalMoves();
    if (moves.empty())
        return Move();
    int pawn = NoSquare;
    for (int sq = 0; sq < 64; ++sq)
        if (typeOf(pos.pieceAt(sq)) == Pawn)
            pawn = sq;
    const int queening = makeSquare(fileOf(pawn), strong == White ? 7 : 0);
    Move best;
    int bestScore = INT_MIN;
    for (const Move &m : moves) {
        const Position p = pos.after(m);
        int score = 0;
        const kpk::Result r = kpk::probe(p);
        if (weAreStrong) {
            if (m.isPromotion()) {
                score = 100000;      // the pawn queens: keep it simple
            } else {
                score = r == kpk::Result::Win ? 10000 : 0;
                int pw = NoSquare;
                for (int sq = 0; sq < 64; ++sq)
                    if (typeOf(p.pieceAt(sq)) == Pawn)
                        pw = sq;
                if (pw == NoSquare)
                    score = -10000;   // the pawn is lost
                else {
                    const int adv = strong == White ? rankOf(pw) : 7 - rankOf(pw);
                    score += adv * 20;
                    // the king in front of its pawn
                    const int k = p.kingSquare(strong);
                    score -= 6 * kingDistance(k, queening);
                    score -= 4 * kingDistance(k, pw);
                }
            }
        } else {
            if (r == kpk::Result::Draw || r == kpk::Result::Unknown)   // Unknown: the pawn is taken
                score = 10000;
            if (m.to() == pawn)
                score += 5000;
            const int k = p.kingSquare(~strong);
            score -= 5 * kingDistance(k, queening);
        }
        if (history.contains(p.hash()))
            score -= weAreStrong ? 30 : 0;
        score = score * 4 + int(QRandomGenerator::global()->bounded(3));
        if (score > bestScore) {
            bestScore = score;
            best = m;
        }
    }
    return best;
}

} // namespace school
