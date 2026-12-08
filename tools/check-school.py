#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# mbChess - checks the chapters of the chess school (src/app/resources/school/*.txt and
# any files given on the command line): FEN, the moves of the animations, solutions,
# mates in n, quiz answers, both languages. Needs python-chess (pip install chess).
#
#   python3 tools/check-school.py            all built-in chapters
#   python3 tools/check-school.py my.txt     own chapters (folder Training/School)
#
# Also writes src/app/resources/school.qrc with all built-in chapters.

import glob
import os
import sys

import chess
# python-chess 2.x renamed some status flags; keep the old names working
for _old, _new in (("STATUS_BAD_CASTLING_RIGHTS", "STATUS_INVALID_CASTLING_RIGHTS"),
                   ("STATUS_NO_WHITE_KING", "STATUS_MISSING_KING"),
                   ("STATUS_NO_BLACK_KING", "STATUS_MISSING_KING"),
                   ("STATUS_EMPTY", "STATUS_EMPTY_BOARD")):
    if not hasattr(chess, _old) and hasattr(chess, _new):
        setattr(chess, _old, getattr(chess, _new))

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCHOOL = os.path.join(ROOT, "src", "app", "resources", "school")

TYPES = {"moves", "reach", "capture", "mate", "line", "quiz", "squares", "survive", "draw", "game", "checks"}
COLOURS = {"green", "blue", "red", "orange", "yellow", "purple", "grey", "gray"}
TEXTS = {"title", "text", "card.title", "card", "caption", "bubble", "task", "hint", "done",
         "question", "intro", "summary"}


def board_from(fen):
    b = chess.Board(fen)
    return b


def mate_in(board, n):
    """True if the side to move mates in at most n moves against every defence."""
    if n <= 0:
        return False
    for m in list(board.legal_moves):
        board.push(m)
        ok = False
        if board.is_checkmate():
            ok = True
        elif n > 1 and not board.is_game_over():
            ok = all_defences_lose(board, n - 1)
        board.pop()
        if ok:
            return True
    return False


def all_defences_lose(board, n):
    moves = list(board.legal_moves)
    if not moves:
        return board.is_checkmate()
    for d in moves:
        board.push(d)
        lost = mate_in(board, n)
        board.pop()
        if not lost:
            return False
    return True


class Chapter:
    def __init__(self, path):
        self.path = path
        self.head = {}
        self.items = []


def parse(path):
    ch = Chapter(path)
    item = None
    frame = None
    with open(path, encoding="utf-8") as f:
        for no, line in enumerate(f, 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            if line in ("[lesson]", "[exercise]"):
                item = {"kind": line[1:-1], "frames": [], "options": {"de": [], "en": []}, "line": no}
                ch.items.append(item)
                frame = None
                continue
            if ":" not in line:
                raise ValueError(f"{path}:{no}: 'key: value' expected")
            key, value = line.split(":", 1)
            key, value = key.strip(), value.strip()
            lang = None
            if key.endswith(".de") or key.endswith(".en"):
                key, lang = key[:-3], key[-2:]
            target = ch.head if item is None else item
            if key == "frame":
                frame = {"cmd": value, "line": no}
                item["frames"].append(frame)
                continue
            if key in ("caption", "bubble"):
                if frame is None:
                    raise ValueError(f"{path}:{no}: caption before frame")
                frame.setdefault(key, {})[lang] = value
                continue
            if key == "option":
                item["options"][lang or "de"].append(value)
                continue
            if lang:
                target.setdefault(key, {})[lang] = value
            else:
                target[key] = value
    return ch


def check_texts(where, d, errors):
    for k, v in d.items():
        if isinstance(v, dict) and k in TEXTS:
            if not v.get("de") or not v.get("en"):
                errors.append(f"{where}: '{k}' needs .de and .en")


def run_frames(where, fen, frames, errors):
    b = chess.Board(fen)
    for fr in frames:
        for part in fr["cmd"].split(";"):
            w = part.split()
            if not w:
                continue
            verb = w[0]
            if verb == "fen":
                b = chess.Board(" ".join(w[1:]))
                continue
            if verb in ("move", "arrow", "darrow"):
                m = w[1]
                try:
                    frm, to = chess.parse_square(m[:2]), chess.parse_square(m[2:4])
                except ValueError:
                    errors.append(f"{where} line {fr['line']}: bad move {m}")
                    continue
                for x in w[2:]:
                    if x not in COLOURS:
                        errors.append(f"{where} line {fr['line']}: unknown colour {x}")
                if verb == "move":
                    pc = b.piece_at(frm)
                    if pc is None:
                        errors.append(f"{where} line {fr['line']}: no piece on {m[:2]}")
                        continue
                    mv = chess.Move(frm, to, chess.Piece.from_symbol(m[4]).piece_type if len(m) == 5 else None)
                    b.turn = pc.color
                    if mv in b.legal_moves:
                        b.push(mv)
                    elif pc.piece_type == chess.PAWN and len(m) == 4 and chess.square_rank(to) in (0, 7) \
                            and chess.Move(frm, to, chess.QUEEN) in b.legal_moves:
                        b.push(chess.Move(frm, to, chess.QUEEN))
                    else:
                        b.remove_piece_at(frm)
                        b.set_piece_at(to, chess.Piece(mv.promotion, pc.color) if mv.promotion else pc)
                        b.turn = not pc.color
                continue
            if verb in ("mark", "frame", "rect", "bubble"):
                sqs = 0
                for x in w[1:]:
                    if x in COLOURS:
                        continue
                    try:
                        chess.parse_square(x)
                        sqs += 1
                    except ValueError:
                        errors.append(f"{where} line {fr['line']}: bad word {x}")
                if sqs == 0 or (verb == "rect" and sqs != 2):
                    errors.append(f"{where} line {fr['line']}: squares missing")
                if verb == "bubble" and "bubble" not in fr:
                    errors.append(f"{where} line {fr['line']}: bubble text missing")
                continue
            errors.append(f"{where} line {fr['line']}: unknown command {verb}")


def check_exercise(where, it, errors):
    t = it.get("type")
    if t not in TYPES:
        errors.append(f"{where}: bad type {t}")
        return
    b = chess.Board(it["fen"])
    if it.get("side"):
        b.turn = chess.WHITE if it["side"] == "w" else chess.BLACK
    user = b.turn
    st = b.status() & ~(chess.STATUS_NO_WHITE_KING | chess.STATUS_NO_BLACK_KING | chess.STATUS_EMPTY)
    if st:
        errors.append(f"{where}: impossible position ({st:#x}): {it['fen']}")
    if t == "line":
        sol = it.get("solution", "").split()
        if not sol:
            errors.append(f"{where}: solution missing")
            return
        bb = b.copy()
        for i, s in enumerate(sol):
            try:
                bb.push_san(s)
            except ValueError:
                errors.append(f"{where}: illegal solution move {i + 1} '{s}' in {bb.fen()}")
                return
        if len(sol) % 2 == 0:
            errors.append(f"{where}: the solution should end with the user's move")
        for a in it.get("alt", "").split():
            try:
                b.copy().push_san(a)
            except ValueError:
                errors.append(f"{where}: illegal alternative '{a}'")
    elif t == "mate":
        n = int(it.get("mate", it.get("count", "0")))
        if 0 < n <= 3 and not mate_in(b.copy(), n):
            errors.append(f"{where}: no mate in {n}: {it['fen']}")
        if b.king(not user) is None:
            errors.append(f"{where}: no king to mate")
    elif t == "reach":
        tg = it.get("targets", "").split()
        if not tg:
            errors.append(f"{where}: targets missing")
        for x in tg:
            chess.parse_square(x)
        if it.get("piece") and it["piece"] != "any":
            sq = chess.parse_square(it["piece"])
            if not b.piece_at(sq) or b.piece_at(sq).color != user:
                errors.append(f"{where}: no own piece on {it['piece']}")
    elif t == "quiz":
        de, en = it["options"]["de"], it["options"]["en"]
        if len(de) < 2 or len(de) != len(en):
            errors.append(f"{where}: options de/en ({len(de)}/{len(en)})")
        a = int(it.get("answer", "0"))
        if not 1 <= a <= len(de):
            errors.append(f"{where}: answer {a} out of range")
        if "question" not in it:
            errors.append(f"{where}: question missing")
    elif t in ("squares", "survive"):
        key = "squares" if t == "squares" else "forbid"
        if not it.get(key):
            errors.append(f"{where}: {key} missing")
    elif t == "moves":
        if not it.get("count"):
            errors.append(f"{where}: count missing")
    # the user must have a move
    if t not in ("quiz", "squares") and not any(True for _ in b.legal_moves):
        errors.append(f"{where}: no legal move for the user")


def check(path, errors):
    ch = parse(path)
    name = os.path.basename(path)
    for k in ("id", "part", "order"):
        if k not in ch.head:
            errors.append(f"{name}: '{k}' missing")
    check_texts(name, ch.head, errors)
    if "title" not in ch.head:
        errors.append(f"{name}: title missing")
    n_ex = 0
    for i, it in enumerate(ch.items, 1):
        where = f"{name} item {i} (line {it['line']})"
        check_texts(where, it, errors)
        for fr in it["frames"]:
            check_texts(where, fr, errors)
        if "title" not in it:
            errors.append(f"{where}: title missing")
        if "fen" not in it:
            errors.append(f"{where}: fen missing")
            continue
        try:
            chess.Board(it["fen"])
        except ValueError as e:
            errors.append(f"{where}: bad FEN {e}")
            continue
        bb = chess.Board(it["fen"])
        if bb.king(chess.WHITE) is not None and bb.king(chess.BLACK) is not None:
            st = bb.status() & ~chess.STATUS_BAD_CASTLING_RIGHTS
            if st:
                errors.append(f"{where}: impossible position ({st:#x}): {it['fen']}")
        run_frames(where, it["fen"], it["frames"], errors)
        if it["kind"] == "exercise":
            n_ex += 1
            check_exercise(where, it, errors)
    return ch, n_ex


def main():
    files = sys.argv[1:] or sorted(glob.glob(os.path.join(SCHOOL, "*.txt")))
    errors = []
    total = 0
    chapters = []
    for f in files:
        try:
            ch, n = check(f, errors)
            chapters.append(ch)
            total += n
        except ValueError as e:
            errors.append(str(e))
    for e in errors:
        print("FEHLER/ERROR:", e)
    print(f"{len(files)} chapters, {total} exercises, {len(errors)} errors")
    if not sys.argv[1:]:
        with open(os.path.join(ROOT, "src", "app", "resources", "school.qrc"), "w", encoding="utf-8") as q:
            q.write("<!DOCTYPE RCC>\n<RCC version=\"1.0\">\n    <qresource prefix=\"/\">\n")
            for f in files:
                q.write(f"        <file>school/{os.path.basename(f)}</file>\n")
            q.write("    </qresource>\n</RCC>\n")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
