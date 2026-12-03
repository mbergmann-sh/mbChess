#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds the HTML of the book "Lerne Schach mit mbChess" / "Learn chess with mbChess" from the
# chess school files (src/app/resources/school/*.txt). Language: environment BOOK_LANG=de|en.
# Usually run through run.sh, see there.
import glob, html, json, os, re, sys
import chess

SRC = sys.argv[1]            # .../src/app/resources
OUT = sys.argv[2]            # output html
PAGES = json.load(open(sys.argv[3])) if len(sys.argv) > 3 and os.path.exists(sys.argv[3]) else {}
MARKERS = not PAGES
VERSION = sys.argv[4] if len(sys.argv) > 4 else ""
LANG = os.environ.get("BOOK_LANG", "de")
EN = LANG == "en"

def T(de, en):
    return en if EN else de

BOOK_TITLE = T("Lerne Schach mit mbChess", "Learn chess with mbChess")

COLORS = {"green": "#46aa3c", "blue": "#3c6ed2", "red": "#dc3228", "orange": "#f0961e",
          "yellow": "#ebd228", "purple": "#9646be", "grey": "#787878", "gray": "#787878"}
PARTS_DE = {1: ("Die Figuren und die Regeln", "Wie die Figuren ziehen, Schach, Matt, Patt und Remis, die Rochade, deine ersten Eröffnungszüge und wie man Schachnotation liest."),
         2: ("Angriff, Verteidigung und Mattbilder", "Wie man Figuren angreift und verteidigt, typische Mattbilder und die ersten Mattführungen."),
         3: ("Taktik und Endspiele", "Doppelangriff, Fesselung, Spieß, Abzug und mehr, dazu die wichtigsten Bauern- und Turmendspiele."),
         4: ("Übungspartien", "Vorgabepartien, Bauernschach und Gladiatorenkämpfe gegen den Computer.")}
PARTS_EN = {1: ("The pieces and the rules", "How the pieces move, check, mate, stalemate and draws, castling, your first opening moves and how to read chess notation."),
         2: ("Attack, defence and mating patterns", "How to attack and defend pieces, typical mating patterns and the first mates to drive home."),
         3: ("Tactics and endgames", "Double attack, pin, skewer, discovery and more, plus the most important pawn and rook endgames."),
         4: ("Practice games", "Games at odds, pawn chess and gladiator fights against the computer.")}
PARTS = PARTS_EN if EN else PARTS_DE
AT_BOARD = T("Am Brett", "At the board")
TYPES = {"moves": AT_BOARD, "squares": AT_BOARD, "reach": AT_BOARD, "capture": AT_BOARD,
         "checks": AT_BOARD, "draw": AT_BOARD, "game": T("Partie", "Game")}

# ---------------------------------------------------------------- parsing

def parse(path):
    ch = {"items": []}
    cur = None
    lines = open(path, encoding="utf-8").read().splitlines()
    for raw in lines:
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if line in ("[lesson]", "[exercise]"):
            cur = {"kind": line[1:-1], "frames": [], "options": [], "alt": [], "texts": {}}
            ch["items"].append(cur)
            continue
        if ":" not in line:
            continue
        key, val = line.split(":", 1)
        key, val = key.strip(), val.strip().replace("\\n", "\n")
        lang = None
        if key.endswith(".de") or key.endswith(".en"):
            key, lang = key[:-3], key[-2:]
        if lang is not None and lang != LANG:
            continue
        if cur is None:
            ch[key] = val
            continue
        if key == "frame":
            cur["frames"].append({"cmd": val, "caption": "", "bubble": ""})
        elif key in ("caption", "bubble") and cur["frames"]:
            cur["frames"][-1][key] = val
        elif key == "option":
            cur["options"].append(val)
        elif key == "alt":
            cur["alt"].append(val)
        elif key in ("fen",) and "fen" in cur and cur["frames"]:
            pass
        else:
            cur["texts"][key] = val
            cur[key] = val
    ch["part"], ch["order"] = int(ch["part"]), int(ch["order"])
    return ch

# ---------------------------------------------------------------- chess helpers

def board_from(fen):
    try:
        return chess.Board(fen)
    except ValueError:
        b = chess.Board(None)
        b.set_board_fen(fen.split()[0])
        b.turn = chess.BLACK if " b " in fen else chess.WHITE
        return b

def apply_uci(b, m):
    mv = chess.Move.from_uci(m[:4] + (m[4:].lower() if len(m) > 4 else ""))
    for lm in b.legal_moves:
        if lm.from_square == mv.from_square and lm.to_square == mv.to_square and (
                lm.promotion == mv.promotion or (mv.promotion is None and lm.promotion == chess.QUEEN)):
            b.push(lm)
            return mv
    pc = b.remove_piece_at(mv.from_square)
    if pc:
        b.set_piece_at(mv.to_square, pc)
    b.turn = not b.turn
    return mv

DE = {"N": "S", "B": "L", "R": "T", "Q": "D", "K": "K"}

def de_san(s):
    if EN:
        return s
    s = s.replace("O-O", "0-0")
    return re.sub(r"[NBRQK]", lambda m: DE[m.group(0)], s)

def line_text(b, sans):
    b = b.copy()
    out = []
    first = True
    for san in sans:
        try:
            mv = b.parse_san(san)
        except ValueError:
            out.append(de_san(san))
            continue
        s = de_san(b.san(mv))
        n = b.fullmove_number
        if b.turn == chess.WHITE:
            out.append(f"{n}. {s}")
        else:
            out.append(f"{n}… {s}" if first else s)
        first = False
        b.push(mv)
    return " ".join(out)

def ordered(b):
    ms = list(b.legal_moves)
    ms.sort(key=lambda m: (not b.gives_check(m), not b.is_capture(m)))
    return ms

def mate_search(b, n):
    """returns a mating line (list of moves) for side to move in <= n, or None"""
    for m in ordered(b):
        b.push(m)
        if b.is_checkmate():
            b.pop()
            return [m]
        if n > 1 and not b.is_game_over():
            worst = None
            ok = True
            for r in ordered(b):
                b.push(r)
                sub = mate_search(b, n - 1)
                b.pop()
                if sub is None:
                    ok = False
                    break
                if worst is None or len(sub) > len(worst[1]):
                    worst = (r, sub)
            if ok and worst:
                b.pop()
                return [m, worst[0]] + worst[1]
        b.pop()
    return None

def moves_to_san(b, moves):
    b = b.copy()
    out = []
    for m in moves:
        out.append(b.san(m))
        b.push(m)
    return out

# ---------------------------------------------------------------- board svg

def sq_xy(sq, flip):
    f, r = chess.square_file(sq), chess.square_rank(sq)
    if flip:
        return (7 - f) * 45, r * 45
    return f * 45, (7 - r) * 45

def parse_sq(s):
    try:
        return chess.parse_square(s)
    except ValueError:
        return None

def board_svg(b, flip=False, cmds="", bubble="", last=None, cls="bd"):
    o = [f'<svg class="{cls}" viewBox="-1 -1 362 362" xmlns="http://www.w3.org/2000/svg">']
    o.append('<rect x="-1" y="-1" width="362" height="362" fill="#6b4f33"/>')
    for sq in chess.SQUARES:
        x, y = sq_xy(sq, flip)
        light = (chess.square_file(sq) + chess.square_rank(sq)) % 2 == 1
        o.append(f'<rect x="{x}" y="{y}" width="45" height="45" fill="{"#efdcbc" if light else "#b88b62"}"/>')
    if last:
        for sq in last:
            x, y = sq_xy(sq, flip)
            o.append(f'<rect x="{x}" y="{y}" width="45" height="45" fill="#e8d84a" opacity=".45"/>')
    arrows, frames, rects, bubbles = [], [], [], []
    for part in [p.strip() for p in cmds.split(";") if p.strip()]:
        w = part.split()
        verb, args = w[0].lower(), w[1:]
        if verb in ("arrow", "darrow"):
            col = COLORS.get(args[1] if len(args) > 1 else "green", COLORS["green"])
            arrows.append((args[0], col, verb == "darrow"))
        elif verb in ("mark", "frame", "rect", "bubble"):
            sqs = [parse_sq(a) for a in args if parse_sq(a) is not None]
            cn = [a for a in args if a in COLORS]
            col = COLORS[cn[0]] if cn else COLORS["yellow" if verb == "mark" else "green"]
            if verb == "mark":
                for sq in sqs:
                    x, y = sq_xy(sq, flip)
                    o.append(f'<rect x="{x}" y="{y}" width="45" height="45" fill="{col}" opacity=".45"/>')
            elif verb == "frame":
                frames += [(sq, col) for sq in sqs]
            elif verb == "rect" and len(sqs) == 2:
                rects.append((sqs, col))
            elif verb == "bubble" and sqs:
                bubbles.append(sqs[0])
    # coordinates
    for i in range(8):
        f = 7 - i if flip else i
        r = i if flip else 7 - i
        lightbottom = ((f + (7 if flip else 0)) % 2 == 1)
        o.append(f'<text x="{i*45+42}" y="357" class="co" text-anchor="end" fill="{"#b88b62" if (f + (7 if flip else 0)) % 2 else "#efdcbc"}">{"abcdefgh"[f]}</text>')
        o.append(f'<text x="2" y="{i*45+11}" class="co" fill="{"#b88b62" if ((0 if not flip else 7) + r) % 2 else "#efdcbc"}">{r+1}</text>')
    for sq in chess.SQUARES:
        pc = b.piece_at(sq)
        if pc:
            x, y = sq_xy(sq, flip)
            name = ("w" if pc.color else "b") + pc.symbol().upper()
            o.append(f'<use href="#{name}" x="{x}" y="{y}" width="45" height="45"/>')
    for sq, col in frames:
        x, y = sq_xy(sq, flip)
        o.append(f'<rect x="{x+2.5}" y="{y+2.5}" width="40" height="40" fill="none" stroke="{col}" stroke-width="4" rx="3"/>')
    for (a, c), col in rects:
        xa, ya = sq_xy(a, flip)
        xc, yc = sq_xy(c, flip)
        x0, y0, x1, y1 = min(xa, xc), min(ya, yc), max(xa, xc) + 45, max(ya, yc) + 45
        o.append(f'<rect x="{x0+1.5}" y="{y0+1.5}" width="{x1-x0-3}" height="{y1-y0-3}" fill="none" stroke="{col}" stroke-width="3" stroke-dasharray="9 5" rx="4"/>')
    for uci, col, dashed in arrows:
        a, c = parse_sq(uci[:2]), parse_sq(uci[2:4])
        if a is None or c is None:
            continue
        xa, ya = sq_xy(a, flip)
        xc, yc = sq_xy(c, flip)
        xa, ya, xc, yc = xa + 22.5, ya + 22.5, xc + 22.5, yc + 22.5
        # knight jump: an L with the long leg first, as in the program
        df = abs(chess.square_file(c) - chess.square_file(a))
        dr = abs(chess.square_rank(c) - chess.square_rank(a))
        pts = [(xa, ya)]
        if df * dr == 2:
            pts.append((xa, yc) if dr > df else (xc, ya))
        pts.append((xc, yc))
        lx, ly = pts[-2]
        dx, dy = xc - lx, yc - ly
        ln = (dx * dx + dy * dy) ** .5
        ux, uy = dx / ln, dy / ln
        hx, hy = xc - ux * 16, yc - uy * 16
        px, py = -uy, ux
        dash = ' stroke-dasharray="10 6"' if dashed else ""
        fx, fy = pts[1][0] - xa, pts[1][1] - ya
        fl = (fx * fx + fy * fy) ** .5
        shaft = [(xa + fx / fl * 8, ya + fy / fl * 8)] + pts[1:-1] + [(hx, hy)]
        sp = " ".join(f"{x:.1f},{y:.1f}" for x, y in shaft)
        o.append(f'<g opacity=".82"><polyline points="{sp}" fill="none" stroke="{col}" stroke-width="7" stroke-linecap="round" stroke-linejoin="round"{dash}/>'
                 f'<polygon points="{xc-ux*2:.1f},{yc-uy*2:.1f} {hx+px*11:.1f},{hy+py*11:.1f} {hx-px*11:.1f},{hy-py*11:.1f}" fill="{col}"/></g>')
    for sq in bubbles:
        x, y = sq_xy(sq, flip)
        t = html.escape(bubble)
        wdt = max(26, 9 * len(bubble) + 12)
        bx = min(max(x + 22.5 - wdt / 2, 1), 359 - wdt)
        by = y - 24 if y >= 30 else y + 47
        o.append(f'<g><rect x="{bx:.1f}" y="{by}" width="{wdt}" height="22" rx="7" fill="#fffbe8" stroke="#3a2c1d" stroke-width="1.5"/>'
                 f'<text x="{bx+wdt/2:.1f}" y="{by+16}" class="bu" text-anchor="middle">{t}</text></g>')
    o.append("</svg>")
    return "".join(o)

def piece_defs():
    out = ['<svg width="0" height="0" style="position:absolute"><defs>']
    for p in "wK wQ wR wB wN wP bK bQ bR bB bN bP".split():
        s = open(os.path.join(SRC, "pieces/cburnett", p + ".svg"), encoding="utf-8").read()
        inner = re.sub(r"^.*?<svg[^>]*>", "", s, flags=re.S)
        inner = re.sub(r"</svg>\s*$", "", inner)
        out.append(f'<symbol id="{p}" viewBox="0 0 45 45">{inner}</symbol>')
    out.append("</defs></svg>")
    return "".join(out)

# ---------------------------------------------------------------- text

def md(s):
    s = html.escape(s or "")
    s = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", s)
    s = re.sub(r"(?<![\w*])\*(?!\s)(.+?)(?<!\s)\*(?![\w*])", r"<i>\1</i>", s)
    return s.replace("\n", "<br>")

def title_html(t):
    t = html.escape(t)
    return re.sub(r"\s*\((lichess)\)", r' <span class="src">Lichess</span>', t)

# ---------------------------------------------------------------- build

chapters = sorted((parse(p) for p in glob.glob(os.path.join(SRC, "school", "*.txt"))), key=lambda c: (c["part"], c["order"]))
for c in chapters:
    c["num"] = f'{c["part"]}.{c["order"]}'
    c["anchor"] = f'k{c["part"]}-{c["order"]:02d}'

def page(anchor):
    return str(PAGES.get(anchor, "000"))

def marker(anchor):
    return f'<span class="mk">@@{anchor}@@</span>' if MARKERS else ""

solutions = {}   # chapter anchor -> list of (num, html)
body = []
total_ex = 0
for c in chapters:
    body.append(f'<section class="chapter" id="{c["anchor"]}">{marker(c["anchor"])}')
    body.append(f'<div class="chead"><div class="cnum">{T("Kapitel", "Chapter")} {c["num"]}</div><h2>{html.escape(c["title"])}</h2></div>')
    body.append(f'<p class="intro">{md(c.get("intro", ""))}</p>')
    seen_cards = set()
    exn = 0
    sols = []
    open_grid = False

    def close_grid():
        global open_grid
        if open_grid:
            body.append("</div>")
            open_grid = False

    def card(it):
        t, x = it.get("card.title", ""), it.get("card", "")
        if not x or (t, x) in seen_cards:
            return ""
        seen_cards.add((t, x))
        return f'<aside class="card"><div class="ct">{html.escape(t) or T("Gut zu wissen", "Good to know")}</div>{md(x)}</aside>'

    for it in c["items"]:
        if it["kind"] == "lesson":
            close_grid()
            body.append('<div class="lesson">')
            body.append(f'<h3>{html.escape(it.get("title", ""))}</h3>')
            if it.get("text"):
                body.append(f'<p>{md(it["text"])}</p>')
            k = card(it)
            if k:
                body.append(k)
            b = board_from(it["fen"])
            flip = it.get("flip") == "1"
            frames = it["frames"] or [{"cmd": "", "caption": "", "bubble": ""}]
            n = len(frames)
            body.append(f'<div class="frames n{min(n,3)}">')
            for i, fr in enumerate(frames):
                last = None
                for part in [p.strip() for p in fr["cmd"].split(";") if p.strip()]:
                    w = part.split()
                    if w[0].lower() == "fen":
                        b = board_from(" ".join(w[1:]))
                    elif w[0].lower() == "move":
                        mv = apply_uci(b, w[1])
                        last = (mv.from_square, mv.to_square)
                svg = board_svg(b, flip, fr["cmd"], fr.get("bubble", ""), last)
                cap = md(fr.get("caption", ""))
                step = f'<span class="step">{i+1}</span>' if n > 1 else ""
                body.append(f'<figure>{svg}<figcaption>{step}{cap}</figcaption></figure>')
            body.append("</div></div>")
            continue
        # exercise
        exn += 1
        total_ex += 1
        typ = it.get("type", "line")
        k = card(it).replace('<aside class="card">', '<aside class="card excard">')
        if not open_grid:
            body.append('<div class="exgrid">')
            open_grid = True
        b = board_from(it["fen"])
        flip = it.get("flip") == "1"
        cmds = it["frames"][0]["cmd"] if it["frames"] else ""
        bub = it["frames"][0].get("bubble", "") if it["frames"] else ""
        if typ == "reach" and it.get("targets"):
            cmds += "; frame " + it["targets"] + " blue"
        svg = board_svg(b, flip, cmds, bub)
        exid = f'{c["anchor"]}-a{exn}'
        practice = typ in TYPES or (typ == "mate" and "mate" not in it)
        badge = f'<span class="kind">{TYPES.get(typ, AT_BOARD)}</span>' if practice else ""
        turn = ""
        if typ == "line" or (typ == "mate" and "mate" in it):
            turn = f'<span class="turn {"tb" if b.turn == chess.BLACK else "tw"}" title="{T('am Zug', 'to move')}"></span>'
        q = ""
        if typ == "quiz":
            q = f'<div class="q">{md(it.get("question", ""))}</div><ol class="opts">' + "".join(
                f"<li>{md(o)}</li>" for o in it["options"]) + "</ol>"
        hint = f'<div class="hint"><b>{T("Tipp", "Hint")}:</b> {md(it["hint"])}</div>' if it.get("hint") else ""
        # solution
        sol = None
        if typ == "line" and it.get("solution"):
            sol = line_text(b, it["solution"].split())
            alts = [a for a in it["alt"] if a.strip()]
            if alts:
                firsts = []
                for a in alts:
                    for s in a.split():
                        firsts.append(line_text(b, [s]).split(" ")[-1])
                sol += f' <span class="alt">({T("auch", "also")} {", ".join(firsts)})</span>'
        elif typ == "mate" and "mate" in it:
            n = int(it.get("mate", "1"))
            ml = mate_search(b.copy(), n)
            if ml:
                sans = moves_to_san(b, ml)
                sol = line_text(b, sans if n > 1 else sans[:1])
            else:
                print("no mate found", c["anchor"], exn, it["fen"], file=sys.stderr)
        elif typ == "quiz" and it.get("answer"):
            a = int(it["answer"]) - 1
            sol = f'{"abcdefgh"[a]}) {md(it["options"][a])}'
        elif typ == "squares" and it.get("squares"):
            sol = T("Die Felder ", "The squares ") + ", ".join(it["squares"].split()) + "."
        elif typ == "reach" and it.get("targets"):
            sol = None
        if it.get("done") and typ == "quiz" and sol:
            a = int(it["answer"]) - 1
            opt, done = it["options"][a], it["done"]
            if done.lower().startswith(opt.lower()):
                sol = f'{"abcdefgh"[a]}) {md(done)}'
            else:
                sol += f' <span class="done">– {md(done)}</span>'
        sollink = ""
        if sol:
            sols.append((exn, exid, sol, it.get("title", "")))
            sollink = f'<a class="sl" href="#l-{exid}">{T("Lösung", "Solution")}</a>'
        body.append(f'<div class="ex" id="{exid}"><div class="exh"><span class="exn">{exn}</span>'
                    f'<span class="ext">{title_html(it.get("title", ""))}</span>{badge}</div>{svg}'
                    f'<div class="task">{turn}{md(it.get("task", ""))}</div>{q}{hint}{k}{sollink}</div>')
    close_grid()
    if c.get("summary"):
        body.append(f'<aside class="summary">{md(c["summary"])}</aside>')
    body.append("</section>")
    solutions[c["anchor"]] = sols

# group chapters into parts with divider pages
parts_html = []
idx = 0
for p in sorted(PARTS):
    t, sub = PARTS[p]
    parts_html.append(f'<section class="partpage" id="t{p}">{marker(f"t{p}")}<div class="pnum">{T("Teil", "Part")} {p}</div>'
                      f'<h1>{html.escape(t)}</h1><p>{html.escape(sub)}</p><ul>')
    for c in chapters:
        if c["part"] == p:
            parts_html.append(f'<li><a href="#{c["anchor"]}"><span>{c["num"]}</span> {html.escape(c["title"])}</a></li>')
    parts_html.append("</ul></section>")
    # chapter bodies of this part
    start = None
    for i, c in enumerate(chapters):
        pass
    parts_html.append("@@PART%d@@" % p)

body_html = "\n".join(body)
# split body per part by chapter sections
sections = re.split(r'(?=<section class="chapter")', body_html)
per_part = {p: [] for p in PARTS}
for s in sections:
    m = re.match(r'<section class="chapter" id="k(\d)-', s)
    if m:
        per_part[int(m.group(1))].append(s)
main = "\n".join(parts_html)
for p in PARTS:
    main = main.replace("@@PART%d@@" % p, "\n".join(per_part[p]))

# solutions appendix
sol_html = [f'<section class="solutions" id="loesungen">{marker("loesungen")}<h1>{T("Lösungen", "Solutions")}</h1>'
            + T('<p class="intro">Hier findest du die Lösungen der Aufgaben, Kapitel für Kapitel. Ein Klick auf die Nummer bringt dich zurück zur Aufgabe. '
                'Bei den Matt- und Taktikaufgaben steht die Hauptvariante, oft gibt es noch andere gute Züge. Aufgaben „am Brett“ und Partien löst du in mbChess selbst, sie haben hier keine Lösung.</p>',
                '<p class="intro">Here are the solutions of the exercises, chapter by chapter. A click on the number takes you back to the exercise. '
                'For the mate and tactics puzzles the main line is given, often there are other good moves as well. Exercises "at the board" and games are solved in mbChess itself, they have no solution here.</p>')]
for c in chapters:
    s = solutions[c["anchor"]]
    if not s:
        continue
    sol_html.append(f'<div class="solch" id="l-{c["anchor"]}">{marker("l-" + c["anchor"])}<h2>{c["num"]} {html.escape(c["title"])}</h2><dl>')
    for n, exid, text, t in s:
        sol_html.append(f'<div class="sol" id="l-{exid}"><dt><a href="#{exid}">{n}</a></dt><dd>{text}</dd></div>')
    sol_html.append("</dl></div>")
sol_html.append("</section>")

# glossary (tools/school-book/glossary.txt)
def parse_glossary(path):
    entries, cur = {}, None
    for raw in open(path, encoding="utf-8").read().splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        m = re.fullmatch(r"\[([\w-]+)\]", line)
        if m:
            cur = entries.setdefault(m.group(1), {"id": m.group(1)})
            continue
        if cur is None or ":" not in line:
            continue
        key, val = (x.strip() for x in line.split(":", 1))
        if key.endswith(".de") or key.endswith(".en"):
            if key[-2:] != LANG:
                continue
            key = key[:-3]
        cur[key] = val
    return entries

def sort_key(t):
    t = t.lower()
    for a, b in (("ä", "a"), ("ö", "o"), ("ü", "u"), ("ß", "ss"), ("é", "e"), ("'", "")):
        t = t.replace(a, b)
    return re.sub(r"^[^a-z0-9]+", "", t)

GLOSSARY = parse_glossary(os.path.join(os.path.dirname(os.path.abspath(__file__)), "glossary.txt"))
by_id = {c.get("id"): c for c in chapters}
glo_html = [f'<section class="glossary" id="glossar">{marker("glossar")}<h1>{T("Glossar", "Glossary")}</h1>'
            + T('<p class="intro">Kurze Erklärungen zu Begriffen, die dir beim Schach, in Büchern und in Schachprogrammen begegnen. '
                'Ein Klick auf einen Verweis führt zum Begriff oder zum Kapitel, in dem er erklärt wird.</p>',
                '<p class="intro">Short explanations of terms you will meet in chess, in books and in chess programs. '
                'A click on a reference takes you to the term or to the chapter that explains it.</p>')
            + '<div class="gl">']
letter = None
missing = []
for e in sorted(GLOSSARY.values(), key=lambda e: sort_key(e.get("sort", e.get("term", e["id"])))):
    term = e.get("term", e["id"])
    first = sort_key(e.get("sort", term))[:1].upper()
    if first != letter:
        letter = first
        glo_html.append(f'<div class="gll">{letter}</div>')
    refs = []
    ch = by_id.get(e.get("chapter"))
    if e.get("chapter") and not ch:
        missing.append(e["chapter"])
    if ch:
        refs.append(f'<a class="gch" href="#{ch["anchor"]}">{T("Kapitel", "Chapter")} {ch["num"]} {html.escape(ch["title"])}, {T("S.", "p.")}&nbsp;{page(ch["anchor"])}</a>')
    see = []
    for sid in e.get("see", "").split():
        if sid in GLOSSARY:
            see.append(f'<a href="#g-{sid}">{html.escape(GLOSSARY[sid].get("term", sid))}</a>')
        else:
            missing.append(sid)
    if see:
        refs.append(f'<span class="gsee">→ {", ".join(see)}</span>')
    glo_html.append(f'<div class="ge" id="g-{e["id"]}"><dt>{html.escape(term)}</dt><dd>{md(e.get("text", ""))}'
                    + (f'<div class="gref">{" ".join(refs)}</div>' if refs else "") + '</dd></div>')
glo_html.append("</div></section>")
if missing:
    print("glossary: unknown references", missing, file=sys.stderr)

# toc
toc = [f'<section class="toc" id="inhalt"><h1>{T("Inhalt", "Contents")}</h1>']
toc.append(f'<a class="tl t0" href="#vorwort"><span class="tt">{T("Vorwort", "Foreword")}</span><span class="dots"></span><span class="pg">{page("vorwort")}</span></a>')
for p in sorted(PARTS):
    toc.append(f'<a class="tl t1" href="#t{p}"><span class="tt">{T("Teil", "Part")} {p}: {html.escape(PARTS[p][0])}</span><span class="dots"></span><span class="pg">{page(f"t{p}")}</span></a>')
    for c in chapters:
        if c["part"] == p:
            toc.append(f'<a class="tl t2" href="#{c["anchor"]}"><span class="tt"><span class="tn">{c["num"]}</span>{html.escape(c["title"])}</span><span class="dots"></span><span class="pg">{page(c["anchor"])}</span></a>')
toc.append(f'<a class="tl t1" href="#loesungen"><span class="tt">{T("Lösungen", "Solutions")}</span><span class="dots"></span><span class="pg">{page("loesungen")}</span></a>')
toc.append(f'<a class="tl t1" href="#glossar"><span class="tt">{T("Glossar", "Glossary")}</span><span class="dots"></span><span class="pg">{page("glossar")}</span></a>')
toc.append("</section>")

img = lambda p: "file://" + os.path.abspath(os.path.join(SRC, p))
start = chess.Board()
cover_board = board_svg(chess.Board("r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4"), False,
                        "arrow h5f7 red; frame f7 red", "", None, "bd cover-bd")

n_lessons = sum(1 for c in chapters for i in c["items"] if i["kind"] == "lesson")
cover = f'''<section class="cover">
<div class="cv-top"><img src="{img("icons/mbchess.png")}" class="cv-logo"><span>mbChess</span></div>
<div class="cv-title"><div class="cv-kicker">{T("Die Schachschule", "The chess school")}</div><div class="cvh">{T("Lerne Schach<br>mit mbChess", "Learn chess<br>with mbChess")}</div>
<div class="cv-sub">{T(f"Ein Grundkurs in {len(chapters)} Kapiteln mit {n_lessons} Lektionen und {total_ex} Aufgaben", f"A beginners' course in {len(chapters)} chapters with {n_lessons} lessons and {total_ex} exercises")}</div></div>
<div class="cv-board">{cover_board}</div>
<div class="cv-foot"><span>© Michael Bergmann 2026</span><span>{("Version " + VERSION) if VERSION else ""}</span></div>
</section>'''

FOREWORD_DE = '''<p class="lead">Hallo! Ich bin dein Tutor aus mbChess. Dieses Buch ist der Grundkurs der Schachschule zum Lesen, Blättern und Ausdrucken.</p>
<p>Du fängst ganz vorn an: Wie zieht der König, wie der Springer, was ist Schach und was ist Matt? Am Ende des ersten Teils lernst du, Schachnotation zu lesen, so wie sie in Büchern und in der Analyse von mbChess steht. Danach lernst du, Figuren anzugreifen und zu verteidigen, und übst die wichtigsten Mattbilder. Im dritten Teil kommen die Taktiken, die jede Schachspielerin und jeder Schachspieler kennen sollte, und die ersten Endspiele. Zum Schluss spielst du Übungspartien.</p>
<p>Jedes Kapitel beginnt mit einer kurzen Einleitung. In den <b>Lektionen</b> zeigen nummerierte Diagramme Schritt für Schritt, was auf dem Brett passiert. Farbige Pfeile zeigen Züge und Angriffe, umrandete Felder die wichtigen Felder. Danach kommen die <b>Aufgaben</b>. Ein kleiner Kreis neben der Aufgabe zeigt, wer am Zug ist: weiß oder schwarz. Die Lösungen stehen am Ende des Buches, ein Klick auf „Lösung“ bringt dich direkt dorthin. Ganz hinten erklärt ein <b>Glossar</b> die wichtigsten Begriffe aus der Schachwelt, von <i>Abzug</i> über <i>FEN</i> und <i>PGN</i> bis <i>Zugzwang</i>.</p>
<p>Aufgaben mit dem Zeichen <span class="kind">Am Brett</span> und die Partien in Teil 4 spielst du am besten in mbChess selbst (Menü <i>Training › Schachschule</i>). Dort antwortet der Computer auf deine Züge, und der Tutor erklärt dir deine Fehler. Für die Notation gibt es außerdem <i>Training › Notation lesen</i> mit animierten Beispielen.</p>
<p>Viel Spaß beim Lernen!</p>'''
FOREWORD_EN = '''<p class="lead">Hello! I am your tutor from mbChess. This book is the beginners' course of the chess school for reading, browsing and printing.</p>
<p>You start right at the beginning: how does the king move, how the knight, what is check and what is mate? At the end of the first part you learn to read chess notation, the way it is printed in books and in the analysis of mbChess. Then you learn to attack and defend pieces and practise the most important mating patterns. The third part brings the tactics every chess player should know, and the first endgames. At the end you play practice games.</p>
<p>Every chapter starts with a short introduction. In the <b>lessons</b> numbered diagrams show step by step what happens on the board. Coloured arrows show moves and attacks, framed squares the important squares. Then come the <b>exercises</b>. A small circle next to an exercise shows who is to move: white or black. The solutions are at the end of the book; a click on "Solution" takes you straight there. At the very end a <b>glossary</b> explains the most important terms of the chess world, from <i>castling</i> and <i>FEN</i> to <i>PGN</i> and <i>zugzwang</i>.</p>
<p>Exercises marked <span class="kind">At the board</span> and the games in part 4 are best played in mbChess itself (menu <i>Training › Chess school</i>). There the computer answers your moves, and the tutor explains your mistakes. For notation there is also <i>Training › Reading notation</i> with animated examples.</p>
<p>Have fun learning!</p>'''
IMPRINT_DE = '''<b>Lerne Schach mit mbChess</b> · © Michael Bergmann 2026 · Texte, Lektionen und eigene Stellungen: mbChess, GPL-3.0-or-later.
Aufgaben mit dem Zeichen <span class="src">Lichess</span> stammen aus der Lichess-Aufgabendatenbank (lichess.org, CC0). Schachfiguren „cburnett“ von Colin M. L. Burnett, GPL-2.0-or-later.'''
IMPRINT_EN = '''<b>Learn chess with mbChess</b> · © Michael Bergmann 2026 · Texts, lessons and own positions: mbChess, GPL-3.0-or-later.
Exercises marked <span class="src">Lichess</span> come from the Lichess puzzle database (lichess.org, CC0). Chess pieces "cburnett" by Colin M. L. Burnett, GPL-2.0-or-later.'''

foreword = f'''<section class="foreword" id="vorwort">{marker("vorwort")}<h1>{T("Vorwort", "Foreword")}</h1>
<div class="fw"><img src="{img("images/tutor.png")}" class="tutor"><div>
{FOREWORD_EN if EN else FOREWORD_DE}</div></div>
<div class="imprint">{IMPRINT_EN if EN else IMPRINT_DE}</div>
</section>'''

css = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "book.css"), encoding="utf-8").read()
doc = f'''<!doctype html><html lang="{LANG}"><head><meta charset="utf-8"><title>{BOOK_TITLE}</title>
<style>{css.replace("Lerne Schach mit mbChess", BOOK_TITLE)}</style></head><body>{piece_defs()}
{cover}
{"".join(toc)}
{foreword}
{main}
{"".join(sol_html)}
{"".join(glo_html)}
</body></html>'''
open(OUT, "w", encoding="utf-8").write(doc)
json.dump({'chapters': [[c['anchor'], c['num'] + ' ' + c['title'], c['part']] for c in chapters], 'parts': {p: T('Teil', 'Part') + ' %d: %s' % (p, PARTS[p][0]) for p in PARTS}, 'lang': LANG, 'title': BOOK_TITLE, 'glossary': [[ 'g-' + e['id'], e.get('term', e['id'])] for e in sorted(GLOSSARY.values(), key=lambda e: sort_key(e.get('sort', e.get('term', e['id']))))]}, open(OUT + '.json', 'w'), ensure_ascii=False)
print("chapters", len(chapters), "lessons", n_lessons, "exercises", total_ex, file=sys.stderr)
