// SPDX-License-Identifier: GPL-3.0-or-later
#include "androidsupport.h"

#include <engine/uciengine.h>

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJniObject>
#include <QStandardPaths>
#include <QtCore/qcoreapplication_platform.h>

namespace androidsupport {

namespace {

QJniObject context()
{
    return QNativeInterface::QAndroidApplication::context();
}

// The engines mbChess knows (lib<name>.so in the APK).
const char *const kEngines[] = { "stockfish", "stockfish-dev", "arasan", "fruit", "toga", "glaurung", "gnuchess",
                                 "viridithas", "texel", "patricia", "tarrasch", "rodent", "phalanx", "sjeng" };

void copyTree(const QString &from, const QString &to)
{
    QDirIterator it(from, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString file = it.next();
        const QString rel = QDir(from).relativeFilePath(file);
        const QString dest = QDir(to).filePath(rel);
        const QFileInfo src(file), dst(dest);
        if (dst.exists() && dst.size() == src.size())
            continue;
        QDir().mkpath(dst.absolutePath());
        QFile::remove(dest);
        if (QFile::copy(file, dest))
            QFile::setPermissions(dest, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
    }
}

} // namespace

QString nativeLibraryDir()
{
    const QJniObject info = context().callObjectMethod("getApplicationInfo", "()Landroid/content/pm/ApplicationInfo;");
    if (!info.isValid())
        return QString();
    return info.getObjectField("nativeLibraryDir", "Ljava/lang/String;").toString();
}

QString userFolder()
{
    static QString folder = [] {
        const QJniObject dir = context().callObjectMethod("getExternalFilesDir", "(Ljava/lang/String;)Ljava/io/File;",
                                                          static_cast<jstring>(nullptr));
        QString path;
        if (dir.isValid())
            path = dir.callObjectMethod("getAbsolutePath", "()Ljava/lang/String;").toString();
        if (path.isEmpty())
            path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        return path;
    }();
    return folder;
}

void copyAssets(const QString &assetFolder, const QString &target)
{
    copyTree(QStringLiteral("assets:/") + assetFolder, target);
}

void prepareEngines()
{
    const QString libDir = nativeLibraryDir();
    const QString engines = mbc::engine::enginesDirectory();
    QDir().mkpath(engines);
    for (const char *e : kEngines) {
        const QString name = QLatin1String(e);
        const QString lib = QDir(libDir).filePath(QStringLiteral("lib%1.so").arg(name));
        const QString folder = QDir(engines).filePath(name);
        const QString link = QDir(folder).filePath(name);
        if (!QFileInfo::exists(lib)) {
            qInfo("mbChess: engine %s not in the package (%s)", e, qPrintable(lib));
            QFile::remove(link); // an engine of an older version that is gone now
            continue;
        }
        // for "adb logcat -s mbChess": which engines there are and whether they can be run
        qInfo("mbChess: engine %s -> %s (%s)", e, qPrintable(lib),
              QFileInfo(lib).isExecutable() ? "executable" : "NOT executable");
        QDir().mkpath(folder);
        // nativeLibraryDir changes with every update of the app: renew the link
        if (QFileInfo(link).symLinkTarget() != lib) {
            QFile::remove(link);
            if (!QFile::link(lib, link))
                qWarning("mbChess: cannot link engine %s", e);
        }
        copyTree(QStringLiteral("assets:/engines/") + name, folder);
    }
}

} // namespace androidsupport
