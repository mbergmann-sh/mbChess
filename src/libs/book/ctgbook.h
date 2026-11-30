// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - reads ChessBase opening books (.ctg with .cto and .ctb next to it), as made by
// ChessBase, Fritz and others. The format is not published; this reader follows the
// description by Steinar H. Gunderson (remoteglot) and the work of jja and cbvault.
//
// A book stores every position as if White were to move (positions with Black to move
// are turned around), and without castling rights also mirrored so that the king stands
// on the e-h side. Each position has its book moves with a move symbol, and statistics
// (games, wins, draws, losses, ratings, "main move"/"don't play" marks).
//
// The books are big (several hundred MB); the files are mapped into memory, not read.
#pragma once

#include <chesscore/position.h>

#include <QByteArray>
#include <QString>
#include <QVector>

#include <functional>
#include <memory>

namespace mbc::book {

struct CtgStats
{
    int games = 0;    // games that reached the position
    int wins = 0;     // ... won by the side to move there
    int losses = 0;   // ... lost by the side to move there
    int draws = 0;
    int ratedGames = 0;
    qint64 ratingSum = 0; // ratings of the side to move
    bool mainMove = false; // the move leading here is marked "main move" (green)
    bool dontPlay = false; // the move leading here is marked "don't play" (red)
    int evaluation = 0;    // NAG of the position evaluation (14 = +=, ...), 0 = none
    int results() const { return wins + losses + draws; }
};

struct CtgMove
{
    Move move;
    int nag = 0;       // move symbol: 1 !, 2 ?, 3 !!, 4 ??, 5 !?, 6 ?!
    CtgStats after;    // statistics of the position after the move
    bool found = false; // the position after the move is in the book
    // Results from the point of view of the side that plays the move.
    int games() const { return after.results(); }
    int moverWins() const { return after.losses; }
    int moverLosses() const { return after.wins; }
    int perMille() const; // score of the moving side, -1 without games
    int weight() const;   // for choosing a move; 0 = never play it
};

class CtgBook
{
public:
    CtgBook();
    ~CtgBook();
    CtgBook(const CtgBook &) = delete;
    CtgBook &operator=(const CtgBook &) = delete;

    // `path` is the .ctg file; .cto and .ctb must lie next to it.
    bool open(const QString &path, QString *error = nullptr);
    void close();
    bool isOpen() const;
    QString path() const;
    int pageCount() const;

    // The book moves of a position (legal ones only), best weight first. Empty if the
    // position is not in the book.
    QVector<CtgMove> moves(const Position &pos) const;
    // The statistics of the position itself; false if it is not in the book.
    bool stats(const Position &pos, CtgStats *stats) const;
    bool contains(const Position &pos) const;

    // The CTG encoding of a position (header byte first), for tests.
    static QByteArray encode(const Position &pos);
    static quint32 hash(const QByteArray &encoded);

private:
    struct Data;
    // Pointer to the moves block (length byte first) of an encoded position, or null.
    const uchar *find(const QByteArray &encoded) const;
    std::unique_ptr<Data> d;
};

// Converts a CTG book to a PolyGlot book (.bin). Walks the book from the start position
// up to `maxPlies` half moves; moves with weight 0 ("don't play", "?", "??", "?!") are left
// out. `progress` gets the positions done and may return false to cancel.
struct CtgConvertResult
{
    int positions = 0;
    int entries = 0;
    bool cancelled = false;
};
bool convertCtgToPolyglot(const QString &ctgPath, const QString &binPath, int maxPlies,
                          CtgConvertResult *result, QString *error,
                          const std::function<bool(int positions)> &progress = {});

} // namespace mbc::book
