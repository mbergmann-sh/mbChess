# Stockfish (dev): the development version (master branch), sources in stockfish-dev/src,
# updated with tools/update-stockfish-dev.py. Installed as engines/stockfish-dev next to
# Stockfish 19, shown as "Stockfish (dev)".
#
# The neural network (about 100 MB) is not part of the repository. It is
# downloaded once into the build folder by ../stockfish_dev_net.pro, which is built
# first, and embedded into the program (incbin reads it relative to the build folder).
# The source list is taken from the folders, so new upstream files need no change here.
include(../engine.pri)
include(../stockfish-dev/stockfish_dev_net.pri)

TARGET = stockfish-dev
mbchessEngineDir(stockfish-dev)
CONFIG -= object_parallel_to_source   # file names are unique

SF = $$PWD/../stockfish-dev/src
SOURCES += $$files($$SF/*.cpp) $$files($$SF/syzygy/*.cpp) \
           $$files($$SF/nnue/*.cpp) $$files($$SF/nnue/features/*.cpp)
HEADERS += $$files($$SF/*.h) $$files($$SF/nnue/*.h)

# "id name Stockfish dev-<date>-<commit>", as the upstream Makefile does with git
!isEmpty(SFDEV_SHA):  DEFINES += GIT_SHA=$$SFDEV_SHA
!isEmpty(SFDEV_DATE): DEFINES += GIT_DATE=$$SFDEV_DATE

QMAKE_CXXFLAGS += -fno-exceptions -funroll-loops
DEFINES += NDEBUG ARCH=mbchess-$$MBCHESS_ENGINE_CPU

contains(QT_ARCH, .*64.*): DEFINES += IS_64BIT

equals(MBCHESS_ENGINE_CPU, avx2) {
    DEFINES += USE_AVX2 USE_SSE41 USE_SSSE3 USE_SSE2 USE_POPCNT
    QMAKE_CXXFLAGS += -msse -msse2 -msse3 -mssse3 -msse4.1 -mpopcnt -mavx2 -mbmi
} else: equals(MBCHESS_ENGINE_CPU, sse41) {
    DEFINES += USE_SSE41 USE_SSSE3 USE_SSE2 USE_POPCNT
    QMAKE_CXXFLAGS += -msse -msse2 -msse3 -mssse3 -msse4.1 -mpopcnt
} else: equals(MBCHESS_ENGINE_CPU, neon) {
    DEFINES += USE_NEON=8 USE_POPCNT
    macx: DEFINES += USE_NEON_DOTPROD
    macx: QMAKE_CXXFLAGS += -march=armv8.2-a+dotprod
} else {
    contains(QT_ARCH, x86_64) {
        DEFINES += USE_SSE2
        QMAKE_CXXFLAGS += -msse -msse2
    } else {
        DEFINES += NO_PREFETCH
    }
}

