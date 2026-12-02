#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""mbChess - automatic smoke tests for the release candidate (docs/testing).

Runs in an mbChess build folder (after "make" / "mingw32-make"):
  1. all unit tests (tests/tst_*), each with its own log,
  2. the engine match test tst_match with the engines of this build
     (bin/engines), the games saved as PGN,
  3. a start test of the program itself: "--version", then the window for a few
     seconds without a screen (QT_QPA_PLATFORM=offscreen) in German and English,
     with settings in a temporary folder (Linux/macOS; on Windows only with --app,
     because the settings there live in the registry),
and writes a report rc-smoke-report.md into the output folder.

  python3 tools/rc-smoke.py --build <build folder>            # quick (a few minutes)
  python3 tools/rc-smoke.py --build <build folder> --full     # round robin of all engines
  python3 tools/rc-smoke.py --build <build folder> --only Stockfish --movetime 200

Exit code 0 when everything passed, 1 otherwise.
"""

import argparse
import datetime
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import time

IS_WIN = os.name == "nt"
IS_MAC = sys.platform == "darwin"


def exe(path):
    return path + ".exe" if IS_WIN else path


def find_tests(build):
    """tests/tst_x/tst_x (MinGW: also tests/tst_x/release/tst_x.exe)."""
    root = os.path.join(build, "tests")
    found = []
    if not os.path.isdir(root):
        return found
    for name in sorted(os.listdir(root)):
        if not name.startswith("tst_"):
            continue
        for sub in ("", "release", "debug"):
            p = exe(os.path.join(root, name, sub, name))
            if os.path.isfile(p):
                found.append((name, p))
                break
    return found


def find_app(build):
    candidates = [
        os.path.join(build, "bin", "mbChess.app", "Contents", "MacOS", "mbChess"),
        exe(os.path.join(build, "bin", "mbChess")),
        exe(os.path.join(build, "bin", "mbchess")),
    ]
    for p in candidates:
        if os.path.isfile(p):
            return p
    return None


def engines_dir(build):
    if IS_MAC:
        return os.path.join(build, "bin", "mbChess.app", "Contents", "MacOS", "engines")
    return os.path.join(build, "bin", "engines")


def test_env(build):
    env = dict(os.environ)
    lib = os.path.join(build, "lib")
    bin_dir = os.path.join(build, "bin")
    if IS_WIN:
        env["PATH"] = bin_dir + os.pathsep + lib + os.pathsep + env.get("PATH", "")
    elif IS_MAC:
        env["DYLD_LIBRARY_PATH"] = lib + os.pathsep + env.get("DYLD_LIBRARY_PATH", "")
    else:
        env["LD_LIBRARY_PATH"] = lib + os.pathsep + env.get("LD_LIBRARY_PATH", "")
    env.setdefault("QT_QPA_PLATFORM", "offscreen")
    return env


def run(cmd, env, log_path, timeout):
    start = time.time()
    try:
        p = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           timeout=timeout)
        out = p.stdout.decode("utf-8", "replace")
        code = p.returncode
    except subprocess.TimeoutExpired as e:
        out = (e.stdout or b"").decode("utf-8", "replace") + "\n*** TIMEOUT after %d s\n" % timeout
        code = -999
    with open(log_path, "w", encoding="utf-8") as f:
        f.write(out)
    return code, out, time.time() - start


def summary_line(out):
    m = re.search(r"Totals: (\d+) passed, (\d+) failed, (\d+) skipped", out)
    if m:
        return "%s bestanden, %s fehlgeschlagen, %s übersprungen" % m.groups()
    return ""


def app_start_test(app, build, seconds, lang, out_dir):
    """Starts the program without a screen; it passes if it still runs after `seconds`."""
    env = test_env(build)
    env["QT_QPA_PLATFORM"] = "offscreen"
    tmp = tempfile.mkdtemp(prefix="mbchess-rc-")
    if IS_MAC:
        env["HOME"] = tmp
    elif not IS_WIN:
        env["XDG_CONFIG_HOME"] = os.path.join(tmp, "config")
        env["XDG_DATA_HOME"] = os.path.join(tmp, "data")
        env["XDG_CACHE_HOME"] = os.path.join(tmp, "cache")
        # the language is a setting: ~/.config/mbChess/mbChess.conf, [ui] language=
        conf_dir = os.path.join(env["XDG_CONFIG_HOME"], "mbChess")
        os.makedirs(conf_dir, exist_ok=True)
        with open(os.path.join(conf_dir, "mbChess.conf"), "w") as f:
            f.write("[ui]\nlanguage=%s\n" % lang)
    log = os.path.join(out_dir, "app-start-%s.txt" % lang)
    with open(log, "w", encoding="utf-8") as f:
        p = subprocess.Popen([app], env=env, stdout=f, stderr=subprocess.STDOUT)
        try:
            code = p.wait(timeout=seconds)
            alive = False
        except subprocess.TimeoutExpired:
            alive = True
            p.terminate()
            try:
                p.wait(timeout=10)
            except subprocess.TimeoutExpired:
                p.kill()
            code = None
    shutil.rmtree(tmp, ignore_errors=True)
    text = open(log, encoding="utf-8", errors="replace").read()
    bad = [l for l in text.splitlines() if re.search(r"(?i)segmentation|abort|fatal|qt_assert", l)]
    ok = alive and not bad
    detail = "läuft nach %d s noch" % seconds if alive else "beendet mit Code %s" % code
    if bad:
        detail += "; " + bad[0][:120]
    return ok, detail


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", required=True, help="build folder of mbChess.pro")
    ap.add_argument("--out", help="output folder (default <build>/rc-smoke)")
    ap.add_argument("--full", action="store_true", help="round robin of all engines (long)")
    ap.add_argument("--only", help="only engines whose name contains this text")
    ap.add_argument("--movetime", type=int, default=60, help="ms per move in the engine matches")
    ap.add_argument("--games", type=int, default=2, help="games per pairing")
    ap.add_argument("--engines-dir", help="engines folder (default: bin/engines of the build)")
    ap.add_argument("--skip-unit", action="store_true", help="no unit tests")
    ap.add_argument("--skip-match", action="store_true", help="no engine matches")
    ap.add_argument("--app", action="store_true", help="start test of the program on Windows too")
    ap.add_argument("--no-app", action="store_true", help="no start test of the program")
    ap.add_argument("--app-seconds", type=int, default=12)
    args = ap.parse_args()

    build = os.path.abspath(args.build)
    out_dir = os.path.abspath(args.out or os.path.join(build, "rc-smoke"))
    os.makedirs(out_dir, exist_ok=True)
    env = test_env(build)
    rows = []   # (area, name, ok, detail)

    tests = find_tests(build)
    if not tests:
        print("Keine Tests in %s/tests gefunden - erst bauen (make)." % build)
    if not args.skip_unit:
        for name, path in tests:
            if name == "tst_match":
                continue
            print("== %s" % name, flush=True)
            code, out, secs = run([path], env, os.path.join(out_dir, name + ".txt"), 900)
            rows.append(("Unit-Tests", name, code == 0, "%s (%.0f s)" % (summary_line(out), secs)))

    if not args.skip_match:
        match = dict(tests).get("tst_match")
        if not match:
            rows.append(("Engine-Matches", "tst_match", False, "nicht gebaut"))
        else:
            menv = dict(env)
            menv["MBCHESS_ENGINES_DIR"] = os.path.abspath(args.engines_dir or engines_dir(build))
            menv["MBCHESS_MATCH_MOVETIME"] = str(args.movetime)
            menv["MBCHESS_MATCH_GAMES"] = str(args.games)
            menv["MBCHESS_MATCH_PGN"] = os.path.join(out_dir, "engine-matches.pgn")
            if args.full:
                menv["MBCHESS_MATCH_FULL"] = "1"
            if args.only:
                menv["MBCHESS_MATCH_ONLY"] = args.only
            print("== tst_match (Engines aus %s)" % menv["MBCHESS_ENGINES_DIR"], flush=True)
            code, out, secs = run([match, "-v1"], menv, os.path.join(out_dir, "tst_match.txt"), 6 * 3600)
            rows.append(("Engine-Matches", "tst_match", code == 0, "%s (%.0f s)" % (summary_line(out), secs)))
            for line in out.splitlines():
                if line.startswith("FAIL!") or "Standings" in line or re.match(r"QINFO.*\)\s+\d+\.\d\s", line) \
                        or " vs " in line and " of " in line:
                    print("   " + line)

    app = find_app(build)
    if not args.no_app and (not IS_WIN or args.app):
        if not app:
            rows.append(("Programmstart", "mbChess", False, "Programm nicht gefunden"))
        else:
            code, out, _ = run([app, "--version"], dict(env, QT_QPA_PLATFORM="offscreen"),
                               os.path.join(out_dir, "app-version.txt"), 60)
            rows.append(("Programmstart", "--version", code == 0 and "mbChess" in out.replace("mbchess", "mbChess"),
                         out.strip().splitlines()[-1] if out.strip() else "keine Ausgabe"))
            for lang in ("de", "en"):
                ok, detail = app_start_test(app, build, args.app_seconds, lang, out_dir)
                rows.append(("Programmstart", "Fenster ohne Bildschirm (%s)" % lang.upper(), ok, detail))

    failed = [r for r in rows if not r[2]]
    report = os.path.join(out_dir, "rc-smoke-report.md")
    with open(report, "w", encoding="utf-8") as f:
        f.write("# mbChess RC-Smoke-Test\n\n")
        f.write("- Datum: %s\n- System: %s %s (%s), Python %s\n- Build-Ordner: `%s`\n\n" % (
            datetime.datetime.now().strftime("%Y-%m-%d %H:%M"), platform.system(), platform.release(),
            platform.machine(), platform.python_version(), build))
        f.write("| Bereich | Test | Ergebnis | Details |\n|---|---|---|---|\n")
        for area, name, ok, detail in rows:
            f.write("| %s | %s | %s | %s |\n" % (area, name, "OK" if ok else "**FEHLER**", detail.replace("|", "/")))
        f.write("\nLogs: je Test eine .txt-Datei in diesem Ordner, Partien in engine-matches.pgn.\n")
        f.write("\n**Gesamt: %s**\n" % ("alles bestanden" if not failed else "%d Fehler" % len(failed)))
    print()
    for area, name, ok, detail in rows:
        print("%-8s %-15s %-32s %s" % ("OK" if ok else "FEHLER", area, name, detail))
    print("\nBericht: %s" % report)
    return 0 if not failed and rows else 1


if __name__ == "__main__":
    sys.exit(main())
