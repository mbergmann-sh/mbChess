// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - editing the open game database (PGN).
#include "databaseeditor.h"

#include "chessbaseimport.h"
#include "gamelistwidget.h"

#include <pgn/pgn.h>
#include <pgn/pgnedit.h>

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QSettings>
#include <QThread>
#include <QTimer>

#include <atomic>
#include <memory>

using namespace mbc;

namespace {

struct Progress
{
    std::atomic<qint64> done { 0 };
    std::atomic<qint64> total { 0 };
    std::atomic_bool cancel { false };
};

// Runs work in a thread while a progress dialog is shown; false if cancelled.
bool runWithProgress(QWidget *parent, const QString &title, const QString &label,
                     const std::function<void(Progress &)> &work)
{
    auto progress = std::make_shared<Progress>();
    QProgressDialog dialog(label, DatabaseEditor::tr("Cancel"), 0, 0, parent);
    dialog.setWindowTitle(title);
    dialog.setWindowModality(Qt::WindowModal);
    dialog.setMinimumDuration(0);
    dialog.setAutoClose(false);
    dialog.setAutoReset(false);
    QThread *thread = QThread::create([progress, work] { work(*progress); });
    QEventLoop loop;
    QObject::connect(thread, &QThread::finished, &loop, &QEventLoop::quit);
    QObject::connect(&dialog, &QProgressDialog::canceled, &dialog, [progress] { progress->cancel = true; });
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &dialog, [&dialog, progress] {
        const qint64 total = progress->total;
        if (total > 0) {
            dialog.setMaximum(1000);
            dialog.setValue(int(qMin<qint64>(progress->done, total) * 1000 / total));
        }
    });
    timer.start(200);
    dialog.show();
    thread->start(QThread::LowPriority);
    loop.exec();
    thread->wait();
    delete thread;
    timer.stop();
    const bool cancelled = progress->cancel; // before close(): closing the dialog counts as "Cancel"
    dialog.close();
    return !cancelled;
}

QString gameTitle(const Game &g)
{
    const QString w = g.tag(QStringLiteral("White")), b = g.tag(QStringLiteral("Black"));
    return QStringLiteral("%1 – %2").arg(w.isEmpty() ? QStringLiteral("?") : w, b.isEmpty() ? QStringLiteral("?") : b);
}

} // namespace

DatabaseEditor::DatabaseEditor(GameListWidget *list, QWidget *parent, std::function<const Game &()> currentGame)
    : QObject(parent), m_list(list), m_parent(parent), m_currentGame(std::move(currentGame))
{
    m_saveAction = new QAction(this);
    connect(m_saveAction, &QAction::triggered, this, &DatabaseEditor::saveToDatabase);
    m_writeBackAction = new QAction(this);
    connect(m_writeBackAction, &QAction::triggered, this, &DatabaseEditor::writeBack);
    m_deleteAction = new QAction(this);
    m_deleteAction->setShortcut(QKeySequence::Delete);
    m_deleteAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    connect(m_deleteAction, &QAction::triggered, this, &DatabaseEditor::deleteSelected);
    m_duplicatesAction = new QAction(this);
    connect(m_duplicatesAction, &QAction::triggered, this, &DatabaseEditor::findDuplicates);
    m_positionAction = new QAction(this);
    connect(m_positionAction, &QAction::triggered, this, &DatabaseEditor::searchPosition);
    m_clearFilterAction = new QAction(this);
    connect(m_clearFilterAction, &QAction::triggered, m_list, &GameListWidget::clearGameFilter);

    // context menu of the list (Delete works there as key)
    m_list->addContextAction(m_deleteAction);
    m_list->addContextAction(m_duplicatesAction);
    m_list->addContextAction(m_positionAction);
    m_list->addContextAction(m_clearFilterAction);

    connect(m_list, &GameListWidget::gamesLoaded, this, &DatabaseEditor::updateActions);
    connect(m_list, &GameListWidget::reloaded, this, &DatabaseEditor::updateActions);
    connect(m_list, &GameListWidget::selectionChanged, this, &DatabaseEditor::updateActions);
    connect(m_list, &GameListWidget::loadFailed, this, &DatabaseEditor::updateActions);
    retranslate();
    updateActions();
}

void DatabaseEditor::fillMenu(QMenu *menu)
{
    menu->addAction(m_saveAction);
    menu->addAction(m_writeBackAction);
    menu->addSeparator();
    menu->addAction(m_deleteAction);
    menu->addAction(m_duplicatesAction);
    menu->addAction(m_positionAction);
    menu->addAction(m_clearFilterAction);
    connect(menu, &QMenu::aboutToShow, this, &DatabaseEditor::updateActions);
}

void DatabaseEditor::retranslate()
{
    m_saveAction->setText(tr("&Save the game into a database..."));
    m_writeBackAction->setText(tr("&Write the changes of the game back into the database"));
    m_deleteAction->setText(tr("&Delete the selected games"));
    m_duplicatesAction->setText(tr("Find d&uplicate games"));
    m_positionAction->setText(tr("Find games with the &board position"));
    m_clearFilterAction->setText(tr("Show &all games"));
}

bool DatabaseEditor::hasDatabase() const
{
    return !m_list->fileName().isEmpty() && !m_list->isLoading();
}

void DatabaseEditor::updateActions()
{
    const bool db = hasDatabase();
    m_writeBackAction->setEnabled(db && m_list->currentGame() >= 0);
    m_deleteAction->setEnabled(db && !m_list->selectedGames().isEmpty());
    m_duplicatesAction->setEnabled(db && m_list->gameCount() > 1);
    m_positionAction->setEnabled(db);
    m_clearFilterAction->setEnabled(db && m_list->hasGameFilter());
}

bool DatabaseEditor::mayEdit(const QString &title) const
{
    if (chessbaseimport::isCacheFile(m_list->fileName())) {
        QMessageBox::information(m_parent, title,
                                 tr("This is the PGN copy of a ChessBase database; changes would be lost when it is "
                                    "made again. Save the games you want to keep into a PGN database of your own "
                                    "(File > Database > Save the game into a database)."));
        return false;
    }
    if (!QFileInfo(m_list->fileName()).isWritable()) {
        QMessageBox::warning(m_parent, title, tr("The file is write-protected:\n%1")
                                                  .arg(QDir::toNativeSeparators(m_list->fileName())));
        return false;
    }
    return true;
}

void DatabaseEditor::saveToDatabase()
{
    const QString title = tr("Save the game into a database");
    QSettings s;
    QString start = s.value(QStringLiteral("files/database")).toString();
    const QString open = m_list->fileName();
    if (!open.isEmpty() && !chessbaseimport::isCacheFile(open))
        start = open;
    if (start.isEmpty())
        start = QDir(s.value(QStringLiteral("files/lastDir"), QDir::homePath()).toString())
                    .filePath(QStringLiteral("Meine Partien.pgn"));
    QString file = QFileDialog::getSaveFileName(m_parent, title, start, tr("PGN files (*.pgn)"), nullptr,
                                                QFileDialog::DontConfirmOverwrite);
    if (file.isEmpty())
        return;
    if (!file.endsWith(QLatin1String(".pgn"), Qt::CaseInsensitive))
        file += QLatin1String(".pgn");
    if (chessbaseimport::isCacheFile(file)) {
        QMessageBox::information(m_parent, title, tr("Please choose a PGN database of your own."));
        return;
    }
    s.setValue(QStringLiteral("files/database"), file);
    QString error;
    if (!pgn::appendToFile(file, m_currentGame(), &error)) {
        QMessageBox::warning(m_parent, title, tr("The game could not be saved:\n%1").arg(error));
        return;
    }
    emit statusMessage(tr("The game was added to \"%1\".").arg(QFileInfo(file).fileName()), 6000);
    // the open database: show the new game at its end
    if (!open.isEmpty() && QFileInfo(open) == QFileInfo(file))
        m_list->reload(m_list->gameCount());
}

void DatabaseEditor::writeBack()
{
    const QString title = tr("Write the game back");
    const int current = m_list->currentGame();
    if (!hasDatabase() || current < 0 || !mayEdit(title))
        return;
    Game old;
    m_list->loadGame(current, &old, nullptr);
    const Game &now = m_currentGame();
    if (QMessageBox::question(m_parent, title,
                              tr("Replace game %1 (%2) in \"%3\" with the game on the board (%4)?\n\n"
                                 "The old file is kept as .bak.")
                                  .arg(current + 1)
                                  .arg(gameTitle(old), QFileInfo(m_list->fileName()).fileName(), gameTitle(now)))
        != QMessageBox::Yes)
        return;
    QString error;
    if (!pgn::rewriteDatabase(*m_list->index(), {}, { { current, now } }, &error)) {
        QMessageBox::warning(m_parent, title, tr("The database could not be written:\n%1").arg(error));
        return;
    }
    emit statusMessage(tr("Game %1 was replaced.").arg(current + 1), 6000);
    m_list->reload(current);
}

int DatabaseEditor::currentAfter(const QSet<int> &removed) const
{
    // the open game's number after deleting games before it (-1: it was deleted)
    const int current = m_list->currentGame();
    if (current < 0 || removed.contains(current))
        return -1;
    int below = 0;
    for (int g : removed)
        below += g < current;
    return current - below;
}

void DatabaseEditor::deleteSelected()
{
    const QString title = tr("Delete games");
    const QVector<int> games = m_list->selectedGames();
    if (!hasDatabase() || games.isEmpty() || !mayEdit(title))
        return;
    const QString what = games.size() == 1 ? tr("game %1").arg(games.first() + 1) : tr("%n games", nullptr, int(games.size()));
    if (QMessageBox::question(m_parent, title,
                              tr("Delete %1 from \"%2\"?\n\nThe old file is kept as .bak.")
                                  .arg(what, QFileInfo(m_list->fileName()).fileName()))
        != QMessageBox::Yes)
        return;
    QString error;
    const QSet<int> remove(games.cbegin(), games.cend());
    if (!pgn::rewriteDatabase(*m_list->index(), remove, {}, &error)) {
        QMessageBox::warning(m_parent, title, tr("The database could not be written:\n%1").arg(error));
        return;
    }
    emit statusMessage(tr("%n game(s) deleted.", nullptr, int(games.size())), 6000);
    m_list->reload(currentAfter(remove));
}

void DatabaseEditor::findDuplicates()
{
    const QString title = tr("Duplicate games");
    if (!hasDatabase())
        return;
    auto index = m_list->index();
    auto groups = std::make_shared<QVector<QVector<int>>>();
    if (!runWithProgress(m_parent, title, tr("Comparing the games..."), [index, groups](Progress &p) {
            bool cancelled = false;
            *groups = pgn::findDuplicates(*index, [&p](qint64 done, qint64 total) {
                p.done = done;
                p.total = total;
                return !p.cancel;
            }, &cancelled);
        }))
        return;
    if (groups->isEmpty()) {
        QMessageBox::information(m_parent, title, tr("No duplicate games found."));
        return;
    }
    QVector<int> all, extra;
    for (const QVector<int> &g : std::as_const(*groups)) {
        all += g;
        extra += g.mid(1);
    }
    QMessageBox box(QMessageBox::Question, title,
                    tr("Found %n group(s) of identical games (same players, date, result and moves).", nullptr,
                       int(groups->size()))
                        + QLatin1Char(' ')
                        + tr("%n surplus copy/copies can be deleted; the first game of each group is kept.", nullptr,
                             int(extra.size())),
                    QMessageBox::NoButton, m_parent);
    QPushButton *show = box.addButton(tr("Show them"), QMessageBox::AcceptRole);
    QPushButton *del = box.addButton(tr("Delete the copies"), QMessageBox::DestructiveRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(show);
    box.exec();
    if (box.clickedButton() == show) {
        m_list->setGameFilter(all, tr("Duplicate games: %n group(s); the first game of each group is the original.",
                                      nullptr, int(groups->size())));
        updateActions();
    } else if (box.clickedButton() == del) {
        if (!mayEdit(title))
            return;
        QString error;
        const QSet<int> remove(extra.cbegin(), extra.cend());
        if (!pgn::rewriteDatabase(*index, remove, {}, &error)) {
            QMessageBox::warning(m_parent, title, tr("The database could not be written:\n%1").arg(error));
            return;
        }
        emit statusMessage(tr("%n copy/copies deleted; the old file is kept as .bak.", nullptr, int(extra.size())), 8000);
        m_list->reload(currentAfter(remove));
    }
}

void DatabaseEditor::searchPosition()
{
    const QString title = tr("Find the position");
    if (!hasDatabase())
        return;
    auto index = m_list->index();
    const Position position = m_currentGame().position();
    auto found = std::make_shared<QVector<int>>();
    if (!runWithProgress(m_parent, title, tr("Looking for the board position in %n game(s)...", nullptr, index->size()),
                         [index, position, found](Progress &p) {
                             *found = pgn::searchPosition(*index, position, [&p](qint64 done, qint64 total) {
                                 p.done = done;
                                 p.total = total;
                                 return !p.cancel;
                             });
                         }))
        return;
    if (found->isEmpty()) {
        QMessageBox::information(m_parent, title, tr("No game reaches the position on the board."));
        return;
    }
    m_list->setGameFilter(*found, tr("%n game(s) reach the position on the board (main line).", nullptr,
                                     int(found->size())));
    updateActions();
    emit statusMessage(tr("%n game(s) found.", nullptr, int(found->size())), 6000);
}
