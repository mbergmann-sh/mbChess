#!/usr/bin/env python3
# mbChess - updates Stockfish (dev) in engines/stockfish-dev to the newest development
# version (master branch of https://github.com/official-stockfish/Stockfish).
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Usage (needs git):
#   python3 tools/update-stockfish-dev.py            # newest master
#   python3 tools/update-stockfish-dev.py <commit>   # a certain commit or tag
#
# Copies src/ (without src/universal, which only the upstream Makefile uses) and the licence
# files, and writes engines/stockfish-dev/VERSION (commit + date, shown by the engine as
# "Stockfish dev-<date>-<commit>"). The network name is read by qmake from src/evaluate.h,
# the source files are taken from the folders: afterwards simply build again
# (Qt Creator: "Neu erstellen"); a new network is downloaded once.

import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEST = ROOT / "engines" / "stockfish-dev"
URL = "https://github.com/official-stockfish/Stockfish.git"
KEEP = ("stockfish_dev_net.pri",)  # mbChess's own files in DEST


def git(*args, cwd=None):
    return subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True, text=True).stdout.strip()


def net_name(src):
    for line in (src / "evaluate.h").read_text(encoding="utf-8").splitlines():
        if "define EvalFileDefaultName" in line:
            return line.split('"')[1]
    return "?"


def main():
    commit = sys.argv[1] if len(sys.argv) > 1 else None
    old_net = net_name(DEST / "src") if (DEST / "src").is_dir() else None
    with tempfile.TemporaryDirectory() as tmp:
        repo = Path(tmp) / "Stockfish"
        print("Lade Stockfish (master) / fetching Stockfish ...")
        if commit:
            git("clone", "--quiet", URL, str(repo))
            git("checkout", "--quiet", commit, cwd=repo)
        else:
            git("clone", "--quiet", "--depth", "1", URL, str(repo))
        sha = git("rev-parse", "--short=7", "HEAD", cwd=repo)
        date = git("show", "-s", "--date=format:%Y%m%d", "--format=%cd", "HEAD", cwd=repo)

        for entry in DEST.iterdir() if DEST.is_dir() else []:
            if entry.name in KEEP:
                continue
            shutil.rmtree(entry) if entry.is_dir() else entry.unlink()
        DEST.mkdir(parents=True, exist_ok=True)
        shutil.copytree(repo / "src", DEST / "src", ignore=shutil.ignore_patterns("universal", "*.o", "*.nnue"))
        for name in ("Copying.txt", "AUTHORS", "README.md"):
            if (repo / name).exists():
                shutil.copy2(repo / name, DEST / name)
        (DEST / "VERSION").write_text(f"sha={sha}\ndate={date}\n", encoding="utf-8")

    net = net_name(DEST / "src")
    print(f"Stockfish (dev) ist jetzt dev-{date}-{sha} / is now dev-{date}-{sha}")
    print(f"Netz / network: {net}" + ("" if net == old_net else " (neu, wird beim Bauen einmal geladen / new, downloaded once)"))
    print("Jetzt neu bauen (Qt Creator: Neu erstellen) / now rebuild.")


if __name__ == "__main__":
    main()
