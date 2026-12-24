"""Describe every module of Panos 1.40: size, procedures, public names, SVCs, and the modules it calls."""

import re, sys
from collections import defaultdict
from rif import Rif
from names import public14, owner
from procs import procedures

r = Rif(open(sys.argv[1], 'rb').read())
names = public14(r)[0]
P = procedures(r, names)
st = sorted((m['code'], m['no']) for m in r.mods)
size = {
    n: (st[i + 1][0] if i + 1 < len(st) else r.base[3] + r.h['read']) - a
    for i, (a, n) in enumerate(st)
}
info = defaultdict(lambda: [0, set(), defaultdict(int), set(), 0])
for a, b in P.items():
    n = owner(r, a)
    i = info[n]
    i[0] += 1
    m = r.mods[n - 1]
    L = (m['link'] - r.linktab) // 4
    if a in names:
        i[1].add(names[a])
    for x, (k, t) in b.items():
        if t.startswith('CXP EXT'):
            kind, v = r.links[L + int(re.search(r'\((-?\d+)', t)[1])]
            if kind == 1 and (v & 0xFFFF) != n:
                i[3].add(v & 0xFFFF)
        if t.startswith('SVC'):
            i[4] += 1
print(
    '| No. | At | Bytes | Procedures | SVCs | Public names | Calls modules |\n|---|---|---|---|---|---|---|'
)
for a, n in st:
    if n == 52:
        size[n] = r.mods[55]['code'] - a
    i = info[n]
    mods = sorted({m for m, _ in i[1]})
    pub = [x for _, x in i[1]]
    nx = [x for x in pub if x[0] != 'X']
    what = (
        ', '.join(mods)
        + ': '
        + ', '.join(sorted(nx)[:4])
        + (f' and {len(nx) - 4} more' if len(nx) > 4 else '')
        if nx
        else ', '.join(mods) + ': only the X versions'
        if pub
        else ''
    )
    print(
        f"| {n} | {a:05X} | {size[n]} | {i[0]} | {i[4] or ''} | {what} | {' '.join(map(str, sorted(i[3])))} |"
    )
