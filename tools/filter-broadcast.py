#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Filters PGN games for the built-in opening book (tools/make-builtin-book.sh): standard
chess from the start position, finished, at least 10 moves, both players rated MINELO or more.
Comments and NAGs are removed, only a few tags are kept.

    zstd -dc lichess_db_broadcast_*.pgn.zst | python3 tools/filter-broadcast.py 2300 out.pgn
"""
import sys, re
minelo=int(sys.argv[1]); out=open(sys.argv[2],'w')
hdr=[]; body=[]; n=k=0
def flush():
    global n,k
    if not hdr: return
    n+=1
    h=dict(re.match(r'\[(\w+) "(.*)"\]',l).groups() for l in hdr if re.match(r'\[(\w+) "(.*)"\]',l))
    try: we=int(h.get('WhiteElo','0')); be=int(h.get('BlackElo','0'))
    except: return
    if 'FEN' in h or h.get('Variant','Standard')!='Standard': return
    if min(we,be)<minelo or h.get('Result','*') not in ('1-0','0-1','1/2-1/2'): return
    mv=' '.join(body)
    mv=re.sub(r'\{[^}]*\}','',mv); mv=re.sub(r'\$\d+','',mv)
    if len(mv.split())<20: return
    k+=1
    for t in ('Event','White','Black','Result','WhiteElo','BlackElo','ECO','Date'):
        if t in h: out.write('[%s "%s"]\n'%(t,h[t]))
    out.write('\n'+' '.join(mv.split())+'\n\n')
inb=False
for line in sys.stdin:
    line=line.rstrip('\n')
    if line.startswith('['):
        if inb: flush(); hdr=[]; body=[]; inb=False
        hdr.append(line)
    elif line.strip():
        inb=True; body.append(line)
flush(); print(n, 'games read,', k, 'kept', file=sys.stderr)
