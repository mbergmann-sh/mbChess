# SPDX-License-Identifier: GPL-3.0-or-later
# Finds the page of every anchor marker (@@name@@) in the first pass of the book.
import json, re, sys
from pypdf import PdfReader
r = PdfReader(sys.argv[1]); out = {}
for i, pg in enumerate(r.pages):
    for m in re.findall(r"@@([\w-]+)@@", pg.extract_text() or ""):
        out.setdefault(m, i + 1)
json.dump(out, open(sys.argv[2], "w")); print(len(r.pages), "pages", len(out), "anchors")
