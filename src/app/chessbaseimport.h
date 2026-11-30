// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - ChessBase files in the GUI: opening books (.ctg) are converted to PolyGlot
// books (.bin), databases (.cbh) to PGN. The work runs in a background thread with a
// progress dialog. Opening a .cbh with "Open game" converts it once into a cache.
#pragma once

#include <QString>

class QWidget;

namespace chessbaseimport {

// File > ChessBase book to PolyGlot...: asks for the .ctg and the target (default: the
// folder "Openings"). Returns the written .bin or an empty string.
QString convertBook(QWidget *parent);

// File > ChessBase database to PGN...: asks for the .cbh and the target (default: the
// folder "Chessbooks"). Returns the written .pgn or an empty string.
QString convertDatabase(QWidget *parent);

// A PGN copy of a ChessBase database in the cache, made if needed (with a progress
// dialog). Empty if it failed or was cancelled.
QString cachedPgn(QWidget *parent, const QString &cbhPath);

// For background work without a dialog (chessbooks): the cache file a database would
// get, and the conversion itself. Thread safe.
QString cacheFileFor(const QString &cbhPath);
bool convertToCache(const QString &cbhPath, QString *error);
// true for such a cache copy (it is not edited: it would be made again from the .cbh).
bool isCacheFile(const QString &pgnPath);

} // namespace chessbaseimport
