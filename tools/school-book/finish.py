# SPDX-License-Identifier: GPL-3.0-or-later
# Adds the bookmarks and the metadata to the rendered book.
import json, sys
from pypdf import PdfReader, PdfWriter
src, pages, meta, out = sys.argv[1:5]
P = json.load(open(pages)); M = json.load(open(meta))
w = PdfWriter(clone_from=PdfReader(src))
EN = M.get("lang") == "en"
T = lambda de, en: en if EN else de
pg = lambda k: P[k] - 1
w.add_outline_item(T("Titel", "Title"), 0)
w.add_outline_item(T("Inhalt", "Contents"), 1)
w.add_outline_item(T("Vorwort", "Foreword"), pg("vorwort"))
for p, title in M["parts"].items():
    par = w.add_outline_item(title, pg("t" + p), bold=True)
    for a, t, cp in M["chapters"]:
        if str(cp) == p:
            w.add_outline_item(t, pg(a), parent=par)
sol = w.add_outline_item(T("Lösungen", "Solutions"), pg("loesungen"), bold=True)
for a, t, cp in M["chapters"]:
    if "l-" + a in P:
        w.add_outline_item(t, pg("l-" + a), parent=sol)
if "glossar" in P:
    w.add_outline_item(T("Glossar", "Glossary"), pg("glossar"), bold=True)
w.add_metadata({"/Title": M.get("title", "Lerne Schach mit mbChess"), "/Author": "Michael Bergmann", "/Subject": T("Der Grundkurs der mbChess-Schachschule", "The beginners' course of the mbChess chess school"), "/Creator": "mbChess"})
w.page_mode = "/UseOutlines"
w.write(out)
