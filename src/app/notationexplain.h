// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - Training > Reading notation: explains in plain words what a move in chess
// notation says ("16...Bg6?!" = Black's 16th move, a bishop moves to g6, a dubious move),
// what the signs after it (!? ± ...), an engine evaluation and a variation in brackets mean.
//
// The texts are content, not user interface: they are in German and English here and
// follow LanguageManager::activeLanguage() (language "de" or "en" passed in).
#pragma once

#include <chesscore/game.h>

#include <QString>
#include <QVector>

namespace notationexplain {

// Comments of built-in files hold both languages: "[%de] Text [%en] Text". Keeps the text
// of the given language (else English, else the first one); text before the first marker stays.
QString localizedComment(const QString &comment, const QString &language);
void localizeComments(mbc::Game *game, const QString &language);

// The nodes of the game in the order a book prints them: each move of the main line, its
// variations in brackets right after it, then the main line goes on. Without the root.
QVector<mbc::Game::NodeId> readingOrder(const mbc::Game &game);
// Whether the node starts a variation (a "(" stands before it) and how many variations
// end after it (the number of ")").
bool startsVariation(const mbc::Game &game, mbc::Game::NodeId id);
int variationsEndingAfter(const mbc::Game &game, mbc::Game::NodeId id);

// Replaces the English piece letters of a SAN by figurines: "Nf3" -> "♘f3".
QString figurineSan(const QString &san);
// The move as a book writes it, with its number: "16.Bd3?!", "16...Bg6" (letters: the
// piece letters K Q R B N of the language, e.g. "KDTLS"; empty: figurines).
QString writtenMove(const mbc::Position &before, const QString &san, const QVector<int> &nags,
                    const QString &letters, bool withNumber = true);
QString writtenMove(const mbc::Game &game, mbc::Game::NodeId id, const QString &letters);

// What a single sign means: a move or position assessment (NAG) in words.
QString nagMeaning(int nag, const QString &language);
// What an engine evaluation says ("+0.70: White is slightly better ...").
QString evaluationMeaning(const mbc::Evaluation &eval, const QString &language);

// The parts of a move one by one, as an HTML list: number, piece, disambiguation,
// capture, en passant, target square, promotion, check/mate, castling.
QString explainSan(const mbc::Position &before, const QString &san, const QString &letters,
                   const QString &language, bool withNumber = true);
// Everything about a node of a game: the move, its signs, the evaluation, the brackets
// and the comment, as HTML.
QString explainNode(const mbc::Game &game, mbc::Game::NodeId id, const QString &letters,
                    const QString &language);

} // namespace notationexplain
