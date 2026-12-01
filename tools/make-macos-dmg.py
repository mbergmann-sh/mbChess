#!/usr/bin/env python3
# mbChess - builds the macOS disk image install/output/mbChess-<version>-macos10.15-<arch>.dmg
# from a finished build (bin/mbChess.app of the build folder).
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Usage (on the Mac):
#   python3 tools/make-macos-dmg.py --build-dir <build folder> [--qt-bin-dir <Qt>/bin]
# or with qmake:  qmake CONFIG+=installer ...   (install/install.pro runs this script last)
#
# Steps:
#   1. copy bin/mbChess.app into a staging folder (the build stays untouched)
#   2. leave out Crafty (its licence forbids passing it on) and build leftovers
#   3. put the manuals (PDF) into mbChess.app/Contents/Resources/Handbuch|Manual
#   4. macdeployqt: Qt frameworks and plug-ins into the bundle
#   5. ad-hoc signature (no paid Apple developer account: the app stays "unsigned"
#      for Gatekeeper; on Apple Silicon an ad-hoc signature is required to run at all)
#   6. hdiutil: compressed disk image with mbChess.app, a link to /Applications,
#      a short read-me (German and English) and, in the folder Extras, the voice recorder
#      and the book of the chess school (docs/school-book, optional: copy it if you like)
#
# Upload the .dmg by hand into builds/macos/ of the beta download website (website/).
# The oldest macOS is 10.15 Catalina (common.pri: QMAKE_MACOSX_DEPLOYMENT_TARGET); build
# with the Qt 5.15 kit for Catalina (Qt 6.5 and newer need macOS 11 or newer).

import argparse
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
APP = "mbChess.app"
MIN_MACOS = "10.15"

README = """mbChess {version} für macOS (Beta)
==================================

Installieren:
  mbChess.app auf den Ordner „Programme“ (Applications) ziehen.

Erster Start:
  Die App ist nicht von Apple beglaubigt (kein kostenpflichtiges Entwicklerkonto).
  Darum beim ersten Mal im Ordner Programme mit gedrückter ctrl-Taste auf mbChess
  klicken, „Öffnen“ wählen und die Rückfrage mit „Öffnen“ bestätigen. Danach startet
  mbChess normal per Doppelklick.
  Klappt das nicht (macOS meldet „beschädigt“), im Terminal einmal eingeben:
      xattr -dr com.apple.quarantine /Applications/mbChess.app

Eigene Dateien (Eröffnungsbücher, Partiesammlungen, Endspiel-Datenbanken, Themen):
  ~/Library/Application Support/mbChess/
      Openings    Eröffnungsbücher (*.bin, PolyGlot)
      Chessbooks  Partiesammlungen (*.pgn)
      Syzygy      Endspiel-Datenbanken (Syzygy)
      Gaviota     Endspiel-Datenbanken (Gaviota)
      Training    weitere Aufgaben
      themes      eigene Bretter, Figuren, Stimmen
  Im Finder: Gehe zu > Gehe zum Ordner... (Umschalt+Cmd+G) und den Pfad eingeben.

Lehrbuch „Lerne Schach mit mbChess“ (PDF, wahlweise):
  liegt im Ordner Extras. Wer es aus dem Hilfe-Menü öffnen möchte, kopiert es nach
  ~/Library/Application Support/mbChess/ (sonst einfach irgendwohin, wo man es findet).

Die Schach-Engines liegen in der App und werden automatisch gefunden.
Diese Beta-Version läuft 6 Wochen nach dem ersten Start ab.
Benötigt macOS {minos} (Catalina) oder neuer.


mbChess {version} for macOS (beta)
==================================

Install: drag mbChess.app onto the Applications folder.

First start: the app is not notarised by Apple. Ctrl-click mbChess in Applications,
choose "Open" and confirm with "Open". After that it starts normally. If macOS says the
app is "damaged", run once in Terminal:
    xattr -dr com.apple.quarantine /Applications/mbChess.app

Your own files (opening books, game collections, tablebases, themes) go into
~/Library/Application Support/mbChess/ (folders Openings, Chessbooks, Syzygy, Gaviota,
Training, themes). The book "Learn chess with mbChess" (PDF, optional) is in the folder
Extras; copy it into ~/Library/Application Support/mbChess/ to open it from the Help
menu. The engines are inside the app. This beta expires 6 weeks after the
first start. Requires macOS {minos} (Catalina) or newer.
"""


def say(text):
    print(f"mbChess-macOS: {text}", flush=True)


def fail(text):
    sys.exit(f"mbChess-macOS: {text}")


def version():
    text = (ROOT / "common.pri").read_text(encoding="utf-8")
    m = re.search(r"(?m)^\s*MBCHESS_VERSION\s*=\s*(\S+)", text)
    if not m:
        fail("MBCHESS_VERSION not found in common.pri")
    return m.group(1)


def run(cmd, check=True):
    say("$ " + " ".join(str(c) for c in cmd))
    return subprocess.run([str(c) for c in cmd], check=check)


def find_tool(name, qt_bin_dir):
    if qt_bin_dir:
        p = Path(qt_bin_dir) / name
        if p.is_file():
            return str(p)
    found = shutil.which(name)
    if not found:
        fail(f"{name} not found. Pass --qt-bin-dir <Qt>/macos/bin (or clang_64/bin for Qt 5.15).")
    return found


def architectures(exe):
    """Architectures of the program, e.g. "x86_64", "arm64", "universal"."""
    try:
        out = subprocess.run(["lipo", "-archs", str(exe)], capture_output=True, text=True, check=True).stdout.split()
    except (OSError, subprocess.CalledProcessError):
        out = []
    if len(out) > 1:
        return "universal"
    return out[0] if out else platform.machine()


def ignore_leftovers(folder, names):
    return [n for n in names if n.endswith((".o", ".a")) or n in ("Makefile", ".DS_Store")]


def copy_manuals(contents, bin_dir):
    resources = contents / "Resources"
    for sub, name in (("Handbuch", "mbChess-Handbuch.pdf"), ("Manual", "mbChess-Manual.pdf")):
        for src in (bin_dir / sub / name, ROOT / "docs" / "manual" / name):
            if src.is_file():
                (resources / sub).mkdir(parents=True, exist_ok=True)
                shutil.copy2(src, resources / sub / name)
                say(f"manual {name}")
                break


def remove_crafty(contents):
    for engines in (contents / "MacOS" / "engines", contents / "MacOS" / "Engines"):
        if engines.is_dir():
            for entry in engines.iterdir():
                if entry.name.lower() == "crafty":
                    shutil.rmtree(entry)
                    say("Crafty left out (licence: personal use only)")


def engine_executables(contents):
    """Mach-O programs below MacOS/engines, for the signature."""
    found = []
    engines = contents / "MacOS" / "engines"
    if engines.is_dir():
        for p in sorted(engines.rglob("*")):
            if p.is_file() and os.access(p, os.X_OK):
                with open(p, "rb") as f:
                    magic = f.read(4)
                if magic in (b"\xcf\xfa\xed\xfe", b"\xce\xfa\xed\xfe", b"\xca\xfe\xba\xbe"):
                    found.append(p)
    return found


def sign_adhoc(app, contents):
    """Ad-hoc signature, inside out (engines, frameworks, then the bundle). Gatekeeper still
    treats the app as unsigned; on Apple Silicon unsigned code would not run at all."""
    if not shutil.which("codesign"):
        say("codesign not found - no signature")
        return
    for exe in engine_executables(contents):
        run(["codesign", "--force", "--sign", "-", exe], check=False)
    r = run(["codesign", "--force", "--deep", "--sign", "-", app], check=False)
    if r.returncode != 0:
        say("warning: ad-hoc signature failed, the image is built anyway")


def make_dmg(staging, out_file, volname):
    tmp = out_file.with_name(out_file.name + ".part.dmg")
    if tmp.exists():
        tmp.unlink()
    run(["hdiutil", "create", "-volname", volname, "-srcfolder", staging, "-fs", "HFS+",
         "-format", "UDZO", "-imagekey", "zlib-level=9", "-ov", tmp])
    tmp.replace(out_file)


def main():
    ap = argparse.ArgumentParser(description="Builds the macOS disk image of mbChess.")
    ap.add_argument("--build-dir", required=True, help="mbChess build folder (contains bin/mbChess.app)")
    ap.add_argument("--qt-bin-dir", default="", help="bin folder of the Qt kit (macdeployqt)")
    ap.add_argument("--out", default=str(ROOT / "install" / "output"), help="output folder")
    ap.add_argument("--no-sign", action="store_true", help="no ad-hoc signature")
    args = ap.parse_args()

    if sys.platform != "darwin":
        fail("the disk image can only be built on macOS (macdeployqt, hdiutil)")
    ver = version()
    bin_dir = Path(args.build_dir) / "bin"
    src_app = bin_dir / APP
    if not (src_app / "Contents" / "MacOS" / "mbChess").is_file():
        fail(f"{src_app} not found. Build mbChess first (qmake mbChess.pro && make).")
    macdeployqt = find_tool("macdeployqt", args.qt_bin_dir)

    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="mbchess-dmg-") as tmp:
        staging = Path(tmp) / f"mbChess {ver}"
        staging.mkdir()
        app = staging / APP
        say(f"copy {src_app}")
        shutil.copytree(src_app, app, symlinks=True, ignore=ignore_leftovers)
        contents = app / "Contents"
        remove_crafty(contents)
        copy_manuals(contents, bin_dir)

        run([macdeployqt, app, "-always-overwrite", "-verbose=1"])

        # voice recorder (Qt 6 only), deployed on its own
        recorder = bin_dir / "mbchess-voicerecorder.app"
        if recorder.is_dir():
            extras = staging / "Extras"
            extras.mkdir()
            shutil.copytree(recorder, extras / recorder.name, symlinks=True, ignore=ignore_leftovers)
            run([macdeployqt, extras / recorder.name, "-always-overwrite", "-verbose=1"])
            if not args.no_sign:
                sign_adhoc(extras / recorder.name, extras / recorder.name / "Contents")

        # the book of the chess school, optional: the user copies it if wanted
        books = [ROOT / "docs" / "school-book" / f for f in ("Lerne-Schach-mit-mbChess.pdf",
                                                             "Learn-Chess-with-mbChess.pdf")]
        books = [b for b in books if b.is_file()]
        if books:
            extras = staging / "Extras"
            extras.mkdir(exist_ok=True)
            for b in books:
                shutil.copy2(b, extras / b.name)
                say(f"school book {b.name}")
        else:
            say("no book in docs/school-book (tools/school-book/run.sh): disk image without it")

        if not args.no_sign:
            sign_adhoc(app, contents)

        os.symlink("/Applications", staging / "Programme - Applications")
        (staging / "LIESMICH - README.txt").write_text(README.format(version=ver, minos=MIN_MACOS), encoding="utf-8")
        for doc in ("LICENSE", "CREDITS.md"):
            if (ROOT / doc).is_file():
                shutil.copy2(ROOT / doc, staging / doc)

        arch = architectures(contents / "MacOS" / "mbChess")
        name = f"mbChess-{ver}-macos{MIN_MACOS}-{arch}.dmg"
        make_dmg(staging, out_dir / name, f"mbChess {ver}")

    say(f"{(out_dir / name).resolve()}")
    say("upload it into builds/macos/ of the beta download website")


if __name__ == "__main__":
    main()
