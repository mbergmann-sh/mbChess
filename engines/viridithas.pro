# Viridithas by Cosmo Bobak (AGPL-3.0), written in Rust, sources in viridithas/
#
# Needs Rust 1.93 or newer (https://rustup.rs). engines.pro skips this engine
# when "cargo" is not found. The neural network (CC0) is not part of the
# repository: it is downloaded once from the latest release of
# https://github.com/cosmobobak/viridithas-networks into viridithas/viridithas.nnue.zst,
# where Viridithas' build script expects it, and embedded into the program.
include(engine.pri)

TEMPLATE = aux
QMAKE_EXTRA_TARGETS += first
mbchessEngineDir(viridithas)
mkpath($$DESTDIR)

VIRI     = $$PWD/viridithas
VIRI_NET = $$VIRI/viridithas.nnue.zst
VIRI_API = https://api.github.com/repos/cosmobobak/viridithas-networks/releases/latest
win32 {
    VIRI_EXE = viridithas.exe
    viri_net.commands = powershell -NoProfile -Command \
        \"Invoke-WebRequest -OutFile '$$shell_path($${VIRI_NET}.part)' -Uri (Invoke-RestMethod $$VIRI_API).assets[0].browser_download_url\" \
        && $(MOVE) $$shell_quote($$shell_path($${VIRI_NET}.part)) $$shell_quote($$shell_path($$VIRI_NET))
} else {
    VIRI_EXE = viridithas
    viri_net.commands = curl -sL --fail $$VIRI_API | grep -o \'\"browser_download_url\": *\"[^\"]*\' | head -n 1 \
        | sed \'s/.*\"//\' | xargs curl -L --fail -o $$shell_quote($${VIRI_NET}.part) \
        && $(MOVE) $$shell_quote($${VIRI_NET}.part) $$shell_quote($$VIRI_NET)
}
viri_net.target = $$VIRI_NET

# Viridithas has only AVX2/AVX-512 code for x86 (src/nnue/simd.rs), so on x86-64 it is always
# built for x86-64-v3 (AVX2, BMI2, FMA), also when the other engines are built for SSE4.1
# (macOS on Intel, MBCHESS_ENGINE_CPU=sse41/generic): a build for an older target still runs
# AVX2 code, just mixed with code for the older target, and crashed (Intel MacBook 2019).
# On processors without AVX2 mbChess hides Viridithas (needsAvx2() in uciengine.cpp).
VIRI_CPU =
!android:contains(QT_ARCH, x86_64): VIRI_CPU = x86-64-v3
!isEmpty(VIRI_CPU): VIRI_RUSTC_ARGS = -- -C target-cpu=$$VIRI_CPU

VIRI_TARGET_DIR = $$OUT_PWD/obj/viridithas
viri_exe.target   = $$DESTDIR/$$VIRI_EXE
viri_exe.depends  = $$VIRI_NET
# macOS: same oldest system as mbChess (common.pri)
macx: VIRI_ENV = MACOSX_DEPLOYMENT_TARGET=$$QMAKE_MACOSX_DEPLOYMENT_TARGET
viri_exe.commands = +$$VIRI_ENV cargo rustc --release --manifest-path $$shell_quote($$shell_path($$VIRI/Cargo.toml)) \
                        --target-dir $$shell_quote($$shell_path($$VIRI_TARGET_DIR)) $$VIRI_RUSTC_ARGS \
                    && $(COPY_FILE) $$shell_quote($$shell_path($$VIRI_TARGET_DIR/release/$$VIRI_EXE)) \
                                    $$shell_quote($$shell_path($$DESTDIR/$$VIRI_EXE))

# Android: cross-compiled with the NDK's clang as linker (rustup target add aarch64-linux-android),
# packed as libviridithas.so like the other engines (engine.pri).
android {
    VIRI_RUST_TARGET = aarch64-linux-android
    VIRI_LINKER = $$NDK_LLVM_PATH/bin/aarch64-linux-android$${ANDROID_MIN_SDK_VERSION}-clang
    equals(QMAKE_HOST.os, Windows): VIRI_LINKER = $${VIRI_LINKER}.cmd
    viri_exe.target   = $$DESTDIR/libviridithas.so
    viri_exe.commands = cargo rustc --release --manifest-path $$shell_quote($$shell_path($$VIRI/Cargo.toml)) \
                            --target $$VIRI_RUST_TARGET \
                            --config $$shell_quote(target.$${VIRI_RUST_TARGET}.linker=\"$$VIRI_LINKER\") \
                            --target-dir $$shell_quote($$shell_path($$VIRI_TARGET_DIR)) \
                            -- -C link-arg=-Wl,-z,max-page-size=16384 \
                        && $(COPY_FILE) $$shell_quote($$shell_path($$VIRI_TARGET_DIR/$$VIRI_RUST_TARGET/release/viridithas)) \
                                        $$shell_quote($$shell_path($$DESTDIR/libviridithas.so))
}

first.depends += $$viri_exe.target
QMAKE_EXTRA_TARGETS += viri_net viri_exe

# No second build without AVX2 (as for the other engines): Viridithas only has AVX2/AVX-512
# code for x86, a build for x86-64-v2 still uses AVX2 and crashes. mbChess hides Viridithas
# on processors without AVX2 (needsAvx2() in uciengine.cpp).
