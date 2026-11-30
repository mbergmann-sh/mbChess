// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - editing the open game database (PGN): save the game into a database,
// write changes of a game back, delete games, find duplicates and games that reach the
// board position. Menu File > Database and the context menu of the game list.
#pragma once

#include <chesscore/game.h>

#include <QObject>
#include <QSet>

#include <functional>

class GameListWidget;
class QAction;
class QMenu;
class QWidget;

class DatabaseEditor : public QObject
{
    Q_OBJECT
public:
    // currentGame: the game on the board (with its changes).
    DatabaseEditor(GameListWidget *list, QWidget *parent, std::function<const mbc::Game &()> currentGame);

    void fillMenu(QMenu *menu);
    void retranslate();
    void updateActions();

    void saveToDatabase();     // appends the game to a PGN file (asks which)
    void writeBack();          // replaces the open database game with the game on the board
    void deleteSelected();
    void findDuplicates();
    void searchPosition();

signals:
    void statusMessage(const QString &text, int ms);

private:
    // false (after a message) for files that must not be changed
    bool mayEdit(const QString &title) const;
    bool hasDatabase() const;
    int currentAfter(const QSet<int> &removed) const;

    GameListWidget *m_list;
    QWidget *m_parent;
    std::function<const mbc::Game &()> m_currentGame;
    QAction *m_saveAction = nullptr;
    QAction *m_writeBackAction = nullptr;
    QAction *m_deleteAction = nullptr;
    QAction *m_duplicatesAction = nullptr;
    QAction *m_positionAction = nullptr;
    QAction *m_clearFilterAction = nullptr;
};
