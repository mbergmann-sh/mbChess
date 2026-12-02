#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds the built-in opening book src/app/resources/books/mbchess.bin (1.0.0-beta8 on):
#   1. the named opening lines of lichess (CC0), tools/make-opening-book.py
#   2. tournament games of the Lichess broadcasts (CC BY-SA 4.0), both players 2300+,
#      every move played at least 3 times (booktool games --popular, 30 plies)
#   3. Michael Bergmann's repertoires (PGN with variations), never pruned ("!")
# merged with tools/booktool (weights 1 : 2 : 1, moves under 2 % dropped, 40 plies).
#
#   sh tools/make-builtin-book.sh <booktool> <work dir> <repertoire.pgn>...
#
# <booktool> is the built tools/booktool/booktool.pro. The broadcasts (about 1 GB) are
# downloaded into <work dir> once. Needs curl, zstd, python3 with python-chess.
# Private books with ChessBase books are made the same way, e.g.
#   booktool ctg "Fritz 14.ctg" fritz.bin --plies 30 --min-games 5
#   booktool merge private.bin names.bin=1 broadcast.bin=2 'repertoire.bin=1!' fritz.bin=3 ...
# Such books must not be shipped (commercial books).
set -e
TOOL=$1; WORK=$2; shift 2
SRC=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$WORK/broadcast"
y=2022; m=1
while [ $y -lt 2026 ] || { [ $y -eq 2026 ] && [ $m -le 10 ]; }; do
    f=$(printf 'lichess_db_broadcast_%04d-%02d.pgn.zst' $y $m)
    [ -f "$WORK/broadcast/$f" ] || curl -fsS -o "$WORK/broadcast/$f" "https://database.lichess.org/broadcast/$f"
    m=$((m + 1)); [ $m -gt 12 ] && { m=1; y=$((y + 1)); }
done
for f in "$WORK"/broadcast/*.pgn.zst; do zstd -dc "$f"; done \
    | python3 "$SRC/tools/filter-broadcast.py" 2300 "$WORK/broadcast2300.pgn"
python3 "$SRC/tools/make-opening-book.py" "$SRC/src/app/resources/openings" "$WORK/names.bin"
"$TOOL" games "$WORK/broadcast.bin" "$WORK/broadcast2300.pgn" --plies 30 --min-games 3 --popular
"$TOOL" repertoire "$WORK/repertoire.bin" "$@"
"$TOOL" merge "$SRC/src/app/resources/books/mbchess.bin" "$WORK/names.bin=1" "$WORK/broadcast.bin=2" \
    "$WORK/repertoire.bin=1!" --min-share 2 --max-plies 40
