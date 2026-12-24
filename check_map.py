"""Check rif.py against the linker's own map of the Panos 0.12 that we built."""

import re, sys
from rif import Rif

r = Rif(open(sys.argv[1], 'rb').read())
syms = {}
last = None
for l in open(sys.argv[2], encoding='latin1'):
    m = re.match(r'("[^"]+"\+?)?\s+code\s+(pure|read-only)\s+([0-9A-F]{8})\s+"([^"]+)"', l)
    if m:
        last = m[1] or last
        syms[(m[4], last.strip('"+'))] = (m[2], int(m[3], 16))
print(len(syms), 'code symbols in the map')
ends = 0
for (mod, name), (sec, a) in syms.items():
    a += r.base[3] if sec == 'read-only' else 0
    ends += r.mem[a] == 0x82
print(ends, 'start with ENTER (82)')
