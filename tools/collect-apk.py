#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copies the newest APK of an Android build to
#   <source>/install/output/mbChess-<version>-android-arm64.apk
# (next to the Windows/Linux packages), ready to upload to the download page.
#
#   python tools/collect-apk.py <build folder>
#
# Qt Creator does it after every build when added as a step: Projects > Build >
# "Add Build Step" > "Custom Process Step", after "Build Android APK":
#   Command: python   Arguments: %{sourceDir}/tools/collect-apk.py %{buildDir}
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def version():
    text = (ROOT / "common.pri").read_text(encoding="utf-8")
    m = re.search(r"(?m)^\s*MBCHESS_VERSION\s*=\s*(\S+)", text)
    return m.group(1) if m else "unknown"


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: collect-apk.py <build folder>")
    build = Path(sys.argv[1])
    apks = [p for p in build.rglob("*.apk") if "android-build" in p.parts or p.parent.name in ("debug", "release")]
    if not apks:
        sys.exit(f"mbChess-APK: no .apk found below {build} (build the APK first).")
    apk = max(apks, key=lambda p: p.stat().st_mtime)
    # a signed release APK is called ...-release-signed.apk, an unsigned one ...-release-unsigned.apk
    kind = "" if "debug" not in apk.name else "-debug"
    out = ROOT / "install" / "output"
    out.mkdir(parents=True, exist_ok=True)
    target = out / f"mbChess-{version()}-android-arm64{kind}.apk"
    shutil.copy2(apk, target)
    print(f"mbChess-APK: {apk}\n          -> {target}")


if __name__ == "__main__":
    main()
