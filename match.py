"""Match the procedures of one image against another's by their instructions.
Addresses that a link moves (SB offsets, link entries, branch targets) are masked. Constants, frame offsets,
registers and the order of the instructions are kept."""

import re, sys, json
from collections import Counter
from difflib import SequenceMatcher
from rif import Rif
from names import public, public14, owner
from procs import procedures


def norm(t):
    t = re.sub(r';.*', '', t).strip()
    t = re.sub(r'EXT\(-?\d+\)(\+-?\d+)?', 'EXT', t)
    t = re.sub(r'\*[+-]\d+', '*', t)
    t = re.sub(r"-?\d+(\(-?\d+\(SB\)\))", r'\1', t)
    return re.sub(r'-?\d+\(SB\)', 'SB', t)


CHECK = re.compile(r'(CMP|CHECK)')


def tokens(r, b):
    """Masked instructions of a traced procedure, without the compiler's range checks (compare, branch, BSR to a trap stub)."""
    x = sorted(b)
    t = [b[a][1] for a in x]
    keep = [True] * len(t)
    for i, s in enumerate(t):
        if (
            s.startswith('BSR') and (q := int(s.split("H'")[1], 16)) and r.mem[q] == 0x22
        ):  # the stub is a bare CXP
            keep[i] = False
            j = i - 1
            while (
                j >= 0
                and re.match(r'B[A-Z]{2} \*\+', t[j])
                and int(t[j].split("H'")[1], 16) in (x[i + 1] if i + 1 < len(x) else 0, x[i])
            ):
                keep[j] = False
                if CHECK.match(t[j - 1]):
                    keep[j - 1] = False
                j -= 2
    return [norm(s) for s, k in zip(t, keep) if k]


def load(path):
    r = Rif(open(path, 'rb').read())
    names = (public14 if '14' in path else public)(r)[0]
    P = {a: b for a, b in procedures(r, names).items() if r.mem[a] == 0x82}
    return (
        r,
        names,
        {a: tokens(r, b) for a, b in P.items()},
        {a: sum(k for k, _ in b.values()) for a, b in P.items()},
    )


def best(A, B):
    """For each procedure in A: (score, procedure in B)."""
    bags = {b: Counter(t) for b, t in B.items()}
    out = {}
    for a, t in A.items():
        bag = Counter(t)
        c = []
        for b, g in bags.items():
            n = len(t) + len(B[b])
            if min(len(t), len(B[b])) * 2 / n < 0.5:
                continue
            c.append((2 * sum((bag & g).values()) / n, b))
        top = sorted(c, reverse=True)[:6]
        out[a] = max(
            ((SequenceMatcher(None, t, B[b], autojunk=False).ratio(), b) for _, b in top),
            default=(0, None),
        )
    return out


if __name__ == '__main__':
    r, names, A, size = load(sys.argv[1])
    _, _, B, _ = load(sys.argv[2])
    m = best(A, B)
    big = [a for a in A if len(A[a]) >= 12]
    tot = sum(size[a] for a in big)
    print(sys.argv[2], '|', len(big), 'procedures of 12+ instructions,', tot, 'bytes')
    for lo, hi in ((1, 2), (0.9, 1), (0.75, 0.9), (0.6, 0.75), (0, 0.6)):
        g = [a for a in big if lo <= m[a][0] < hi]
        print(
            f'  {lo:.2f}+: {len(g):4} procedures {sum(size[a] for a in g):6} bytes {100 * sum(size[a] for a in g) / tot:5.1f}%'
        )
    if len(sys.argv) > 3:
        json.dump(
            {a: (round(s, 3), b, size[a], len(A[a])) for a, (s, b) in m.items()},
            open(sys.argv[3], 'w'),
        )
