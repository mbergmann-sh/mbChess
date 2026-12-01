# Shared settings for building a UCI engine from its upstream sources.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Each engine is a plain console program, compiled with the same compiler as
# mbChess (MinGW on Windows, gcc/clang on Linux and macOS), and placed in
#   <program folder>/engines/<engine>/
# "make" only compiles what is missing or changed; finished engines are left alone.
# Network files that are too large for the repository are downloaded once with
# curl (part of Windows 10/11, Linux and macOS).

include(../common.pri)

TEMPLATE = app
CONFIG  += console release warn_off
CONFIG  -= qt app_bundle warn_on debug
CONFIG  += object_parallel_to_source   # same file names in different folders

# Optimise for speed instead of Qt's default -O2.
QMAKE_CXXFLAGS_RELEASE -= -O2
QMAKE_CXXFLAGS_RELEASE += -O3
QMAKE_CFLAGS_RELEASE   -= -O2
QMAKE_CFLAGS_RELEASE   += -O3

# The engines do not use any mbChess code or settings.
DEFINES =
INCLUDEPATH =

# Windows: link the C++ runtime and winpthreads statically, so that the engine
# runs without MinGW DLLs next to it.
win32-g++: QMAKE_LFLAGS += -static -static-libgcc -static-libstdc++
unix:!macx:!android: LIBS += -lpthread

# Android: Qt builds "app" projects as shared libraries there. The engines are real
# executables (PIE), with the C++ runtime linked in, named lib<engine>.so and written into
# android/libs/<abi>/ of the package folder: Android only lets an app start programs from its
# native library folder, and only files named lib*.so get there (src/app/androidsupport.h).
android {
    CONFIG += android_app                        # keep TARGET, no -soname
    CONFIG -= android_install android_deployment_settings
    QMAKE_LFLAGS_APP = -Wl,--build-id=sha1 -Wl,-z,noexecstack -pie
    QMAKE_LFLAGS += -static-libstdc++
    QMAKE_CFLAGS_RELEASE   = -O3
    QMAKE_CXXFLAGS_RELEASE = -O3
    MBCHESS_ANDROID_ABI = $$ANDROID_TARGET_ARCH
    isEmpty(MBCHESS_ANDROID_ABI): MBCHESS_ANDROID_ABI = $$QT_ARCH
}

# CPU features. Default: x86-64 with AVX2 (every Intel/AMD CPU since about 2015),
# Apple Silicon / ARM64 with NEON. Override for old CPUs with
#   qmake MBCHESS_ENGINE_CPU=sse41      (or: generic)
# macOS on Intel: SSE4.1, because many Macs that run Catalina (2012/2013 models with
# Ivy Bridge CPUs) have no AVX2.
isEmpty(MBCHESS_ENGINE_CPU) {
    macx:contains(QT_ARCH, x86_64): MBCHESS_ENGINE_CPU = sse41
    else: contains(QT_ARCH, x86_64): MBCHESS_ENGINE_CPU = avx2
    else: contains(QT_ARCH, arm64)|contains(QT_ARCH, aarch64)|contains(QT_ARCH, arm64-v8a): MBCHESS_ENGINE_CPU = neon
    else: MBCHESS_ENGINE_CPU = generic
}

# mbchessEngineDir(name): the engine goes to <program folder>/engines/<name>,
# its object files to obj/<name> in the build folder.
# MBCHESS_ENGINE_DATA: where the engine's own files go (networks, books): next to it, on
# Android into the APK assets (copied next to the engine link at the start).
defineTest(mbchessEngineDir) {
    android {
        DESTDIR = $$MBCHESS_ROOT/android/libs/$$MBCHESS_ANDROID_ABI
        MBCHESS_ENGINE_DATA = $$MBCHESS_ROOT/android/assets/engines/$$1
        TARGET = lib$${1}.so
        export(TARGET)
        mkpath($$DESTDIR)
        mkpath($$MBCHESS_ENGINE_DATA)
    } else {
        DESTDIR = $$MBCHESS_ENGINE_DIR/$$1
        MBCHESS_ENGINE_DATA = $$DESTDIR
    }
    OBJECTS_DIR = obj/$$1
    export(DESTDIR)
    export(MBCHESS_ENGINE_DATA)
    export(OBJECTS_DIR)
    return(true)
}

# mbchessDownload(id, file, url1 [, url2 ...]): download a file once.
# It becomes a prerequisite of the program (app projects) or of the default
# target (aux projects). curl writes <file>.part, which is only renamed after a
# successful download, so an aborted download is simply retried by the next "make".
# The rule is a named step that checks for the file itself ("if not exist" on Windows
# hosts, "test -f" elsewhere) instead of a rule named after the file: with the Android
# kit on Windows, make wrote the file path in two spellings (D:/... and D:\...) and
# stopped with "No rule to make target ...nnue".
defineTest(mbchessDownload) {
    id   = $${1}_download   # not the project name itself (aux projects: TARGET)
    file = $$2
    urls = $$member(ARGS, 2, -1)
    part = $$shell_quote($$shell_path($${file}.part))
    cmds =
    for (url, urls) {
        !isEmpty(cmds): cmds += ||
        cmds += curl -L --fail --retry 2 -o $$part $$shell_quote($$url)
    }
    # The brackets matter: cmd.exe reads "a || b && c" as "a || (b && c)".
    get = ( $$cmds ) && $(MOVE) $$part $$shell_quote($$shell_path($$file))
    equals(QMAKE_HOST.os, Windows): \
        $${id}.commands = if not exist $$shell_quote($$system_path($$file)) ( $$get )
    else: \
        $${id}.commands = test -f $$shell_quote($$file) || ( $$get )
    $${id}.target = $$id
    QMAKE_EXTRA_TARGETS += $$id
    PRE_TARGETDEPS += $$id
    first.depends += $$id
    export($${id}.target)
    export($${id}.commands)
    export(QMAKE_EXTRA_TARGETS)
    export(PRE_TARGETDEPS)
    export(first.depends)
    return(true)
}
