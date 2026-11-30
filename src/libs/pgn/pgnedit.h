// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - editing PGN databases: delete and replace games, find duplicates, find
// games that reach a position. Unchanged games are copied byte for byte; the old file
// is kept as <file>.bak.
#pragma once

#include "pgnindex.h"

#include <chesscore/game.h>
#include <chesscore/position.h>

#include <QHash>
#include <QSet>
#include <QString>
#include <QVector>

#include <functional>

namespace mbc::pgn {

// Progress: (done, total); return false to cancel.
using EditProgress = std::function<bool(qint64, qint64)>;

// Writes the indexed file anew without the games in `remove` and with the games in
// `replace` (index -> game) written in their place. The old file becomes <file>.bak.
bool rewriteDatabase(const PgnIndex &index, const QSet<int> &remove, const QHash<int, Game> &replace,
                     QString *error);

// Groups of games with the same players, date, result and moves (main line); each group
// is sorted, the first game of a group is the one to keep. Empty if cancelled.
QVector<QVector<int>> findDuplicates(const PgnIndex &index, const EditProgress &progress = EditProgress(),
                                     bool *cancelled = nullptr);

// Games whose main line reaches the position (pieces and side to move; castling and
// en passant rights are not compared). Empty if cancelled.
QVector<int> searchPosition(const PgnIndex &index, const Position &position,
                            const EditProgress &progress = EditProgress(), bool *cancelled = nullptr);

// Pieces and side to move only (the first two FEN fields).
QString positionKey(const Position &position);

} // namespace mbc::pgn
