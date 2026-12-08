# mbChess application (Qt Widgets)
# SPDX-License-Identifier: GPL-3.0-or-later

include(../../common.pri)

TEMPLATE = app
TARGET   = mbchess
QT      += core gui widgets svg network
DESTDIR  = $$MBCHESS_BIN_DIR

# order matters for static linking: users before their dependencies
# (Android: over USB-OTG with the Android USB API instead, see src/libs/dgt/seriallink.h)
qtHaveModule(serialport)|android {
    !android: QT += serialport
    DEFINES += MBCHESS_HAVE_DGT
    mbchessLinkLib(dgt)
    HEADERS += dgtdialog.h
    SOURCES += dgtdialog.cpp
}
mbchessLinkLib(net)
mbchessLinkLib(pgn)
mbchessLinkLib(book)
mbchessLinkLib(engine)
mbchessLinkLib(gaviota)
mbchessLinkLib(syzygy)
mbchessLinkLib(chesscore)

HEADERS += \
    benchmark.h \
    chessbaseimport.h \
    betaexpiry.h \
    benchmarkdialog.h \
    benchmarkwindow.h \
    boardwidget.h \
    datafolders.h \
    chessclock.h \
    enginedialog.h \
    enginemanager.h \
    evalgraphwidget.h \
    gamelistwidget.h \
    gamemanager.h \
    online.h \
    camera.h \
    onlinepanel.h \
    opponents.h \
    trainer.h \
    trainingpanel.h \
    openingexplainer.h \
    openingexplorer.h \
    diagramexport.h \
    updatecheck.h \
    databaseeditor.h \
    repertoirereview.h \
    tutor.h \
    tutordialog.h \
    guitheme.h \
    soundplayer.h \
    tablebasedialog.h \
    engineanalysis.h \
    analysiscomment.h \
    gameanalyzer.h \
    variationboard.h \
    boardeditordialog.h \
    boardtrainingdialog.h \
    notationexplain.h \
    notationtrainerdialog.h \
    mastergamesdialog.h \
    chessschooldialog.h \
    schoollesson.h \
    schoolengine.h \
    tactics.h \
    ratedgame.h \
    players.h \
    clubsync.h \
    clubdialog.h \
    playerdialog.h \
    events.h \
    eventexport.h \
    tournamentwidgets.h \
    eventsdialog.h \
    ranking.h \
    rankingdialog.h \
    piecepalette.h \
    matesearchdialog.h \
    splashscreen.h \
    statusfield.h \
    tablebases.h \
    themes.h \
    notationwidget.h \
    newgamedialog.h \
    mainwindow.h \
    languagemanager.h \
    mobile.h \
    keepawake.h \
    fontutil.h \
    ../libs/compat/compat.h

SOURCES += \
    chessbaseimport.cpp \
    benchmark.cpp \
    betaexpiry.cpp \
    benchmarkdialog.cpp \
    benchmarkwindow.cpp \
    boardwidget.cpp \
    chessclock.cpp \
    enginedialog.cpp \
    enginemanager.cpp \
    evalgraphwidget.cpp \
    gamelistwidget.cpp \
    gamemanager.cpp \
    online.cpp \
    camera.cpp \
    onlinepanel.cpp \
    opponents.cpp \
    trainer.cpp \
    trainingpanel.cpp \
    openingexplainer.cpp \
    openingexplorer.cpp \
    diagramexport.cpp \
    updatecheck.cpp \
    databaseeditor.cpp \
    repertoirereview.cpp \
    tutor.cpp \
    tutordialog.cpp \
    guitheme.cpp \
    soundplayer.cpp \
    tablebasedialog.cpp \
    engineanalysis.cpp \
    gameanalyzer.cpp \
    variationboard.cpp \
    boardeditordialog.cpp \
    boardtrainingdialog.cpp \
    notationexplain.cpp \
    notationtrainerdialog.cpp \
    mastergamesdialog.cpp \
    chessschooldialog.cpp \
    schoollesson.cpp \
    schoolengine.cpp \
    tactics.cpp \
    ratedgame.cpp \
    players.cpp \
    clubsync.cpp \
    clubdialog.cpp \
    playerdialog.cpp \
    events.cpp \
    eventlogic.cpp \
    eventexport.cpp \
    tournamentwidgets.cpp \
    eventsdialog.cpp \
    ranking.cpp \
    rankingsource.cpp \
    rankingdialog.cpp \
    matesearchdialog.cpp \
    splashscreen.cpp \
    statusfield.cpp \
    tablebases.cpp \
    themes.cpp \
    notationwidget.cpp \
    newgamedialog.cpp \
    main.cpp \
    mainwindow.cpp \
    mobile.cpp \
    keepawake.cpp \
    languagemanager.cpp

# The themes are large: let rcc write an object file directly instead of a huge C++ file.
CONFIG += resources_big
RESOURCES += resources/resources.qrc resources/themes.qrc resources/school.qrc

# Move sounds, announcements and the camera window (games against another mbChess) need
# Qt Multimedia. Without it mbChess builds and
# runs silently (Qt Maintenance Tool: add "Qt Multimedia" to the kit to get sound).
# Keeping the device awake during a game (keepawake.cpp): Linux asks the desktop over D-Bus,
# macOS uses IOKit, Windows and Android need nothing extra.
unix:!macx:!android:qtHaveModule(dbus) {
    QT += dbus
    DEFINES += MBCHESS_HAVE_DBUS
}
macx: LIBS += -framework IOKit -framework CoreFoundation

qtHaveModule(multimedia) {
    QT += multimedia
    DEFINES += MBCHESS_HAVE_SOUND
    # Android: no camera window yet (it would need the camera permission at run time)
    !android: DEFINES += MBCHESS_HAVE_CAMERA
} else {
    message("mbChess: Qt Multimedia nicht gefunden - ohne Klaenge / no Qt Multimedia - no sound")
}

# --- Translations (German / English), compiled into the program ---
TRANSLATIONS += \
    ../../translations/mbchess_de.ts \
    ../../translations/mbchess_en.ts
CONFIG += lrelease embed_translations

# Qt's own German texts (Yes/No/Cancel of the standard dialogs) are embedded too, so that they
# work wherever mbChess is started from (windeployqt only writes a combined qt_de.qm).
QT_QM_DIR = $$[QT_INSTALL_TRANSLATIONS]
exists($$QT_QM_DIR/qtbase_de.qm) {
    QT_QRC = "<RCC><qresource prefix=\"/i18n\">"
    QT_QRC += "<file alias=\"qtbase_de.qm\">$$QT_QM_DIR/qtbase_de.qm</file>"
    QT_QRC += "</qresource></RCC>"
    write_file($$OUT_PWD/qt_translations.qrc, QT_QRC)
    RESOURCES += $$OUT_PWD/qt_translations.qrc
} else {
    message("mbChess: $$QT_QM_DIR/qtbase_de.qm fehlt - Standard-Knoepfe bleiben englisch / standard buttons stay English")
}

# Version name ("codename") from common.pri, as a generated header (it has spaces)
VERSION_HEADER = "$${LITERAL_HASH}define MBCHESS_CODENAME \"$$MBCHESS_CODENAME\""
write_file($$OUT_PWD/mbchess_codename.h, VERSION_HEADER)
INCLUDEPATH += $$OUT_PWD

# --- Platform specifics ---
win32 {
    HEADERS += htmlhelp.h
    SOURCES += htmlhelp_win.cpp
    VERSION = $$MBCHESS_VERSION_NUMBER
    QMAKE_TARGET_PRODUCT     = mbChess
    QMAKE_TARGET_DESCRIPTION = "mbChess chess GUI"
    QMAKE_TARGET_COPYRIGHT   = "(C) Michael Bergmann 2026, GPL-3.0-or-later"
    RC_ICONS = resources/icons/mbchess.ico
}
macx {
    TARGET = mbChess
    ICON   = resources/icons/mbchess.icns
    # own Info.plist: macOS asks before the camera is used and needs a reason for it
    QMAKE_INFO_PLIST = resources/macos/Info.plist
    VERSION = $$MBCHESS_VERSION_NUMBER                   # CFBundleShortVersionString
    QMAKE_TARGET_BUNDLE_PREFIX = io.github.mbergmann-sh  # -> io.github.mbergmann-sh.mbChess
    # disk image: qmake CONFIG+=installer (tools/make-macos-dmg.py)
}
# Android (Qt 6 for Android, kit "Android Qt 6.x Clang arm64-v8a"): see docs/ANDROID.md.
# android/ holds the manifest, the USB driver for DGT boards (Java) and the icons. The engines
# are built by engines/ into android/libs/<abi>/lib<engine>.so (executables, packed like
# libraries, the only place Android lets an app run programs from; see androidsupport.h).
android {
    lessThan(QT_MAJOR_VERSION, 6): error("mbChess fuer Android braucht Qt 6 / mbChess for Android needs Qt 6")
    HEADERS += androidsupport.h
    SOURCES += androidsupport.cpp
    ANDROID_PACKAGE_SOURCE_DIR = $$MBCHESS_ROOT/android
    # for android/build.gradle: where the finished APK is copied to (install/output)
    mbc_paths = "outputDir=$$MBCHESS_ROOT/install/output" "version=$$MBCHESS_VERSION"
    write_file($$MBCHESS_ROOT/android/mbchess-paths.properties, mbc_paths)
    ANDROID_VERSION_NAME = $$MBCHESS_VERSION
    # version code (must grow with every version, else Android refuses the update):
    # x.y.z-betaN -> x*100000000 + y*100000 + z*100 + N, x.y.z-rcN -> ... + 90 + N,
    # the final x.y.z gets 99: 1.0.0-beta1 -> 100000001, 1.0.0-rc1 -> 100000091,
    # 1.0.0 -> 100000099 (0.1.x builds had 1000 + x)
    mbc_v = $$split(MBCHESS_VERSION_NUMBER, .)
    mbc_n = $$replace(MBCHESS_VERSION_SUFFIX, [^0-9], )
    contains(MBCHESS_VERSION_SUFFIX, ^[rR][cC].*): mbc_n = $$num_add(90, $$mbc_n)
    isEmpty(MBCHESS_VERSION_SUFFIX): mbc_n = 99
    isEmpty(mbc_n): mbc_n = 0
    ANDROID_VERSION_CODE = $$num_add($$member(mbc_v, 0)00000000, $$member(mbc_v, 1)00000, $$member(mbc_v, 2)00, $$mbc_n)
    # Android 13 (API 33) and newer: the target devices (Lenovo TB125FU, Motorola moto g67)
    ANDROID_MIN_SDK_VERSION = 33
    ANDROID_TARGET_SDK_VERSION = 35
    OTHER_FILES += $$files($$MBCHESS_ROOT/android/*, true)

    # OpenSSL for https (Lichess, update check, downloads): Android has none for apps.
    # Qt Creator: Preferences > Devices > Android > "Download Android OpenSSL" puts it
    # into <Android SDK>/android_openssl; its openssl.pri adds the libraries to the APK.
    MBC_SDK = $$(ANDROID_SDK_ROOT)
    isEmpty(MBC_SDK): MBC_SDK = $$ANDROID_SDK_ROOT
    exists($$MBC_SDK/android_openssl/openssl.pri) {
        include($$MBC_SDK/android_openssl/openssl.pri)
    } else {
        message("mbChess: Android-OpenSSL fehlt (Qt Creator: Einstellungen > Geraete > Android > OpenSSL herunterladen) - ohne https")
    }

    # manuals into the APK; copied into the user folder at the start (main.cpp)
    exists($$MBCHESS_ROOT/docs/manual/mbChess-Handbuch.pdf) {
        android_manual_de.files = $$MBCHESS_ROOT/docs/manual/mbChess-Handbuch.pdf
        android_manual_de.path  = /assets/Handbuch
        INSTALLS += android_manual_de
    }
    exists($$MBCHESS_ROOT/docs/manual/mbChess-Manual.pdf) {
        android_manual_en.files = $$MBCHESS_ROOT/docs/manual/mbChess-Manual.pdf
        android_manual_en.path  = /assets/Manual
        INSTALLS += android_manual_en
    }
    # the book of the chess school (about 14 MB each; CONFIG+=no_schoolbook leaves it out)
    !no_schoolbook:exists($$MBCHESS_ROOT/docs/school-book/Lerne-Schach-mit-mbChess.pdf) {
        android_book_de.files = $$MBCHESS_ROOT/docs/school-book/Lerne-Schach-mit-mbChess.pdf
        android_book_de.path  = /assets/Handbuch
        INSTALLS += android_book_de
    }
    !no_schoolbook:exists($$MBCHESS_ROOT/docs/school-book/Learn-Chess-with-mbChess.pdf) {
        android_book_en.files = $$MBCHESS_ROOT/docs/school-book/Learn-Chess-with-mbChess.pdf
        android_book_en.path  = /assets/Manual
        INSTALLS += android_book_en
    }
}

unix:!macx:!android {
    target.path = /usr/bin
    desktop.files = ../../dist/linux/mbchess.desktop
    desktop.path  = /usr/share/applications
    icon.files    = resources/icons/mbchess.svg
    icon.path     = /usr/share/icons/hicolor/scalable/apps
    INSTALLS += target desktop icon
}

# Strings of the libraries are translated together with the program.
lupdate_only {
    SOURCES += ../libs/engine/uciengine.cpp ../libs/engine/xboard.cpp ../libs/dgt/dgtboard.cpp \
               ../libs/net/session.cpp ../libs/net/fics.cpp ../libs/net/lichess.cpp ../libs/net/lan.cpp \
               ../libs/net/club.cpp
}

# The manual (docs/manual) next to the program, as the Windows installer puts it:
# Handbuch/mbChess-Handbuch.pdf (German), Manual/mbChess-Manual.pdf (English).
# Help > Manual (F1) opens it; on Windows a .chm with the same name comes first.
# The help files (.chm, built by tools/build-manual.py) are copied on Windows only.
!android:exists($$MBCHESS_ROOT/docs/manual/mbChess-Handbuch.pdf) {
    manual_de.files = $$MBCHESS_ROOT/docs/manual/mbChess-Handbuch.pdf
    win32:exists($$MBCHESS_ROOT/docs/manual/mbChess-Handbuch.chm): \
        manual_de.files += $$MBCHESS_ROOT/docs/manual/mbChess-Handbuch.chm
    manual_de.path  = $$MBCHESS_BIN_DIR/Handbuch
    COPIES += manual_de
}
!android:exists($$MBCHESS_ROOT/docs/manual/mbChess-Manual.pdf) {
    manual_en.files = $$MBCHESS_ROOT/docs/manual/mbChess-Manual.pdf
    win32:exists($$MBCHESS_ROOT/docs/manual/mbChess-Manual.chm): \
        manual_en.files += $$MBCHESS_ROOT/docs/manual/mbChess-Manual.chm
    manual_en.path  = $$MBCHESS_BIN_DIR/Manual
    COPIES += manual_en
}
# The book of the chess school (docs/school-book, built by tools/school-book/run.sh) next to
# the manual of its language: Help > Book "Learn chess with mbChess" opens it.
!android:exists($$MBCHESS_ROOT/docs/school-book/Lerne-Schach-mit-mbChess.pdf) {
    schoolbook_de.files = $$MBCHESS_ROOT/docs/school-book/Lerne-Schach-mit-mbChess.pdf
    schoolbook_de.path  = $$MBCHESS_BIN_DIR/Handbuch
    COPIES += schoolbook_de
}
!android:exists($$MBCHESS_ROOT/docs/school-book/Learn-Chess-with-mbChess.pdf) {
    schoolbook_en.files = $$MBCHESS_ROOT/docs/school-book/Learn-Chess-with-mbChess.pdf
    schoolbook_en.path  = $$MBCHESS_BIN_DIR/Manual
    COPIES += schoolbook_en
}
