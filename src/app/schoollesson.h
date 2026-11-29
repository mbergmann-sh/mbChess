// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - chess school (Training > Chess school): the course data.
//
// The course is a list of chapters, each one a text file in resources/school (and more
// in the folder "School" next to the program). A chapter has tutorial pages, which show
// a board with a little animation (frames: moves, marks, arrows, a speech bubble), and
// exercises of several kinds. All texts are in German and English in the same file.
//
// File format (one key per line, "#" starts a comment, "\n" in a text is a new line,
// **bold** and *italic* are allowed):
//
//   id: king              part: 1            order: 10
//   title.de: Der König   title.en: The king
//   intro.de/en, summary.de/en               (start page, mascot at the end)
//
//   [lesson]              a tutorial page
//   title, text, card.title, card (info card next to the board), fen, flip: 1
//   frame: <commands>     one step of the animation, then caption.de/en, bubble.de/en
//
//   [exercise]
//   type: moves|reach|capture|mate|line|quiz|squares|survive|draw|game|checks
//   title, task, hint, card.title, card, done (shown when solved), fen, side: w|b
//   frame: <commands>     marks shown with the task (e.g. the target squares)
//   type specific keys: see SchoolExercise (count, limit, depth, need, order, piece,
//   targets/squares/forbid, solution, alt, option, answer, opp, side).
//
// Frame commands, separated by ";":  move e2e4 | mark e4 d4 green | frame e4 blue |
// arrow e2e4 red | darrow e2e4 red (dashed) | rect a4 e8 blue | bubble e6 | fen <FEN>
// Colours: green, blue, red, orange, yellow, purple, grey.
#pragma once

#include <chesscore/move.h>
#include <chesscore/position.h>

#include <QColor>
#include <QString>
#include <QStringList>
#include <QVector>

struct SchoolText
{
    QString de, en;
    QString text() const;        // in the language of the program (falls back to the other one)
    bool isEmpty() const { return de.isEmpty() && en.isEmpty(); }
};

struct SchoolCommand
{
    enum Kind { Move, Mark, Frame, Arrow, DashedArrow, Rect, Bubble, Fen };
    Kind kind = Mark;
    QVector<int> squares;        // Mark/Frame: the squares; Rect: two corners
    mbc::Move move;              // Move, Arrow: from/to (as given, not checked)
    QColor color;
    QString fen;
};

struct SchoolFrame
{
    QVector<SchoolCommand> commands;
    SchoolText caption;
    SchoolText bubble;
};

struct SchoolLesson               // a tutorial page
{
    SchoolText title, text, cardTitle, card;
    QString fen;
    bool flip = false;
    QVector<SchoolFrame> frames;
};

struct SchoolExercise
{
    enum Type { FreeMoves, Reach, Capture, Mate, Line, Quiz, Squares, Survive, Draw, Game, Checks };
    enum Opponent { NoOpponent, Defender, SolutionLine, Engine, Kpk };

    Type type = Line;
    Opponent opponent = Defender;
    SchoolText title, task, hint, cardTitle, card, done, question;
    QString fen;
    int side = -1;               // the user's colour, -1: the side to move
    bool flip = false;
    QVector<SchoolFrame> frames; // marks shown with the task (only the first is used)

    int count = 0;               // FreeMoves: moves to make; Mate: mate in n (0: no limit);
                                 // Survive/Draw: moves to hold out (0: until a draw)
    int limit = 0;               // the most moves the user may make (0: no limit)
    int depth = 0;               // Engine: search depth of the own engine (0: the UCI engine)
    static constexpr int AnyPiece = -2;
    int piece = mbc::NoSquare;   // Reach: the square of the piece that has to go there (AnyPiece: any)
    QVector<int> targets;        // Reach: target squares; Squares: squares to click;
                                 // Survive: squares the opponent's king must not reach
    int need = 0;                // Reach/Squares: how many targets are needed (0: all)
    bool inOrder = false;        // Reach: the targets one after the other
    QStringList solution;        // Line: SAN moves, user and opponent in turn
    QStringList alternatives;    // Line: other first moves that count as well
    QVector<SchoolText> options; // Quiz
    int answer = 0;              // Quiz: index of the right option
};

struct SchoolItem
{
    bool isLesson = true;
    SchoolLesson lesson;
    SchoolExercise exercise;
    const SchoolText &title() const { return isLesson ? lesson.title : exercise.title; }
};

struct SchoolChapter
{
    QString id;
    int part = 1;
    int order = 0;
    SchoolText title, intro, summary;
    QVector<SchoolItem> items;
    int exerciseCount() const;
};

namespace school {

// The parts of the course (1..4).
QString partName(int part);
// All chapters: the built-in ones and those in the folder "School" next to the program,
// sorted by part and order. Problems with a file are added to *errors.
QVector<SchoolChapter> loadCourse(QStringList *errors = nullptr);
bool parseChapter(const QString &text, SchoolChapter *chapter, QString *error);
// The text as rich text: **bold**, *italic*, new lines.
QString toHtml(const QString &text);
QColor colorByName(const QString &name);
// A FEN as a position; lesson pictures may lack a king (then only the pieces and the
// side to move are taken). False if the FEN cannot be read at all.
bool positionFromFen(const QString &fen, mbc::Position *pos, QString *error = nullptr);

} // namespace school
