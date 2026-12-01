// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - "Replay on a separate board": a window with a board of its own on which an
// alternative (a variation of the game, e.g. the better move the game analysis found) is
// played through move by move. The user may try other moves there and let an engine
// judge them; the game in the main window stays as it is.
#pragma once

#include "enginemanager.h"

#include <chesscore/game.h>

#include <QDialog>
#include <QVector>

class BoardWidget;
class EngineAnalysis;
class NotationWidget;
class QCheckBox;
class QLabel;
class QToolButton;

class VariationBoard : public QDialog
{
    Q_OBJECT
public:
    VariationBoard(const QString &boardTheme, const QString &pieceSet, const QString &pieceLetters,
                   QWidget *parent = nullptr);
    ~VariationBoard() override;

    // The engine for "Engine judges"; invalid: no engine.
    void setEngine(const EngineEntry &engine, int threads, int hashMb);
    // Shows the alternative at this node of the game: the variation the node belongs to,
    // or for a move of the main line its alternatives (the better move of the analysis).
    // The part of the game from the move before on is copied.
    void showLine(const mbc::Game &game, mbc::Game::NodeId node, bool flipped);

    // Where the replay starts and which move it shows first (exposed for the tests).
    static void findStart(const mbc::Game &game, mbc::Game::NodeId node, mbc::Game::NodeId *base,
                          mbc::Game::NodeId *select);

protected:
    void closeEvent(QCloseEvent *e) override;
    void reject() override;

private:
    void copyTree(const mbc::Game &src, mbc::Game::NodeId from, mbc::Game::NodeId to, int depth, int mainDepth);
    void goTo(mbc::Game::NodeId id);
    void first();
    void back();
    void forward();
    void last();
    void reset();
    void onMove(mbc::Move move);
    void updateView();
    void updateEngine();
    void onEngineUpdated();
    void setPathThrough(mbc::Game::NodeId id);
    QString lineText(const mbc::Position &pos, const QStringList &uci, int maxPlies) const;

    QString m_letters;
    mbc::Game m_game;
    mbc::Game m_source;                 // copy of the game for "Start again"
    mbc::Game::NodeId m_sourceNode = -1;
    QVector<mbc::Game::NodeId> m_path;  // the line ">" follows
    mbc::Game::NodeId m_selected = -1;  // first move of the alternative
    int m_mainPlies = 1;                // how far the game's own line is copied

    EngineEntry m_engine;
    int m_threads = 1;
    int m_hashMb = 64;
    EngineAnalysis *m_analysis = nullptr;

    BoardWidget *m_board = nullptr;
    NotationWidget *m_notation = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_engineText = nullptr;
    QCheckBox *m_engineBox = nullptr;
    QToolButton *m_firstButton = nullptr;
    QToolButton *m_backButton = nullptr;
    QToolButton *m_forwardButton = nullptr;
    QToolButton *m_lastButton = nullptr;
};
