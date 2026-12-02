# Reads the name of the default network (EvalFileDefaultName in src/evaluate.h) and the
# commit (VERSION, written by tools/update-stockfish-dev.py) of Stockfish (dev).
SFDEV_NET =
sfdev_lines = $$cat($$PWD/src/evaluate.h, lines)
for (sfdev_line, sfdev_lines) {
    contains(sfdev_line, ".*EvalFileDefaultName.*nn-[0-9a-f]+\\.nnue.*") {
        SFDEV_NET = $$replace(sfdev_line, ".*(nn-[0-9a-f]+\\.nnue).*", "\\1")
        break()
    }
}
SFDEV_SHA =
SFDEV_DATE =
sfdev_lines = $$cat($$PWD/VERSION, lines)
for (sfdev_line, sfdev_lines) {
    contains(sfdev_line, "^sha=.*"):  SFDEV_SHA  = $$replace(sfdev_line, "^sha=", "")
    contains(sfdev_line, "^date=.*"): SFDEV_DATE = $$replace(sfdev_line, "^date=", "")
}
