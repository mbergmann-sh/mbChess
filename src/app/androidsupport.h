// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - Android specifics (only built for Android).
//
// Engines: Android only executes programs from the app's native library folder (W^X
// since Android 10). The engines are therefore packed into the APK as
// lib<engine>.so (they are normal executables, see engines/engine.pri) and Android
// extracts them to nativeLibraryDir. At every start prepareEngines() makes
//   <app files>/engines/<engine>/<engine>  ->  <nativeLibraryDir>/lib<engine>.so
// symbolic links plus the engine's data files (assets/engines/<engine>/), so the rest of
// mbChess sees the usual "engines/<name>/<name>" layout and the engines find their
// network and book files next to themselves.
//
// User folder: the data folders (Openings, Chessbooks, Syzygy, ...) live in the app's
// external folder, Android/data/io.github.mbergmann_sh.mbchess/files, which a PC reaches
// over the USB cable.
#pragma once

#include <QString>

namespace androidsupport {

QString nativeLibraryDir();
QString userFolder();
void prepareEngines();
// Manuals and other documents from the APK assets into the user folder (once per version).
void copyAssets(const QString &assetFolder, const QString &target);

} // namespace androidsupport
