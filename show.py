"""List one module's procedures with calls, link entries and strings resolved.  show.py IMAGE MODULE"""

import re, sys
from rif import Rif
from names import public, public14
from procs import procedures

r = Rif(open(sys.argv[1], 'rb').read())
names = (public14 if '14' in sys.argv[1] else public)(r)[0]
no = int(sys.argv[2])
P = procedures(r, names)
m = r.mods[no - 1]
L = (m['link'] - r.linktab) // 4
starts = sorted(x['code'] for x in r.mods)
end = min([s for s in starts if s > m['code']], default=r.pure)
label = lambda a: '.'.join(names[a]) if a in names else f'P{a:05X}'


def link(i):
    k, v = r.links[L + i]
    if k == 1:
        q = r.proc(v)
        return f'{label(q)} [module {v & 0xFFFF}]'
    s = r.mem[v : v + 24]
    return f'section {k} {v:05X} {bytes(s)!r}'


if __name__ == '__main__':
    print('module', no, {k: hex(v) for k, v in m.items()}, 'end', hex(end))
    for a in sorted(P):
        if not m['code'] <= a < end:
            continue
        print(f'\n{label(a)}:')
        b = P[a]
        targets = {int(x, 16) for _, t in b.values() for x in re.findall(r"; H'([0-9A-F]+)", t)}
        for x in sorted(b):
            t = b[x][1]
            note = '; '.join(link(int(i)) for i in re.findall(r'EXT\((-?\d+)\)', t))
            if t.startswith('BSR'):
                note = label(int(t.split("H'")[1], 16))
            print(f"{'>' if x in targets else ' '}{x:05X} {t:44}{'; ' + note if note else ''}")
