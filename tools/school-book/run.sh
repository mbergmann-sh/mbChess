#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# mbChess - builds the book of the chess school as PDF, German and/or English:
#   docs/school-book/Lerne-Schach-mit-mbChess.pdf   (de)
#   docs/school-book/Learn-Chess-with-mbChess.pdf    (en)
#
#   tools/school-book/run.sh [de|en|all] [version]     (default: all, version from common.pri)
#
# Needs python3 with python-chess and pypdf, node with playwright (Chromium) and the fonts
# Inter and DejaVu Sans. Two passes: the first one finds the page numbers for the table of
# contents and the links, the second one writes them. The installers ship the PDF of their
# language as an optional component, the .deb package installs both.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
WHICH=${1:-all}
VERSION=$2
if [ -z "$VERSION" ]; then
    VERSION=$(sed -n 's/^ *MBCHESS_VERSION *= *\([^ ]*\).*/\1/p' "$ROOT/common.pri" | head -n 1)
fi
RES="$ROOT/src/app/resources"
OUT="$ROOT/docs/school-book"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$OUT"

build() {
    lang=$1; name=$2
    export BOOK_LANG=$lang
    python3 "$HERE/build.py" "$RES" "$WORK/pass1.html" "" "$VERSION" 2>/dev/null
    node "$HERE/render.js" "$WORK/pass1.html" "$WORK/pass1.pdf"
    python3 "$HERE/pages.py" "$WORK/pass1.pdf" "$WORK/pages.json"
    python3 "$HERE/build.py" "$RES" "$WORK/pass2.html" "$WORK/pages.json" "$VERSION"
    node "$HERE/render.js" "$WORK/pass2.html" "$WORK/raw2.pdf"
    python3 "$HERE/finish.py" "$WORK/raw2.pdf" "$WORK/pages.json" "$WORK/pass2.html.json" "$OUT/$name"
    echo "school-book: $OUT/$name"
}

case $WHICH in
    de) build de Lerne-Schach-mit-mbChess.pdf ;;
    en) build en Learn-Chess-with-mbChess.pdf ;;
    *)  build de Lerne-Schach-mit-mbChess.pdf; build en Learn-Chess-with-mbChess.pdf ;;
esac
