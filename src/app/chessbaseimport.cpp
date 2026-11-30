// SPDX-License-Identifier: GPL-3.0-or-later
#include "chessbaseimport.h"

#include "datafolders.h"
#include "languagemanager.h"

#include <book/ctgbook.h>
#include <pgn/chessbase.h>

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QProgressDialog>
#include <QSettings>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>

#include <atomic>
#include <functional>
#include <memory>

namespace chessbaseimport {

namespace {

class ChessBaseImport
{
    Q_DECLARE_TR_FUNCTIONS(ChessBaseImport)
};

struct Progress
{
    std::atomic<int> done { 0 };
    std::atomic<int> total { 0 };
    std::atomic<bool> cancel { false };
};

// Runs `work` in a thread while a progress dialog is shown; true if it succeeded.
bool runWithProgress(QWidget *parent, const QString &label,
                     const std::function<bool(Progress &, QString *)> &work, QString *error)
{
    auto progress = std::make_shared<Progress>();
    auto ok = std::make_shared<bool>(false);
    auto why = std::make_shared<QString>();
    QProgressDialog dialog(label, ChessBaseImport::tr("Cancel"), 0, 0, parent);
    dialog.setWindowTitle(ChessBaseImport::tr("ChessBase"));
    dialog.setWindowModality(Qt::WindowModal);
    dialog.setMinimumDuration(0);
    dialog.setAutoClose(false);
    dialog.setAutoReset(false);
    QThread *thread = QThread::create([progress, ok, why, work] { *ok = work(*progress, why.get()); });
    QEventLoop loop;
    QObject::connect(thread, &QThread::finished, &loop, &QEventLoop::quit);
    QObject::connect(&dialog, &QProgressDialog::canceled, &dialog, [progress] { progress->cancel = true; });
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &dialog, [&dialog, progress] {
        const int total = progress->total;
        if (total > 0) {
            dialog.setMaximum(total);
            dialog.setValue(qMin(int(progress->done), total));
        }
    });
    timer.start(200);
    dialog.show();
    thread->start(QThread::LowPriority);
    loop.exec();
    thread->wait();
    delete thread;
    timer.stop();
    dialog.close();
    if (error)
        *error = *why;
    return *ok; // a late "Cancel" after the work is done changes nothing
}

QString lastDir(const QString &fallback)
{
    return QSettings().value(QStringLiteral("files/chessbaseDir"), fallback).toString();
}

void setLastDir(const QString &file)
{
    QSettings().setValue(QStringLiteral("files/chessbaseDir"), QFileInfo(file).absolutePath());
}

} // namespace

QString convertBook(QWidget *parent)
{
    const QString ctg = QFileDialog::getOpenFileName(parent, ChessBaseImport::tr("Convert a ChessBase book"), lastDir(QDir::homePath()),
                                                     ChessBaseImport::tr("ChessBase books (*.ctg);;All files (*)"));
    if (ctg.isEmpty())
        return QString();
    setLastDir(ctg);
    QDir().mkpath(datafolders::openingsFolder());
    const QString suggestion = datafolders::openingsFolder() + QLatin1Char('/') + QFileInfo(ctg).completeBaseName()
        + QStringLiteral(".bin");
    const QString bin = QFileDialog::getSaveFileName(parent, ChessBaseImport::tr("Save the PolyGlot book"), suggestion,
                                                     ChessBaseImport::tr("Opening books (*.bin)"));
    if (bin.isEmpty())
        return QString();
    // 40 half moves: enough for every opening; deeper books get very big.
    const int plies = 40;
    auto result = std::make_shared<mbc::book::CtgConvertResult>();
    QString error;
    const bool ok = runWithProgress(
        parent, ChessBaseImport::tr("Converting \"%1\"...").arg(QFileInfo(ctg).fileName()),
        [ctg, bin, result](Progress &p, QString *why) {
            return mbc::book::convertCtgToPolyglot(ctg, bin, plies, result.get(), why, [&p](int positions) {
                p.total = 0; // the number of positions is not known before
                p.done = positions;
                return !p.cancel;
            });
        },
        &error);
    if (!ok) {
        if (!result->cancelled && error != QLatin1String("cancelled"))
            QMessageBox::warning(parent, ChessBaseImport::tr("Convert a ChessBase book"),
                                 ChessBaseImport::tr("The book could not be converted:\n%1").arg(error));
        return QString();
    }
    QMessageBox::information(parent, ChessBaseImport::tr("Convert a ChessBase book"),
                             ChessBaseImport::tr("The PolyGlot book is ready: %1 positions, %2 moves.\n%3\n\n"
                                "Choose it in the new game dialog (opening book) or as engine book.")
                                 .arg(result->positions).arg(result->entries).arg(QDir::toNativeSeparators(bin)));
    return bin;
}

QString convertDatabase(QWidget *parent)
{
    const QString cbh = QFileDialog::getOpenFileName(parent, ChessBaseImport::tr("Convert a ChessBase database"),
                                                     lastDir(QDir::homePath()),
                                                     ChessBaseImport::tr("ChessBase databases (*.cbh);;All files (*)"));
    if (cbh.isEmpty())
        return QString();
    setLastDir(cbh);
    QDir().mkpath(datafolders::chessbooksFolder());
    const QString suggestion = datafolders::chessbooksFolder() + QLatin1Char('/') + QFileInfo(cbh).completeBaseName()
        + QStringLiteral(".pgn");
    const QString pgn = QFileDialog::getSaveFileName(parent, ChessBaseImport::tr("Save the games as PGN"), suggestion,
                                                     ChessBaseImport::tr("PGN files (*.pgn)"));
    if (pgn.isEmpty())
        return QString();
    auto result = std::make_shared<mbc::chessbase::ConvertResult>();
    const QString language = LanguageManager::activeLanguage();
    QString error;
    const bool ok = runWithProgress(
        parent, ChessBaseImport::tr("Converting \"%1\"...").arg(QFileInfo(cbh).fileName()),
        [cbh, pgn, result, language](Progress &p, QString *why) {
            return mbc::chessbase::convertToPgn(cbh, pgn, result.get(), why, [&p](int done, int total) {
                p.total = total;
                p.done = done;
                return !p.cancel;
            }, language);
        },
        &error);
    if (!ok) {
        if (!result->cancelled && error != QLatin1String("cancelled"))
            QMessageBox::warning(parent, ChessBaseImport::tr("Convert a ChessBase database"),
                                 ChessBaseImport::tr("The database could not be converted:\n%1").arg(error));
        return QString();
    }
    QString text = ChessBaseImport::tr("%n game(s) written to\n%1", nullptr, result->games).arg(QDir::toNativeSeparators(pgn));
    if (result->damaged > 0)
        text += QLatin1Char('\n') + ChessBaseImport::tr("%n game(s) could only be read in part.", nullptr, result->damaged);
    if (result->skipped > 0)
        text += QLatin1Char('\n') + ChessBaseImport::tr("%n record(s) skipped (deleted games, texts, Chess960).", nullptr, result->skipped);
    QMessageBox::information(parent, ChessBaseImport::tr("Convert a ChessBase database"), text);
    return pgn;
}

QString cacheFileFor(const QString &cbhPath)
{
    // the key: path, size and time of the files that hold games and annotations
    const QFileInfo info(cbhPath);
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(QByteArrayLiteral("mbchess-cbh-1|") + info.absoluteFilePath().toUtf8());
    const QString base = info.absolutePath() + QLatin1Char('/') + info.completeBaseName();
    for (const char *ext : { "cbh", "cbg", "cba", "cbp", "cbt" }) {
        const QFileInfo f(base + QLatin1Char('.') + QLatin1String(ext));
        hash.addData('|' + QByteArray::number(f.size()) + '|' + QByteArray::number(f.lastModified().toMSecsSinceEpoch()));
    }
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/chessbase/")
        + QString::fromLatin1(hash.result().toHex().left(16)) + QLatin1Char('/') + info.completeBaseName()
        + QStringLiteral(".pgn");
}

bool isCacheFile(const QString &pgnPath)
{
    const QString cache = QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                                          + QStringLiteral("/chessbase"));
    return QDir::cleanPath(QFileInfo(pgnPath).absoluteFilePath()).startsWith(cache + QLatin1Char('/'));
}

bool convertToCache(const QString &cbhPath, QString *error)
{
    const QString cache = cacheFileFor(cbhPath);
    if (QFileInfo(cache).isFile())
        return true;
    QDir().mkpath(QFileInfo(cache).absolutePath());
    return mbc::chessbase::convertToPgn(cbhPath, cache, nullptr, error, {}, LanguageManager::activeLanguage());
}

QString cachedPgn(QWidget *parent, const QString &cbhPath)
{
    const QString cache = cacheFileFor(cbhPath);
    if (QFileInfo(cache).isFile())
        return cache;
    QDir().mkpath(QFileInfo(cache).absolutePath());
    const QString language = LanguageManager::activeLanguage();
    QString error;
    auto result = std::make_shared<mbc::chessbase::ConvertResult>();
    const bool ok = runWithProgress(
        parent, ChessBaseImport::tr("Reading the ChessBase database \"%1\"...").arg(QFileInfo(cbhPath).fileName()),
        [cbhPath, cache, result, language](Progress &p, QString *why) {
            return mbc::chessbase::convertToPgn(cbhPath, cache, result.get(), why, [&p](int done, int total) {
                p.total = total;
                p.done = done;
                return !p.cancel;
            }, language);
        },
        &error);
    if (!ok) {
        if (!result->cancelled && error != QLatin1String("cancelled"))
            QMessageBox::warning(parent, ChessBaseImport::tr("Open game"), ChessBaseImport::tr("The ChessBase database could not be read:\n%1").arg(error));
        return QString();
    }
    return cache;
}

} // namespace chessbaseimport
