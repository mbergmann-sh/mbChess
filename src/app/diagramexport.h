// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - diagrams as pictures (clipboard, PNG) and games as PDF with diagrams.
#pragma once

#include <chesscore/game.h>
#include <chesscore/position.h>

#include <QImage>
#include <QString>

namespace diagram {

struct Style
{
    QString boardTheme;
    QString pieceSet;
    bool flipped = false;
    bool coordinates = true;
};

// The position as picture (size x size pixels) in the board style and piece set of the
// program. comment: [%csl]/[%cal] in it are drawn as coloured squares and arrows.
QImage render(const mbc::Position &position, mbc::Move lastMove, const Style &style, int size,
              const QString &comment = QString());

struct PdfOptions
{
    int every = 10;           // a diagram after every n-th move of White on the main line (0 = none)
    bool commentDiagrams = true; // also after main-line comments with [%csl]/[%cal]
    bool finalDiagram = true; // the final position
    bool variations = true;
    QString pieceLetters;     // "KQRBN" or "KDTLS": letters in the moves
};

// Writes the game (tags, moves with comments and variations, diagrams) as PDF (A4).
bool exportPdf(const mbc::Game &game, const QString &fileName, const Style &style, const PdfOptions &options,
               QString *error);

} // namespace diagram
