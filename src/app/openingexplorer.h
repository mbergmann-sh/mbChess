// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - opening tree ("explorer", dock "Opening tree"): the moves played in the
// position on the board in the user's game databases (the open PGN file, the Chessbooks
// folder or a file of their own), with number of games, results and average rating.
// In positions of the Syzygy tablebases it shows the exact result of every move instead.
// A click on a move plays it on the board.
#pragma once

#include <book/openingtree.h>
#include <chesscore/position.h>

#include <QWidget>

#include <atomic>
#include <memory>

class QComboBox;
class QLabel;
class QThread;
class QTreeWidget;

class OpeningExplorer : public QWidget
{
    Q_OBJECT
public:
    explicit OpeningExplorer(QWidget *parent = nullptr);
    ~OpeningExplorer() override;

    // The position on the board (cheap when the tree is not shown).
    void setPosition(const mbc::Position &pos, const QString &pieceLetters);
    // The PGN file open in the game list (source "open database").
    void setOpenDatabase(const QString &fileName);

signals:
    void moveChosen(mbc::Move move);

protected:
    void showEvent(QShowEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    enum Source { OpenDatabase = 0, ChessbooksFolder, OwnFile };
    void retranslateUi();
    void sourceChanged();
    QStringList sourceFiles() const;
    void rebuild();
    void refresh();
    void cancelBuild();

    QComboBox *m_source = nullptr;
    QLabel *m_status = nullptr;
    QTreeWidget *m_moves = nullptr;
    mbc::Position m_pos;
    QString m_letters;
    QString m_openDatabase;
    QString m_ownFile;
    QString m_builtKey;            // files the tree was built from
    std::shared_ptr<mbc::book::OpeningTree> m_tree;
    QThread *m_thread = nullptr;
    std::shared_ptr<std::atomic<bool>> m_cancel;
    std::shared_ptr<std::atomic<int>> m_percent;
    bool m_building = false;
    class QTimer *m_progressTimer = nullptr;
};
