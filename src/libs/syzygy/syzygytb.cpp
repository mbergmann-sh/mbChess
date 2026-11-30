// SPDX-License-Identifier: GPL-3.0-or-later
#include "syzygytb.h"

#include "fathom/tbprobe.h"

#include <QDir>
#include <QMutex>
#include <QMutexLocker>

#include <algorithm>

namespace mbc::syzygy {

namespace {

QMutex &mutex()
{
    static QMutex m;
    return m;
}

QString g_folder;
bool g_open = false;

struct Boards
{
    uint64_t white, black, kings, queens, rooks, bishops, knights, pawns;
};

Boards boards(const Position &pos)
{
    Boards b;
    b.white = pos.occupancy(White);
    b.black = pos.occupancy(Black);
    auto both = [&](PieceType t) { return pos.pieces(White, t) | pos.pieces(Black, t); };
    b.kings = both(King);
    b.queens = both(Queen);
    b.rooks = both(Rook);
    b.bishops = both(Bishop);
    b.knights = both(Knight);
    b.pawns = both(Pawn);
    return b;
}

int fromFathom(unsigned wdl)
{
    switch (wdl) {
    case TB_LOSS: return Loss;
    case TB_BLESSED_LOSS: return BlessedLoss;
    case TB_CURSED_WIN: return CursedWin;
    case TB_WIN: return Win;
    default: return Draw;
    }
}

unsigned epSquare(const Position &pos)
{
    const int ep = pos.enPassantSquare();
    return ep == NoSquare ? 0u : unsigned(ep);
}

} // namespace

int open(const QString &path)
{
    QMutexLocker lock(&mutex());
    const QString f = QDir::cleanPath(path);
    if (g_open && f == g_folder)
        return int(TB_LARGEST);
    if (g_open) {
        tb_free();
        g_open = false;
    }
    g_folder = f;
    if (f.isEmpty() || !QDir(f).exists())
        return 0;
    const QByteArray native = QDir::toNativeSeparators(f).toLocal8Bit();
    if (!tb_init(native.constData()))
        return 0;
    g_open = TB_LARGEST > 0;
    return int(TB_LARGEST);
}

void close()
{
    QMutexLocker lock(&mutex());
    if (g_open)
        tb_free();
    g_open = false;
    g_folder.clear();
}

int largest()
{
    QMutexLocker lock(&mutex());
    return g_open ? int(TB_LARGEST) : 0;
}

QString folder()
{
    QMutexLocker lock(&mutex());
    return g_folder;
}

bool canProbe(const Position &pos)
{
    const int n = largest();
    return n > 0 && popCount(pos.occupancy()) <= n && pos.castlingRights() == NoCastling
        && pos.kingSquare(White) != NoSquare && pos.kingSquare(Black) != NoSquare;
}

bool probeWdl(const Position &pos, int *wdl)
{
    if (!canProbe(pos))
        return false;
    if (pos.legalMoves().empty()) {
        *wdl = pos.inCheck() ? Loss : Draw;
        return true;
    }
    QMutexLocker lock(&mutex());
    const Boards b = boards(pos);
    // the WDL tables know nothing of the 50-move counter: probe as if it were 0
    const unsigned r = tb_probe_wdl(b.white, b.black, b.kings, b.queens, b.rooks, b.bishops, b.knights,
                                    b.pawns, 0, 0, epSquare(pos), pos.sideToMove() == White);
    if (r == TB_RESULT_FAILED)
        return false;
    *wdl = fromFathom(r);
    return true;
}

bool probeRoot(const Position &pos, QVector<MoveResult> *moves, int *wdl, int *dtz)
{
    moves->clear();
    if (!canProbe(pos))
        return false;
    const MoveList legal = pos.legalMoves();
    if (legal.empty()) {
        if (wdl)
            *wdl = pos.inCheck() ? Loss : Draw;
        if (dtz)
            *dtz = 0;
        return true;
    }
    QMutexLocker lock(&mutex());
    const Boards b = boards(pos);
    unsigned results[TB_MAX_MOVES];
    const unsigned r = tb_probe_root(b.white, b.black, b.kings, b.queens, b.rooks, b.bishops, b.knights,
                                     b.pawns, unsigned(pos.halfmoveClock()), 0, epSquare(pos),
                                     pos.sideToMove() == White, results);
    if (r == TB_RESULT_FAILED)
        return false;
    if (wdl)
        *wdl = fromFathom(TB_GET_WDL(r));
    if (dtz)
        *dtz = int(TB_GET_DTZ(r));
    for (int i = 0; i < TB_MAX_MOVES && results[i] != TB_RESULT_FAILED; ++i) {
        const unsigned res = results[i];
        const int from = int(TB_GET_FROM(res));
        const int to = int(TB_GET_TO(res));
        PieceType promo = NoPieceType;
        switch (TB_GET_PROMOTES(res)) {
        case TB_PROMOTES_QUEEN: promo = Queen; break;
        case TB_PROMOTES_ROOK: promo = Rook; break;
        case TB_PROMOTES_BISHOP: promo = Bishop; break;
        case TB_PROMOTES_KNIGHT: promo = Knight; break;
        default: break;
        }
        for (const Move m : legal) {
            if (m.from() == from && m.to() == to && m.promotion() == promo) {
                MoveResult mr;
                mr.move = m;
                // Fathom gives the result from the view of the side making the move
                mr.wdl = fromFathom(TB_GET_WDL(res));
                mr.dtz = int(TB_GET_DTZ(res));
                moves->append(mr);
                break;
            }
        }
    }
    // best first: higher WDL; among wins the faster (smaller DTZ), among losses the slower
    std::stable_sort(moves->begin(), moves->end(), [](const MoveResult &a, const MoveResult &c) {
        if (a.wdl != c.wdl)
            return a.wdl > c.wdl;
        if (a.wdl > 0)
            return a.dtz < c.dtz;
        if (a.wdl < 0)
            return a.dtz > c.dtz;
        return false;
    });
    return true;
}

QString wdlKey(int wdl)
{
    switch (wdl) {
    case Win: return QStringLiteral("win");
    case CursedWin: return QStringLiteral("cursed-win");
    case BlessedLoss: return QStringLiteral("blessed-loss");
    case Loss: return QStringLiteral("loss");
    default: return QStringLiteral("draw");
    }
}

} // namespace mbc::syzygy
