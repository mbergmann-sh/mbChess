// SPDX-License-Identifier: GPL-3.0-or-later
#include "tablebases.h"

#include "datafolders.h"

#include <engine/uciengine.h>
#include <gaviota/gaviotatb.h>
#include <syzygy/syzygytb.h>

#include <QCoreApplication>

#include <QDir>
#include <QFileInfo>
#include <QSettings>

namespace tablebases {

bool enabled()
{
    return QSettings().value(QStringLiteral("tablebases/use"), true).toBool();
}

void setEnabled(bool on)
{
    QSettings().setValue(QStringLiteral("tablebases/use"), on);
}

QString folder()
{
    const QString f = QSettings().value(QStringLiteral("tablebases/folder")).toString();
    return f.isEmpty() ? datafolders::syzygyFolder() : f;
}

void setFolder(const QString &path)
{
    // the default is not stored, so that it follows the program folder
    QSettings s;
    if (QDir::cleanPath(path) == QDir::cleanPath(datafolders::syzygyFolder()))
        s.remove(QStringLiteral("tablebases/folder"));
    else
        s.setValue(QStringLiteral("tablebases/folder"), QDir::cleanPath(path));
}

QString activePath()
{
    if (!enabled())
        return QString();
    const QString f = folder();
    return status(f).wdl > 0 ? QDir::toNativeSeparators(QFileInfo(f).absoluteFilePath()) : QString();
}

QString gaviotaFolder()
{
    const QString f = QSettings().value(QStringLiteral("tablebases/gaviotaFolder")).toString();
    return f.isEmpty() ? datafolders::gaviotaFolder() : f;
}

void setGaviotaFolder(const QString &path)
{
    QSettings s;
    if (QDir::cleanPath(path) == QDir::cleanPath(datafolders::gaviotaFolder()))
        s.remove(QStringLiteral("tablebases/gaviotaFolder"));
    else
        s.setValue(QStringLiteral("tablebases/gaviotaFolder"), QDir::cleanPath(path));
}

QString gaviotaActivePath()
{
    if (!enabled())
        return QString();
    const QString f = gaviotaFolder();
    return gaviotaStatus(f).wdl > 0 ? QDir::toNativeSeparators(QFileInfo(f).absoluteFilePath()) : QString();
}

QStringList tableNames(int maxPieces)
{
    // The same order as the Syzygy probing code (tbcore.c, init_tablebases).
    static const char pc[] = "KQRBNP";
    QStringList names;
    auto add = [&names](const QString &n) { names << n; };
    for (int i = 1; i < 6; ++i)
        add(QStringLiteral("K%1vK").arg(QLatin1Char(pc[i])));
    if (maxPieces >= 4) {
        for (int i = 1; i < 6; ++i)
            for (int j = i; j < 6; ++j)
                add(QStringLiteral("K%1vK%2").arg(QLatin1Char(pc[i])).arg(QLatin1Char(pc[j])));
        for (int i = 1; i < 6; ++i)
            for (int j = i; j < 6; ++j)
                add(QStringLiteral("K%1%2vK").arg(QLatin1Char(pc[i])).arg(QLatin1Char(pc[j])));
    }
    if (maxPieces >= 5) {
        for (int i = 1; i < 6; ++i)
            for (int j = i; j < 6; ++j)
                for (int k = 1; k < 6; ++k)
                    add(QStringLiteral("K%1%2vK%3").arg(QLatin1Char(pc[i])).arg(QLatin1Char(pc[j])).arg(QLatin1Char(pc[k])));
        for (int i = 1; i < 6; ++i)
            for (int j = i; j < 6; ++j)
                for (int k = j; k < 6; ++k)
                    add(QStringLiteral("K%1%2%3vK").arg(QLatin1Char(pc[i])).arg(QLatin1Char(pc[j])).arg(QLatin1Char(pc[k])));
    }
    return names;
}

Status status(const QString &folderPath)
{
    Status st;
    const QDir dir(folderPath);
    const QStringList names = tableNames(5);
    st.expected = int(names.size());
    if (!dir.exists())
        return st;
    bool complete[6] = { true, true, true, true, true, true };
    for (const QString &n : names) {
        const int pieces = int(n.size()) - 1; // without the "v"
        const QFileInfo w(dir.filePath(n + QStringLiteral(".rtbw")));
        if (w.isFile() && w.size() > 0)
            ++st.wdl;
        else
            complete[pieces] = false;
        const QFileInfo z(dir.filePath(n + QStringLiteral(".rtbz")));
        if (z.isFile() && z.size() > 0)
            ++st.dtz;
    }
    for (int p = 3; p <= 5 && complete[p]; ++p)
        st.completeUpTo = p;
    return st;
}

Status gaviotaStatus(const QString &folderPath)
{
    // Gaviota names the tables in lower case without the "v": KRPvKR -> krpkr.gtb.cp4
    Status st;
    const QDir dir(folderPath);
    const QStringList names = tableNames(5);
    st.expected = int(names.size());
    if (folderPath.isEmpty() || !dir.exists())
        return st;
    bool complete[6] = { true, true, true, true, true, true };
    for (const QString &n : names) {
        const int pieces = int(n.size()) - 1;
        QString file = n.toLower();
        file.remove(QLatin1Char('v'));
        const QFileInfo fi(dir.filePath(file + QStringLiteral(".gtb.cp4")));
        if (fi.isFile() && fi.size() > 0)
            ++st.wdl;
        else
            complete[pieces] = false;
    }
    for (int p = 3; p <= 5 && complete[p]; ++p)
        st.completeUpTo = p;
    return st;
}

void openGaviotaForGui()
{
    const QString path = gaviotaActivePath();
    if (path.isEmpty())
        mbc::gaviota::close();
    else
        mbc::gaviota::open(QDir::fromNativeSeparators(path));
    // Syzygy: the program probes the same tables as the engines (analysis, opening tree)
    const QString syzygy = activePath();
    if (syzygy.isEmpty())
        mbc::syzygy::close();
    else
        mbc::syzygy::open(QDir::fromNativeSeparators(syzygy));
}

QString wdlText(int wdl, bool whiteToMove)
{
    // wdl from the side to move's view -> text from the board's view
    const bool whiteWins = (wdl > 0) == whiteToMove;
    switch (wdl) {
    case mbc::syzygy::Win:
    case mbc::syzygy::Loss:
        return whiteWins ? QCoreApplication::translate("tablebases", "White wins")
                         : QCoreApplication::translate("tablebases", "Black wins");
    case mbc::syzygy::CursedWin:
    case mbc::syzygy::BlessedLoss:
        return whiteWins ? QCoreApplication::translate("tablebases", "White wins, but draw by the 50-move rule")
                         : QCoreApplication::translate("tablebases", "Black wins, but draw by the 50-move rule");
    default:
        return QCoreApplication::translate("tablebases", "Draw");
    }
}

QString syzygyText(const mbc::Position &pos)
{
    if (!mbc::syzygy::canProbe(pos))
        return QString();
    QVector<mbc::syzygy::MoveResult> moves;
    int wdl = 0, dtz = 0;
    if (!mbc::syzygy::probeRoot(pos, &moves, &wdl, &dtz)) {
        if (!mbc::syzygy::probeWdl(pos, &wdl))
            return QString();
        dtz = 0;
    }
    QString s = wdlText(wdl, pos.sideToMove() == mbc::White);
    if (wdl != 0 && dtz > 0)
        //: DTZ = distance to zeroing (half moves to the next capture or pawn move)
        s += QCoreApplication::translate("tablebases", " (DTZ %1)").arg(dtz);
    return s;
}

int syzygyLargest()
{
    return mbc::syzygy::largest();
}

QString gaviotaText(const mbc::Position &pos)
{
    mbc::gaviota::Result r;
    if (!mbc::gaviota::isOpen() || !mbc::gaviota::probe(pos, &r))
        return syzygyText(pos);
    switch (r.kind) {
    case mbc::gaviota::Result::Draw:
        return QCoreApplication::translate("tablebases", "Draw");
    case mbc::gaviota::Result::WhiteMates:
        return r.plies == 0 ? QCoreApplication::translate("tablebases", "White has mated")
                            : QCoreApplication::translate("tablebases", "White mates in %n move(s)", nullptr,
                                                          r.movesToMate());
    case mbc::gaviota::Result::BlackMates:
        return r.plies == 0 ? QCoreApplication::translate("tablebases", "Black has mated")
                            : QCoreApplication::translate("tablebases", "Black mates in %n move(s)", nullptr,
                                                          r.movesToMate());
    }
    return QString();
}

bool isTablebaseOption(const QString &name)
{
    return name.compare(QLatin1String("SyzygyPath"), Qt::CaseInsensitive) == 0
        || name.compare(QLatin1String("GaviotaTbPath"), Qt::CaseInsensitive) == 0;
}

void applyToEngine(mbc::engine::UciEngine *engine, const QString &path, const QString &gaviotaPath)
{
    // Stockfish, Arasan, Viridithas, Texel and Patricia use "SyzygyPath"; for Crafty
    // the XBoard layer offers the same name and turns it into "tbpath" + "egtb".
    // Without tables the engine keeps its default (no tables).
    if (!path.isEmpty() && engine->hasOption(QStringLiteral("SyzygyPath")))
        engine->setOption(QStringLiteral("SyzygyPath"), path);
    // Texel: "GaviotaTbPath" (and a bigger cache than its 1 MB default)
    if (!gaviotaPath.isEmpty() && engine->hasOption(QStringLiteral("GaviotaTbPath"))) {
        engine->setOption(QStringLiteral("GaviotaTbPath"), gaviotaPath);
        if (engine->hasOption(QStringLiteral("GaviotaTbCache")))
            engine->setOption(QStringLiteral("GaviotaTbCache"), QStringLiteral("16"));
    }
}

} // namespace tablebases
