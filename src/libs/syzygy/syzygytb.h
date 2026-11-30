// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - Syzygy endgame tablebases probed by the program itself (Fathom): exact
// win/draw/loss and distance to zeroing for positions with few pieces. Used by the
// analysis display, the opening tree and the game analysis; the engines read the same
// files on their own (option SyzygyPath).
#pragma once

#include <chesscore/position.h>

#include <QString>
#include <QVector>

namespace mbc::syzygy {

// Opens the tables in this folder (empty: closes them). Returns the largest number of
// pieces with tables (0: none found). Cheap if the folder did not change.
int open(const QString &folder);
void close();
int largest();                 // 0 when no tables are open
QString folder();

// Win/draw/loss from the side to move's view: 2 win, 1 win but 50-move draw ("cursed"),
// 0 draw, -1 loss but saved by the 50-move rule, -2 loss.
enum Wdl { Loss = -2, BlessedLoss = -1, Draw = 0, CursedWin = 1, Win = 2 };

// Can this position be probed (pieces <= largest(), no castling rights)?
bool canProbe(const Position &pos);
bool probeWdl(const Position &pos, int *wdl);

struct MoveResult
{
    Move move;
    int wdl = 0;       // from the view of the side that makes the move
    int dtz = 0;       // plies to the next capture or pawn move after this move (0: unknown)
};

// All legal moves with their results (needs the DTZ tables for dtz), best first.
// *wdl / *dtz: the position itself (side to move's view).
bool probeRoot(const Position &pos, QVector<MoveResult> *moves, int *wdl = nullptr, int *dtz = nullptr);

// "Gewinn" / "Remis" ... in the GUI language (translated in the app).
QString wdlKey(int wdl);

} // namespace mbc::syzygy
