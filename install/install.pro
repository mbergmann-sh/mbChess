# mbChess - installer / package as the last build step (Windows, Linux, macOS).
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Only built with  qmake CONFIG+=installer  (see mbChess.pro). Windows: runs
# make-installer.ps1, which deploys Qt with windeployqt and builds both
# installers with the Qt Installer Framework into install/output. Linux: .tar.gz
# and .deb; macOS: .dmg (tools/make-macos-dmg.py).

include(../common.pri)

TEMPLATE = aux
CONFIG  -= debug_and_release
QMAKE_EXTRA_TARGETS += first

win32 {
    script = $$shell_path($$PWD/make-installer.ps1)
    first.commands = powershell -NoProfile -ExecutionPolicy Bypass -File $$shell_quote($$script) \
        -BuildDir $$shell_quote($$shell_path($$MBCHESS_BUILD_ROOT)) \
        -QtBinDir $$shell_quote($$shell_path($$[QT_INSTALL_BINS]))
} else:unix:!macx:!android {
    # Linux: the build as .tar.gz for the beta testers (tools/make-linux-package.py)
    # and as Debian package install/output/mbchess_<version>_<arch>.deb (tools/make-deb.py).
    # Without the .deb:  qmake6 CONFIG+=installer CONFIG+=no_deb
    first.commands = python3 $$shell_quote($$MBCHESS_ROOT/tools/make-linux-package.py) \
        --build-dir $$shell_quote($$MBCHESS_BUILD_ROOT)
    !no_deb: first.commands += && python3 $$shell_quote($$MBCHESS_ROOT/tools/make-deb.py) \
        --build-dir $$shell_quote($$MBCHESS_BUILD_ROOT)
} else:macx {
    # macOS: disk image install/output/mbChess-<version>-macos10.15-<arch>.dmg
    # (macdeployqt + hdiutil, tools/make-macos-dmg.py)
    first.commands = python3 $$shell_quote($$MBCHESS_ROOT/tools/make-macos-dmg.py) \
        --build-dir $$shell_quote($$MBCHESS_BUILD_ROOT) \
        --qt-bin-dir $$shell_quote($$[QT_INSTALL_BINS])
} else {
    first.commands = @echo "mbChess: the installer is only built on Windows, Linux and macOS"
}

OTHER_FILES += \
    make-installer.ps1 \
    make-installer.bat \
    README.md \
    ../tools/make-linux-package.py \
    ../tools/make-deb.py \
    ../tools/make-macos-dmg.py \
    ../tools/install-build-deps.sh \
    config/controlscript.qs \
    packages/mbchess.app/meta/installscript.qs \
    packages/mbchess.manual/meta/installscript.qs \
    packages/mbchess.schoolbook/meta/installscript.qs \
    license/license_de.txt \
    license/license_en.txt
