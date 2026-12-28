# Wrapper project for one engine.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The real project of each engine is engines/qmake/<name>.pro. It is not listed in
# SUBDIRS, because Qt Creator would then offer every engine as a program to run
# (and might start an engine instead of mbChess). Instead this "aux" project runs
# qmake and make for it as a build step. Qt Creator only sees the wrapper.
#
# Usage in engines/<name>.pro:   include(wrapper.pri)   and   mbchessEngineWrapper(<name>)
# Engines with SIMD code:          mbchessEngineWrapper(<name>, simd)
# also builds <name>-compat for processors without AVX2 (MBCHESS_ENGINE_COMPAT_CPU, engine.pri).

include(../common.pri)
include(cpu.pri)

TEMPLATE = aux
CONFIG  -= debug_and_release
QMAKE_EXTRA_TARGETS += first

# When an engine does not compile, make runs once more with g++'s if-conversion switched off:
# it only compiles what is missing. This helps when the compiler itself crashed ("internal
# compiler error", seen with the g++ 13.1 of Qt for Windows), also when that was by chance.
MBCHESS_ENGINE_RETRY =
!android:!cross_compile:if(win32-g++*|linux-g++*): \
    MBCHESS_ENGINE_RETRY = \"CC=$$QMAKE_CC -fno-if-conversion\" \"CXX=$$QMAKE_CXX -fno-if-conversion\"

defineTest(mbchessEngineWrapper) {
    name  = $$1
    simd  = $$2
    inner = $$PWD/qmake/$${name}.pro
    mk    = Makefile.$${name}.inner

    args = -spec $$shell_quote($$QMAKESPEC) $$shell_quote(MBCHESS_BUILD_ROOT=$$MBCHESS_BUILD_ROOT)
    !isEmpty(MBCHESS_ENGINE_CPU): args += MBCHESS_ENGINE_CPU=$$MBCHESS_ENGINE_CPU
    # Cross builds (Android kit in Qt Creator): the host qmake only knows the target Qt
    # through -qtconf; without it the engine's qmake finds no Qt ("found ").
    QTCONF = $$[QT_INSTALL_PREFIX]/bin/target_qt.conf
    exists($$QTCONF): args = -qtconf $$shell_quote($$QTCONF) $$args

    # Re-run qmake for the engine only when its project files change
    $${name}_qmake.target   = $$mk
    $${name}_qmake.depends  = $$inner $$PWD/engine.pri $$PWD/cpu.pri $$MBCHESS_ROOT/common.pri
    $${name}_qmake.commands = $(QMAKE) -o $$mk $$shell_quote($$shell_path($$inner)) $$args

    # Always ask the engine's Makefile; it only compiles what is missing or changed.
    # An engine that does not compile (e.g. an older compiler) only costs that engine:
    # mbChess, the other engines and the installer step are still built.
    $${name}_build.target   = $${name}_build
    $${name}_build.depends  = $$mk
    retry =
    !isEmpty(MBCHESS_ENGINE_RETRY): retry = $(MAKE) -f $$mk $$MBCHESS_ENGINE_RETRY ||
    $${name}_build.commands = $(MAKE) -f $$mk || $$retry \
        echo "mbChess: WARNUNG - Engine $$name nicht gebaut, siehe Fehler oben / WARNING - engine $$name not built, see the errors above"

    first.depends += $${name}_build
    QMAKE_EXTRA_TARGETS += $${name}_qmake $${name}_build

    # The same engine once more for processors without AVX2, after the normal build
    # (it shares the downloaded files, e.g. Arasan's network next to the program).
    equals(simd, simd):!isEmpty(MBCHESS_ENGINE_COMPAT_CPU) {
        cmk   = Makefile.$${name}.compat
        cargs = -spec $$shell_quote($$QMAKESPEC) $$shell_quote(MBCHESS_BUILD_ROOT=$$MBCHESS_BUILD_ROOT) \
                MBCHESS_ENGINE_CPU=$$MBCHESS_ENGINE_COMPAT_CPU MBCHESS_ENGINE_COMPAT=1
        $${name}_cqmake.target   = $$cmk
        $${name}_cqmake.depends  = $$inner $$PWD/engine.pri $$PWD/cpu.pri $$MBCHESS_ROOT/common.pri
        $${name}_cqmake.commands = $(QMAKE) -o $$cmk $$shell_quote($$shell_path($$inner)) $$cargs
        $${name}_compat.target   = $${name}_compat
        $${name}_compat.depends  = $$cmk $${name}_build
        !isEmpty(MBCHESS_ENGINE_RETRY): retry = $(MAKE) -f $$cmk $$MBCHESS_ENGINE_RETRY ||
        $${name}_compat.commands = $(MAKE) -f $$cmk || $$retry \
            echo "mbChess: WARNUNG - Engine $$name ohne AVX2 nicht gebaut / WARNING - engine $$name without AVX2 not built"
        first.depends += $${name}_compat
        QMAKE_EXTRA_TARGETS += $${name}_cqmake $${name}_compat
        export($${name}_cqmake.target)
        export($${name}_cqmake.depends)
        export($${name}_cqmake.commands)
        export($${name}_compat.target)
        export($${name}_compat.depends)
        export($${name}_compat.commands)
    }
    OTHER_FILES += $$inner

    export($${name}_qmake.target)
    export($${name}_qmake.depends)
    export($${name}_qmake.commands)
    export($${name}_build.target)
    export($${name}_build.depends)
    export($${name}_build.commands)
    export(first.depends)
    export(QMAKE_EXTRA_TARGETS)
    export(OTHER_FILES)
    return(true)
}
