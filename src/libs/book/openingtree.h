// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - opening tree ("explorer"): which moves were played in a position in the
// user's game databases, how often, with which results and at what average rating.
// Built from PGN files (games from the normal start position, first plies only).
#pragma once

#include <chesscore/position.h>

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QVector>

#include <functional>

namespace mbc::book {

struct TreeMove
{
    Move move;
    int games = 0;
    int whiteWins = 0;
    int draws = 0;
    int blackWins = 0;
    int averageElo = 0;   // of the player who made the move (0: no ratings)
    int lastYear = 0;     // latest year the move was played (0: unknown)

    double score(Color mover) const   // expected score of the side making the move, 0..1
    {
        if (games == 0)
            return 0.5;
        const double w = mover == White ? whiteWins : blackWins;
        return (w + 0.5 * draws) / games;
    }
};

class OpeningTree
{
public:
    void setMaxPly(int plies) { m_maxPly = plies; }
    int maxPly() const { return m_maxPly; }

    // progress(bytes read, file size) returns false to cancel.
    bool addPgnFile(const QString &path, QString *error = nullptr,
                    const std::function<bool(qint64, qint64)> &progress = {});
    void addPgnText(const QByteArray &text);
    void clear();

    int gameCount() const { return m_games; }
    int entryCount() const { return int(m_tree.size()); }
    bool isEmpty() const { return m_tree.isEmpty(); }

    // Moves played in this position, most played first.
    QVector<TreeMove> moves(const Position &pos) const;
    // Games that reached this position (sum over its moves, plus games that ended there).
    int gamesThrough(const Position &pos) const;

private:
    // one entry per (position, move): small, because a big database has millions
    struct Stat
    {
        quint32 games = 0, white = 0, draws = 0, black = 0;
        quint32 eloSum = 0;        // sum of the movers' ratings (up to ~1.4 million games of 3000)
        quint32 eloCount = 0;
        quint16 lastYear = 0;
    };
    static quint16 encode(Move m);
    static quint64 key(quint64 positionHash, quint16 move);
    void addLine(const QByteArray &line);
    void finishGame();

    int m_maxPly = 40;
    int m_games = 0;
    QHash<quint64, Stat> m_tree;

    // reading one game
    bool m_inComment = false;
    int m_variationDepth = 0;
    bool m_inMoves = false;
    bool m_fen = false;
    QByteArray m_result;
    int m_whiteElo = 0, m_blackElo = 0, m_year = 0;
    QVector<QPair<quint64, quint16>> m_moves;
    Position m_pos = Position::startPosition();
    bool m_broken = false;
};

} // namespace mbc::book
