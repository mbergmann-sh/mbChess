// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - repertoire from the own mistakes: positions of a repertoire where the player
// went wrong (in the opening trainer, or in a game against the computer when the game
// left the repertoire) come back for practice by spaced repetition (Leitner boxes:
// again after 1, 3, 7 and 21 days; after the fourth correct answer the position is
// learnt). Kept in the settings per repertoire and colour.
#pragma once

#include <chesscore/game.h>
#include <chesscore/position.h>

#include <QDate>
#include <QString>
#include <QVector>

namespace review {

struct Item
{
    QString fen;     // the position, the player to move
    QString move;    // the move played wrongly (UCI), for the note
    int box = 1;     // 1..4
    QDate due;
};

QVector<Item> items(const QString &source, mbc::Color color);
int dueCount(const QString &source, mbc::Color color, const QDate &today = QDate::currentDate());
// The position due first (invalid fen if none is due).
Item nextDue(const QString &source, mbc::Color color, const QDate &today = QDate::currentDate());

// A wrong move in this position: into box 1, due today.
void recordMistake(const QString &source, mbc::Color color, const mbc::Position &position, const QString &uci);
// The answer when the position came up for practice: correct moves it a box up (or
// takes it out after the last box), wrong puts it back into box 1 (due tomorrow).
void recordAnswer(const QString &source, mbc::Color color, const mbc::Position &position, bool correct,
                  const QDate &today = QDate::currentDate());
bool contains(const QString &source, mbc::Color color, const mbc::Position &position);
void remove(const QString &source, mbc::Color color, const mbc::Position &position);
void clear(const QString &source, mbc::Color color);

// After a game against the computer: the first own move that left a repertoire for the
// player's colour (from the third move on, so that the game really followed it). Each
// such position is recorded; returns the names of the repertoires (empty: none).
QStringList checkGame(const mbc::Game &game, mbc::Color player);

// Days until the next practice for a box.
int interval(int box);

} // namespace review
