# CPU features of the engines, used by engine.pri (each engine) and wrapper.pri (builds).
# SPDX-License-Identifier: GPL-3.0-or-later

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

# Engines with SIMD code are built twice on x86-64 PCs (Windows, Linux): for AVX2 (fast) and,
# as <engine>-compat, for SSE4.1 + POPCNT (every x86-64 CPU since about 2008). mbChess starts
# the second one on processors without AVX2/BMI2 (e.g. Ivy Bridge laptops), where the AVX2
# build would crash right at the start ("illegal instruction"). Leave it out with
#   qmake CONFIG+=no_engine_compat
MBCHESS_ENGINE_COMPAT_CPU =
!android:!macx:!no_engine_compat:equals(MBCHESS_ENGINE_CPU, avx2): MBCHESS_ENGINE_COMPAT_CPU = sse41
