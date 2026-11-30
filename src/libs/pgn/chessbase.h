// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - reads ChessBase databases in the classic format (.cbh with .cbg, .cba, .cbp,
// .cbt, .cbc, .cbs and others next to it). Read only: games become mbc::Game objects with
// variations, comments, move symbols and the coloured squares and arrows (as [%csl] and
// [%cal] in the comments, like ChessBase writes them to PGN).
//
// The format is not published. This reader follows the reverse engineered description
// as implemented in cbvault (MIT, github.com/itshak/cbvault) and its ancestors
// oschess-cb-bridge and cbh2pgn. Chess960 games and the newer .2cbh format are not read.
#pragma once

#include <chesscore/game.h>

#include <QString>

#include <functional>
#include <memory>

namespace mbc::chessbase {

class Database
{
public:
    Database();
    ~Database();
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    // `path` is the .cbh file; the other files must lie next to it.
    bool open(const QString &path, QString *error = nullptr);
    void close();
    bool isOpen() const;
    // Number of records (games, deleted games and texts), ids 1..count.
    int count() const;
    // Language of the comments to take when a game has them in several languages:
    // "de" or "en" (default "de").
    void setLanguage(const QString &iso);

    enum class Status { Ok, Skipped, Damaged };
    // Reads game `id`. Skipped: deleted game, text or Chess960 game (nothing in *game).
    // Damaged: the game is read up to the first problem (described in *error).
    Status readGame(int id, Game *game, QString *error = nullptr) const;

private:
    struct Data;
    std::unique_ptr<Data> d;
};

struct ConvertResult
{
    int games = 0;     // written
    int skipped = 0;   // deleted, texts, Chess960
    int damaged = 0;   // written up to a problem
    bool cancelled = false;
};

// Writes all games of a ChessBase database to a PGN file (UTF-8). `progress` gets the
// records done and their number and may return false to cancel.
bool convertToPgn(const QString &cbhPath, const QString &pgnPath, ConvertResult *result, QString *error,
                  const std::function<bool(int done, int total)> &progress = {},
                  const QString &language = QStringLiteral("de"));

} // namespace mbc::chessbase
