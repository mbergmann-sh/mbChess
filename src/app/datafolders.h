// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - data folders next to the program (as in Fritz): "Openings" for opening books
// (PolyGlot .bin), "Chessbooks" for game databases (PGN) the engine learns from and
// "Syzygy" and "Gaviota" for endgame tablebases (.rtbw/.rtbz, .gtb.cp4), "Training" for
// more puzzles.
// macOS: the program folder lies inside the signed, often read-only app bundle, so the
// data folders are in ~/Library/Application Support/mbChess there (Finder: Go > Go to
// Folder, ~/Library/Application Support/mbChess).
// Android: the app's external folder Android/data/io.github.mbergmann_sh.mbchess/files
// (reachable from a PC over the USB cable), see androidsupport.h.
#pragma once

#ifdef Q_OS_ANDROID
#include "androidsupport.h"
#endif

#include <QCoreApplication>
#include <QDir>
#include <QString>

namespace datafolders {

// Folder that holds the data folders: next to the program, on macOS the user's
// Application Support folder.
inline QString baseFolder()
{
#if defined(Q_OS_MACOS)
    return QDir::homePath() + QStringLiteral("/Library/Application Support/mbChess");
#elif defined(Q_OS_ANDROID)
    return androidsupport::userFolder();
#else
    return QCoreApplication::applicationDirPath();
#endif
}

inline QString openingsFolder()
{
    return baseFolder() + QStringLiteral("/Openings");
}

inline QString chessbooksFolder()
{
    return baseFolder() + QStringLiteral("/Chessbooks");
}

inline QString syzygyFolder()
{
    return baseFolder() + QStringLiteral("/Syzygy");
}

inline QString gaviotaFolder()
{
    return baseFolder() + QStringLiteral("/Gaviota");
}

// More puzzles for Training > Find the mate (mate2*.txt in the mbChess format, Lichess CSV).
inline QString trainingFolder()
{
    return baseFolder() + QStringLiteral("/Training");
}

// Creates the folders if they are missing (fails silently where the program folder
// is read-only).
inline void create()
{
    QDir().mkpath(openingsFolder());
    QDir().mkpath(chessbooksFolder());
    QDir().mkpath(syzygyFolder());
    QDir().mkpath(gaviotaFolder());
    QDir().mkpath(trainingFolder());
}

} // namespace datafolders
