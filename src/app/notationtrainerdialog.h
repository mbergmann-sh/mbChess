// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - Training > Reading notation: a window of its own with its own board (the game
// on the main board stays as it is).
//
//  - Explained examples: short annotated games (resources/training/notation/examples.pgn,
//    more in the folder Training/Notation) are played through in the order a book prints
//    them, variations included. Every move is animated on the board and taken apart in
//    words: number, piece, capture, target square, check, the signs !? ± and the engine
//    number. "Play" steps through on its own.
//  - Play the move: a move is given in notation, the user plays it on the board.
//  - Write the move: a move is played on the board, the user writes it down.
//  - Read the signs: what does ?!, ∓, #3, 16... mean? Four answers to choose from.
//    The three drills are rounds of 10 questions against the clock (5 s per mistake).
#pragma once

#include <chesscore/game.h>

#include <QDialog>
#include <QElapsedTimer>
#include <QVector>

class BoardWidget;
class NotationWidget;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTextBrowser;
class QTimer;
class QToolButton;

class NotationTrainerDialog : public QDialog
{
    Q_OBJECT
public:
    enum Mode { Examples = 0, PlayMove, WriteMove, ReadSigns, ModeCount };

    NotationTrainerDialog(Mode mode, const QString &boardTheme, const QString &pieceSet, const QString &pieceLetters,
                          QWidget *parent = nullptr);
    ~NotationTrainerDialog() override;

    static QString modeName(int mode);
    // The text for the menu, with the best time of a drill: "Play the move (best 41.2 s)"
    static QString menuText(int mode);
    static void resetResults();

    // The built-in and the user's examples (exposed for the tests).
    static QVector<mbc::Game> loadExamples(const QString &language);

protected:
    void reject() override;

private:
    QString letters() const;    // piece letters, empty for figurines
    QString language() const;

    // examples
    void buildExamples(class QVBoxLayout *right);
    void selectExample(int index);
    void goToStep(int step, bool animate);
    void step(int delta);
    void togglePlay();
    void updateExampleView();

    // drills
    void buildDrill(class QVBoxLayout *right);
    void startRound();
    void nextQuestion();
    void onBoardMove(mbc::Move move);
    void checkWritten();
    void answerSign(int option);
    void mistake(const QString &text);
    void finishRound();
    void updateTime();
    void showWrittenMove();
    QString settingsKey() const;

    Mode m_mode;
    QString m_pieceLetters;
    BoardWidget *m_board = nullptr;
    QCheckBox *m_figurines = nullptr;
    QTextBrowser *m_explain = nullptr;

    // examples
    QVector<mbc::Game> m_examples;
    mbc::Game m_game;
    QVector<mbc::Game::NodeId> m_order;
    int m_step = -1;           // index into m_order, -1: start position
    QComboBox *m_exampleBox = nullptr;
    QLabel *m_intro = nullptr;
    NotationWidget *m_notation = nullptr;
    QToolButton *m_playButton = nullptr;
    QTimer *m_playTimer = nullptr;

    // drills
    QLabel *m_task = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_time = nullptr;
    QLabel *m_best = nullptr;
    QLineEdit *m_input = nullptr;
    QPushButton *m_again = nullptr;
    QPushButton *m_start = nullptr;
    QVector<QPushButton *> m_options;
    QTimer *m_tick = nullptr;
    QElapsedTimer m_clock;
    bool m_running = false;
    int m_question = 0;
    int m_mistakes = 0;
    qint64 m_penaltyMs = 0;
    mbc::Position m_pos;       // the position of the question (before the move)
    mbc::Move m_move;
    QString m_san;
    bool m_answered = false;   // the current question is done
    int m_rightOption = 0;
    QVector<int> m_signOrder;  // ReadSigns: the questions of the round
};
