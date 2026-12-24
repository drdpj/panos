import sys, re

exec(open('decompile/check_map.py').read().split("print(len(syms)")[0])
from names import public
from procs import procedures

P = procedures(r, public(r)[0])
S = {a + (r.base[3] if s == 'read-only' else 0): k for k, (s, a) in syms.items()}
print(
    'map symbols found',
    len(set(S) & set(P)),
    'of',
    len(S),
    'extra',
    [hex(x) for x in sorted(set(P) - set(S))][:20],
    'missed',
    [S[a] for a in sorted(set(S) - set(P))][:60],
)
