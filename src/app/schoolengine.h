// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - chess school: the opponent's moves without a UCI engine.
//
//  - search(): a small alpha-beta search (material, pawn advance, active kings) for the
//    pawns that run away, the defence against a mate without a fixed length, games
//    when no engine is installed and so on. Fast enough on a phone.
//  - raceMove(): for the walking exercises: the opponent's king keeps a piece away from
//    its target squares (or walks to squares it must not reach), with a look at the
//    user's best reply. Distances are counted in moves over the free squares.
//  - kpkMove(): king and pawn against king with the exact table (chesscore/kpk).
#pragma once

#include <chesscore/move.h>
#include <chesscore/position.h>

#include <QSet>
#include <QVector>

namespace school {

// The best move of the side to move. history: hashes of earlier positions (a repetition
// counts as a draw). pawnRace: the pawns' advance counts much more (pawns that run).
mbc::Move search(const mbc::Position &pos, const QSet<quint64> &history, int timeMs, int maxDepth = 6,
                 bool pawnRace = false);

// Moves of the piece on racer to the nearest of targets (0: it is there), -1: it cannot
// get there. Squares attacked by the other side are avoided (by a king always, by other
// pieces unless they are protected).
int distance(const mbc::Position &pos, int racer, const QVector<int> &targets);

// The side to move: keeps the piece on racer away from targets (moverIsRacer false) or
// brings its own piece on racer there (true).
mbc::Move raceMove(const mbc::Position &pos, int racer, const QVector<int> &targets, bool moverIsRacer,
                   const QSet<quint64> &history);

// King and pawn against king: a move that keeps the result for the side to move (the
// win for the pawn's side, the draw for the other one), else the most stubborn one.
// Null move if the position is not K+P vs K.
mbc::Move kpkMove(const mbc::Position &pos, const QSet<quint64> &history);

} // namespace school
