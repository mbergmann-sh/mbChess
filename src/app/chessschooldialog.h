// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - Training > Chess school: an animated course for beginners in a window of its
// own (the game on the main board stays as it is).
//
// Left the chapters of the course (four parts), right the current page: the start page of
// a chapter, a tutorial page with a little animation (buttons first / back / play /
// step / pause), an exercise, or the end of the chapter with the instructor and a
// summary. The course remembers solved exercises and where the user stopped; one can go
// forwards and backwards freely and start a chapter or the whole course again.
#pragma once

#include "enginemanager.h"
#include "schoollesson.h"

#include <chesscore/move.h>
#include <chesscore/position.h>

#include <QDialog>
#include <QHash>
#include <QSet>
#include <QVector>

class BoardWidget;
class EngineAnalysis;
class QBoxLayout;
class QButtonGroup;
class QFrame;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QSplitter;
class QTimer;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;
class QVBoxLayout;
class QWidget;

class ChessSchoolDialog : public QDialog
{
    Q_OBJECT
public:
    ChessSchoolDialog(const EngineEntry &engine, const QString &boardTheme, const QString &pieceSet,
                      const QString &pieceLetters, QWidget *parent = nullptr);
    ~ChessSchoolDialog() override;

    // "3 of 41 chapters done" for the menu, empty before the first start.
    static QString progressText();

protected:
    void resizeEvent(QResizeEvent *event) override;
    void reject() override;

private:
    // the page: item index -1 is the start page of a chapter, items.size() its end
    void showPage(int chapter, int item);
    void next();
    void previous();
    void fillTree();
    void updateTreeItem(int chapter);
    void updateNavigation();
    void updateLayout();
    void saveLast();

    // tutorial pages
    void showLesson(const SchoolLesson &lesson);
    void setFrame(int frame, bool animate);
    void applyOverlays(const SchoolFrame &frame);
    void playStep();

    // exercises
    void showExercise(const SchoolExercise &exercise);
    void restartExercise();
    void onUserMove(mbc::Move move);
    void onSquareClicked(int square);
    void answerQuiz();
    void opponentTurn();
    void playOpponent(mbc::Move move);
    void afterMove(bool byUser);
    void takeBack();
    void showHint();
    void showSolution();
    void solved();
    void failed(const QString &text, bool stoned = false);
    void setStatus(const QString &text, const QString &color = QString());
    void refuseMove(mbc::Move move, const QString &text);
    void updateExerciseMarks();
    mbc::Move userSearchMove();
    mbc::Move engineMove();
    int userMoveCount() const;
    bool isSolved(int chapter, int item) const;
    void setSolved(int chapter, int item);

    const SchoolExercise &exercise() const;
    QString san(const mbc::Position &pos, mbc::Move m) const;

    QVector<SchoolChapter> m_course;
    EngineEntry m_engine;
    EngineAnalysis *m_analysis = nullptr;
    QString m_pieceLetters;

    int m_chapter = 0;
    int m_item = -1;
    int m_frame = 0;
    QVector<mbc::Move> m_pendingMoves;   // tutorial: moves of the frame still to animate
    mbc::Position m_framePos;

    // exercise state
    mbc::Position m_pos;
    QVector<mbc::Position> m_positions;  // every position of the attempt, m_positions.last() == m_pos
    QVector<int> m_racers;               // Reach/Survive: the tracked piece in each position
    QSet<int> m_visited;                 // Reach/Squares: targets reached
    QVector<QSet<int>> m_visitedHistory;
    mbc::Color m_user = mbc::White;
    int m_solutionIndex = 0;
    bool m_done = false;                 // solved or failed: no more moves
    bool m_busy = false;                 // the opponent is thinking or moving
    int m_hintLevel = 0;
    int m_wrong = 0;

    QSplitter *m_splitter;
    QTreeWidget *m_tree;
    QToolButton *m_treeToggle;
    QLabel *m_heading;
    QLabel *m_progress;
    QLabel *m_text;
    QWidget *m_boardArea;
    QBoxLayout *m_boardRow;
    BoardWidget *m_board;
    QFrame *m_card;
    QLabel *m_cardTitle;
    QLabel *m_cardText;
    QWidget *m_startPage;
    QLabel *m_startText;
    QWidget *m_player;
    QToolButton *m_first, *m_back, *m_play, *m_pause, *m_step;
    QWidget *m_exerciseButtons;
    QPushButton *m_restart, *m_takeBack, *m_hint, *m_solution;
    QLabel *m_caption;
    QWidget *m_quiz;
    QVBoxLayout *m_quizLayout;
    QButtonGroup *m_quizGroup;
    QPushButton *m_quizAnswer;
    QFrame *m_mascot;
    QLabel *m_mascotImage;
    QLabel *m_mascotText;
    QPushButton *m_prev;
    QPushButton *m_next;
    QPushButton *m_resetChapter;
    QPushButton *m_resetCourse;
    QTimer *m_playTimer;
    QVector<QTreeWidgetItem *> m_treeItems;
};
