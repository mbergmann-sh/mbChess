// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - reading and writing PGN (Portable Game Notation).
// Comments, NAGs and variations are read and written; [%eval] becomes the evaluation,
// a ChessBase [%evp] profile the evaluations of the main line.
#pragma once

#include <chesscore/game.h>

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

namespace mbc::pgn {

// Writes one game: Seven Tag Roster first, other tags sorted, SetUp/FEN for non-standard
// start positions, movetext wrapped at 80 columns.
QString write(const Game &game);

// Reads all games from PGN text. Problems (e.g. an illegal move) are reported in *errors;
// a game with an illegal move keeps the moves before it.
QVector<Game> read(const QString &text, QStringList *errors = nullptr);

// PGN files are UTF-8 or Latin-1 in practice: decode as UTF-8 if valid, else as Latin-1.
// Not UTF-8: Windows-1252 (as written by ChessBase and Fritz; Latin-1 apart from 0x80..0x9f).
QString decode(const QByteArray &bytes);
QString fromWindows1252(const QByteArray &bytes);

// Coloured squares and arrows in comments, as ChessBase and Lichess write them:
// "[%csl Gd4,Re5]" and "[%cal Gg1f3,Rd8h4]"; colour letters R, G, Y, B (also C, O).
struct Mark
{
    int square = -1;
    int to = -1;      // arrows only
    QChar color;
};
struct CommentGraphics
{
    QVector<Mark> squares;
    QVector<Mark> arrows;
    bool isEmpty() const { return squares.isEmpty() && arrows.isEmpty(); }
};
CommentGraphics commentGraphics(const QString &comment);
// The comment without such commands ([%csl], [%cal], [%evp], [%clk], ...), for showing it.
QString commentText(const QString &comment);
// Toggles a coloured square (from == to) or arrow in the comment's [%csl]/[%cal]
// commands, as drawing with the right mouse button does: the same mark again removes
// it, another colour replaces it. The rest of the comment is kept.
QString toggleCommentMark(const QString &comment, int from, int to, QChar color);
// The comment without [%csl]/[%cal] (other commands and text stay).
QString removeCommentGraphics(const QString &comment);

bool readFile(const QString &fileName, QVector<Game> *games, QString *error);
bool appendToFile(const QString &fileName, const Game &game, QString *error);
bool writeFile(const QString &fileName, const Game &game, QString *error);

} // namespace mbc::pgn
