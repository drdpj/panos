"""Run Acorn's own String, Store and Debug (Panos 1.40) in Beebium on sessions of calls, and save what each call does.

usage: calls_original.py PanData calls_vectors.h [PARTS]  (it also writes calls_names.h beside it)     see acorn.py. The sessions are divided among several emulators at once (6)
Everything the calls use is in 16 KB of memory at 60000. After each call its CRC is saved, so the C must leave every byte the same.
Replaced in the 32016: 02C50, which writes a character (it goes to a buffer); 02EBC, which waits for the Tube; 030EC, which lists the
procedures on the stack; 035D9, in Loader; and three instructions in Store that look at the stack pointer, which now read a variable.
"""

import pathlib, pickle, random, struct, subprocess, sys, time, zlib
from acorn import BASE, MODS, acorn
from make_c import s as c_string

MEM, SIZE, HEAP, TOP, VAR, INFO, BUF = 0x60000, 0x4000, 0x60400, 0x62C00, 0x62F00, 0x62F10, 0x63000
OUT_AT, OUT, CALLBACK, STACK_VAR, HEAP_END = 0x5004, 0x50000, 0x5200, 52, 12
# name: module, address, arguments
P = {
    n: (m, a, k)
    for m, t in {
        9: 'String_New 174c 1,String_Dispose 17a6 1,String_LengthC 176e 2,String_LengthS 178e 1,String_CopyCC 17f1 4,String_CopySC 1836 3,String_CopyCS 180c 2,String_CopySS 1851 1,'
        'String_ConcatSS 18d7 2,String_ConcatCS 18f2 3,String_ConcatSC 190d 3,String_ConcatCC 1928 6,String_EqualCC 19d1 4,String_EqualSS 1a46 2,String_EqualCS 1a72 3,'
        'String_CompareCC 1b54 5,String_CompareSS 1b72 3,String_CompareCS 1b90 4,String_FindC 1bae 4,String_FindS 1bf0 3,String_ExtractCC 1c26 6,String_ExtractSS 1c65 3',
        26: 'String_EqualNoCaseCC afad 4',
        13: 'Debug_WriteS 2e8c 2,Debug_WriteHex 3025 2,Debug_WriteInt 303c 2,Debug_Writeln 2c9d 0',
        12: 'Debug_Panic 2bd0 2',
        11: 'Store_Initialise 27fc 4,Store_Allocate 233e 2,Store_AllocateWithTag 235a 3,Store_Deallocate 24af 1,Store_DeallocateGroup 256e 1,Store_DeallocateTop 26c9 2,Store_DeallocateBottom 27be 2,'
        'Store_GetNewTag 1e98 0,Store_ReturnTag 1eb4 1,Store_SetStoreTag 1ed2 1,Store_SetHeapEnd 1eee 1,Store_ResetHeapEnd 1efe 0,Store_GetStoreInformation 1f48 1,Store_SystemAllocate 22f1 2,'
        'Store_SystemAllocateHere 230b 2,Store_SystemAllocateWithTag 2326 3,Store_SystemAllocateModule 22e4 1,Store_SystemDeallocate 24bd 1,Store_SystemDeallocateTop 26da 2,Store_SystemDeallocateBottom 27cf 2,'
        'Store_GetNewSystemTag 1e5e 0,Store_ReturnSystemTag 1e7a 1,Store_PushEnvironment 1dd7 0,Store_PopEnvironment 1df2 0,Store_ForEachBlock 1e0f 0,Store_DescribeUsedChain 1fe7 0',
        55: 'Store_XAllocate 17284 1,Store_XDeallocate 172a2 1,Store_XDeallocateGroup 172ba 1,Store_XSetStoreTag 172d2 1,Store_XGetNewTag 172ea 0,Store_XReturnTag 17301 1,Store_XAllocateWithTag 17319 2,'
        'Store_XDeallocateTop 1733a 2,Store_XDeallocateBottom 17355 2,Store_XGetStoreInformation 17370 1,Store_XSetHeapEnd 17388 1,Store_XResetHeapEnd 173a0 0',
    }.items()
    for n, a, k in ((x.split()[0], int(x.split()[1], 16), int(x.split()[2])) for x in t.split(','))
}
NO_RESULT = {
    'String_Dispose',
    'String_CopyCC',
    'String_CopySC',
    'String_ConcatCC',
    'String_ExtractCC',
    'Store_Initialise',
    'Store_SystemDeallocateTop',
    'Store_SystemDeallocateBottom',
    'Store_PopEnvironment',
    'Store_ForEachBlock',
    'Store_DescribeUsedChain',
    'Debug_WriteS',
    'Debug_WriteHex',
    'Debug_WriteInt',
    'Debug_Writeln',
    'Debug_Panic',
} | {
    'Store_X' + n
    for n in (
        'Deallocate',
        'DeallocateGroup',
        'SetStoreTag',
        'ReturnTag',
        'DeallocateTop',
        'DeallocateBottom',
        'GetStoreInformation',
        'SetHeapEnd',
        'ResetHeapEnd',
    )
}
HOW = {'returned': 0, 'range error': 1, 'signal': 2, 'stop': 3}
PATTERN = bytes((i * 167 + (i >> 8) * 13) & 255 for i in range(SIZE))


class Over(Exception):
    pass


class Rig:
    def __init__(s, p, part, parts):
        s.p, s.lines, s.endless, s.used, s.count, s.part, s.parts = p, [], 0, {}, 0, part, parts
        w = p.bus.write
        sb = lambda m: p.r.mods[m - 1]['sb'] + BASE
        s.sb = sb(11)
        for a, b in (
            (0x2EBC, '3200'),
            (0x30EC, '3204'),
            (0x35D9, '3214'),
            (0x1F2A, '97d034'),
            (0x1FA3, '17d034'),
            (0x20FF, 'd7d534'),
        ):
            w(BASE + a, bytes.fromhex(b))
        w(
            BASE + 0x2C50, bytes.fromhex('57a8c000500454ca08008f08570dc00050043204')
        )  # MOVD @OUT_AT,R1; MOVB 8(SP),0(R1); ADDQD 1,R1; MOVD R1,@OUT_AT; RXP 4
        w(
            CALLBACK, bytes.fromhex('57a8c000500457ca080057ca0c04674808570dc0005004320c')
        )  # the same for two words, and RXP 12
        w(MODS + 16 * 60, struct.pack('<4I', 0, 0, CALLBACK, 0))
        p.call(13, 0x30DB)

    def record(s, n, args, how, r, extra, text):
        s.lines.append((n, args, how, r, extra, zlib.crc32(s.mem) if s.mem else 0, text))
        s.used[n] = s.used.get(n, 0) + 1

    def mine(s):
        s.count += 1
        return s.count % s.parts == s.part

    def begin(s):
        s.p.bus.write(MEM, PATTERN)
        s.mem = PATTERN
        s.record('START', (), 0, 0, 0, b'')
        s.stack(0x66000)

    def stack(s, v):
        s.p.bus.write(s.sb + STACK_VAR, struct.pack('<I', v))
        s.record('STACK', (v,), 0, 0, 0, b'')

    def poke(s, a, b):
        s.p.bus.write(a, b)
        s.mem = s.mem[: a - MEM] + b + s.mem[a - MEM + len(b) :]
        s.record('POKE', (a,), 0, 0, 0, b)

    def __call__(s, n, *args):
        m, a, k = P[n]
        assert len(args) == k, n
        real = (MODS + 16 * 60, VAR) if n == 'Store_ForEachBlock' else args
        s.p.bus.write(OUT_AT, struct.pack('<I', OUT))
        how, r = s.p.call(m, a, *real)
        if how == 'endless':
            s.endless += 1
            raise Over
        (end,) = struct.unpack('<I', bytes(s.p.bus.read(OUT_AT, 4)))
        text = bytes(s.p.bus.read(OUT, end - OUT)) if end > OUT else b''
        s.mem = bytes(s.p.bus.read(MEM, SIZE))
        extra = 0
        if how == 'signal':
            r, extra = struct.unpack('<2I', bytes(s.p.bus.read(s.p.regs['SP'] + 8, 8)))
        elif how != 'returned' or n in NO_RESULT:
            r = 0
        if how == 'returned':
            (extra,) = struct.unpack('<I', bytes(s.p.bus.read(s.sb + HEAP_END, 4)))
        s.record(n, [x & 0xFFFFFFFF for x in args], HOW[how], r, extra, text)
        if how == 'stop':
            raise Over
        return None if how != 'returned' or r & 0x80000000 and n not in ('String_LengthC',) else r

    def word(s, a):
        return struct.unpack_from('<I', s.mem, a - MEM)[0]


def start(g):
    g.begin()
    g('Store_Initialise', MEM, HEAP, HEAP, TOP)
    # Initialise leaves the highest system tag alone, so take it back to 0. No session then depends on an earlier one
    while n := struct.unpack('<I', bytes(g.p.bus.read(g.sb + 48, 4)))[0]:
        g('Store_ReturnSystemTag', n)


def looks(g):
    g('Store_GetStoreInformation', INFO)
    g('Store_DescribeUsedChain')
    g('Store_ForEachBlock')


def by_hand(g):
    def session(f):
        if not g.mine():
            return
        start(g)
        try:
            f()
            looks(g)
        except Over:
            pass

    def alloc(n, name='Store_Allocate'):
        g(name, VAR, n)
        return g.word(VAR)

    def splits():
        for trim in (4, 8, 12, 16, 20, 24, 60, 64, 0, -4, 2):
            for end in ('Top', 'Bottom'):
                for kind in ('used', 'free', 'last'):

                    def f(kind=kind, end=end, trim=trim):
                        z = alloc(40)
                        a = alloc(64)
                        b = alloc(40) if kind != 'last' else 0
                        if kind == 'free':
                            alloc(4)
                            g('Store_Deallocate', b)
                        if end == 'Bottom' and kind == 'free':
                            g('Store_Deallocate', z)
                        g('Store_Deallocate' + end, a, a + (64 - trim if end == 'Top' else trim))
                        looks(g)
                        alloc(24)
                        alloc(200)
                        looks(g)

                    session(f)

    splits()

    def fault():  # DeallocateTop with a free block further down: see store.c
        a = alloc(40)
        b = alloc(40)
        c = alloc(40)
        g('Store_Deallocate', a)
        g('Store_DeallocateTop', c, c + 32)
        looks(g)
        g('Store_Deallocate', b)
        x = alloc(80)
        g('Store_Deallocate', c)
        looks(g)

    session(fault)

    def limits():
        for n in (0, 1, 3, 4, 5, 0x3000, 0x7FFFFFFF, -1, -4, -100, -0x7FFFFFFF, -0x80000000):
            alloc(n)
            g('Store_GetStoreInformation', INFO)

    session(limits)

    def end_set():
        for e in (HEAP + 100, HEAP + 0x400, TOP):
            g('Store_SetHeapEnd', e)
            alloc(80)
            alloc(900)
            alloc(-900)
        g('Store_ResetHeapEnd')
        g.stack(HEAP + 0x2000 + 0x600)
        alloc(400)
        alloc(400)
        alloc(-4000)
        g('Store_GetStoreInformation', INFO)

    session(end_set)

    def map_full():
        for i in range(66):
            g('Store_SystemAllocateModule', VAR)
        looks(g)
        g('Store_SystemDeallocate', MEM + 16 * 40)
        g('Store_SystemDeallocate', MEM + 16 * 3)
        g('Store_GetStoreInformation', INFO)
        for i in range(3):
            g('Store_SystemAllocateModule', VAR)
        g('Store_Deallocate', MEM + 16 * 5)

    session(map_full)
    for bad in (MEM, MEM + 16 * 2, MEM + 8, HEAP, HEAP + 8, HEAP + 12, 0x100, 0x63000):
        session(lambda: g('Store_SystemDeallocate', bad))
        session(lambda: g('Store_Deallocate', bad))
    session(lambda: g('Store_PopEnvironment'))
    session(lambda: g('Debug_Panic', BUF, 5))
    for n, t in (
        ('Store_SystemDeallocateTop', 0),
        ('Store_SystemDeallocateBottom', 40),
        ('Store_SystemDeallocateBottom', 0),
        ('Store_SystemDeallocateTop', 33),
        ('Store_SystemDeallocateBottom', 35),
    ):

        def f():
            alloc(20)
            a = alloc(40, 'Store_SystemAllocate')
            g(n, a, a + t)

        session(f)
    session(lambda: g('Store_DeallocateBottom', HEAP + 8, HEAP + 16))

    def broken(at, v):
        def f():
            a = alloc(40)
            alloc(40)
            b = alloc(40)
            alloc(8)
            g('Store_Deallocate', a)
            g('Store_Deallocate', b)
            g.poke(a - 8 + at, struct.pack('<I', v))
            g('Store_DescribeUsedChain')
            alloc(60)

        session(f)

    broken(0, HEAP)
    broken(4, HEAP + 17)
    broken(4, HEAP + 0x200)
    for a in (
        (MEM, HEAP, HEAP, HEAP),
        (HEAP, HEAP, HEAP, TOP),
        (MEM, HEAP + 16, HEAP, TOP),
        (MEM + 1, MEM + 17, HEAP, TOP),
        (MEM + 1, MEM + 33, HEAP + 1, TOP + 3),
        (MEM, HEAP, HEAP, HEAP + 8),
        (MEM, HEAP, HEAP, HEAP + 40),
    ):
        if not g.mine():
            continue
        g.begin()
        try:
            g('Store_Initialise', *a)
            looks(g)
        except Over:
            pass
    if (
        g.mine()
    ):  # a longer module table: the search for a free entry passes over 32 that are in use
        g.begin()
        g('Store_Initialise', MEM, HEAP + 0x200, HEAP + 0x200, TOP)
        for _ in range(66):
            g('Store_SystemAllocateModule', VAR)
        for entry in (3, 64):
            g('Store_SystemDeallocate', MEM + 16 * entry)
        for _ in range(3):
            g('Store_SystemAllocateModule', VAR)
        looks(g)
    if g.mine():
        g.begin()
        g.stack(HEAP + 0x2000)
        try:
            g('Store_Initialise', MEM, HEAP, HEAP, TOP)
        except Over:
            pass
    if not g.mine():
        return
    start(g)
    for t in (
        b'plain',
        b'*N*S*c*r*t*P*"*\'',
        b'*x41*X4*Xg1*X1g*Xff*X',
        b'*X4',
        b'*',
        b'**',
        b'*q*Q',
        b'a*nb',
        b'',
        b'ab\0cd',
    ):
        g.poke(BUF, t + b'\0')
        g('Debug_WriteS', BUF, len(t))
        g('Debug_WriteS', BUF, len(t) + 1)
    for v in (0, 9, 10, 15, 16, 255, 4096, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF):
        for w in (0, 1, 2, 6, 12):
            g('Debug_WriteHex', v, w)
            g('Debug_WriteInt', v, w)
    g('Debug_Writeln')


def strings(g, rnd):
    start(g)
    made = []
    A, B, C, D = BUF, BUF + 0x100, BUF + 0x200, BUF + 0x300

    def text():
        return bytes(
            rnd.choice(b'aAbBzZ@[`{ \xe1\xc1') for _ in range(rnd.choice((0, 1, 2, 3, 5, 9, 17)))
        )

    def put(a, t):
        n = rnd.choice((len(t), len(t) + 1, len(t) + 4)) or 1
        g.poke(a, (t + b'\0').ljust(24, b'x'))
        return n

    def keep(a):
        if a and MEM <= a < TOP:
            made.append(a)

    try:
        for _ in range(28):
            t = text()
            u = rnd.choice((t, t.swapcase(), t + b'a', t[:-1], text()))
            an = put(A, t)
            bn = put(B, u)
            k = rnd.randrange(12)
            x = rnd.randrange(2)
            if k == 0:
                g('String_CopyCC', A, an, C, rnd.choice((1, 4, 24)))
                g('String_LengthC', A, an)
                g('String_LengthS', B)
            elif k == 1:
                keep(g('String_CopyCS', A, an))
                keep(g('String_CopySS', B))
                keep(g('String_New', rnd.randrange(9)))
            elif k == 2:
                g('String_CopySC', A, C, rnd.choice((1, 4, 24)))
            elif k == 3:
                keep(g('String_ConcatSS', A, B))
                keep(g('String_ConcatCS', A, an, B))
                keep(g('String_ConcatSC', A, B, bn))
            elif k == 4:
                g('String_ConcatCC', A, an, B, bn, C, rnd.choice((6, 40)))
            elif k == 5:
                g('String_ConcatCC', A, an, B, bn, A, rnd.choice((6, 40)))
            elif k == 6:
                g('String_ConcatCC', A, an, B, bn, B, rnd.choice((6, 40)))
            elif k == 7:
                g('String_EqualCC', A, an, B, bn)
                g('String_EqualSS', A, B)
                g('String_EqualCS', A, an, B)
                g('String_EqualNoCaseCC', A, an, B, bn)
            elif k == 8:
                g('String_CompareCC', A, an, B, bn, x)
                g('String_CompareSS', A, B, x)
                g('String_CompareCS', A, an, B, x)
            elif k == 9:
                for f, more in (('String_FindC', (an,)), ('String_FindS', ())):
                    g.poke(VAR, struct.pack('<I', rnd.randrange(6)))
                    g(f, A, *more, rnd.choice(b'aAbz'), VAR)
            elif k == 10:
                g(
                    'String_ExtractCC',
                    A,
                    an,
                    rnd.randrange(6),
                    rnd.randrange(9),
                    C,
                    rnd.choice((1, 3, 12)),
                )
                keep(g('String_ExtractSS', B, rnd.randrange(6), rnd.randrange(9)))
            elif made:
                g.poke(D, struct.pack('<I', made.pop(rnd.randrange(len(made)))))
                g('String_Dispose', D)
                g('String_Dispose', D)
        looks(g)
    except Over:
        pass


def heap(g, rnd):
    start(g)
    live = []
    depth = 0
    big = rnd.choice((60, 300, 1500))

    def top_fault(a, split):  # would the fault in DeallocateTop act?
        n = g.word(a - 8)
        return not n & 0x80000000 and MEM <= n < TOP and n <= split + 20 and not g.word(n + 4) & 1

    try:
        for _ in range(60):
            k = rnd.randrange(22)
            x = rnd.random() < 0.2
            n = rnd.choice((1, 4, 12, 20, rnd.randrange(1, big), rnd.randrange(1, big)))
            tag = rnd.randrange(5)
            if k < 7:
                f, a = [
                    ('Store_Allocate', (VAR, rnd.choice((n, n, -n, -5000)))),
                    ('Store_AllocateWithTag', (VAR, n, tag)),
                    ('Store_SystemAllocate', (VAR, n)),
                    ('Store_SystemAllocateWithTag', (VAR, n, tag)),
                    ('Store_SystemAllocateHere', (VAR, n)),
                    ('Store_Allocate', (VAR, n)),
                    ('Store_SystemAllocateModule', (VAR,)),
                ][k]
                if x and k < 2:
                    f = f.replace('_', '_X')
                    a = a[1:]
                    r = g(f, *a)
                    at = r
                else:
                    r = g(f, *a)
                    at = g.word(VAR)
                if r:
                    live.append(
                        (at, 'System' in f, r if not (x and k < 2) else (g.word(at - 8) - at))
                    )
            elif k < 12 and live:
                a, sy, _ = live.pop(rnd.randrange(len(live)))
                w = rnd.random() < 0.04
                g(
                    'Store_SystemDeallocate'
                    if sy != w
                    else 'Store_XDeallocate'
                    if x
                    else 'Store_Deallocate',
                    a,
                )
            elif k < 16 and live:
                i = rnd.randrange(len(live))
                a, sy, size = live[i]
                if a < HEAP:
                    continue
                off = rnd.choice(
                    (
                        4,
                        8,
                        12,
                        16,
                        20,
                        24,
                        size - 4,
                        size - 8,
                        size - 12,
                        size - 16,
                        size - 24,
                        rnd.randrange(0, size + 1) // 4 * 4,
                        rnd.randrange(0, size + 5),
                    )
                )
                if not 0 < off < size or sy and off < 8:
                    continue
                if k < 14:
                    split = a + off
                    if top_fault(a, split + 3 & ~3 if sy else split):
                        continue
                    g(
                        'Store_SystemDeallocateTop'
                        if sy
                        else 'Store_XDeallocateTop'
                        if x
                        else 'Store_DeallocateTop',
                        a,
                        split,
                    )
                    live[i] = (a, sy, (g.word(a - 8) - a))
                else:
                    r = g(
                        'Store_SystemDeallocateBottom'
                        if sy
                        else 'Store_XDeallocateBottom'
                        if x
                        else 'Store_DeallocateBottom',
                        a,
                        a + off,
                    )
                    live.pop(i)
                    b = a + off & ~3
                    if (off & 3) == 0 or sy:
                        live.append((b, sy, g.word(b - 8) - b))
            elif k == 16:
                g(
                    'Store_XGetNewTag'
                    if x
                    else rnd.choice(('Store_GetNewTag', 'Store_GetNewTag', 'Store_GetNewSystemTag'))
                )
                g('Store_XSetStoreTag' if x else 'Store_SetStoreTag', tag)
            elif k == 17:
                g('Store_PushEnvironment')
                depth += 1
            elif k in (18, 19):
                f = rnd.choice(
                    ('Store_XDeallocateGroup', 'Store_XReturnTag')
                    if x
                    else (
                        'Store_DeallocateGroup',
                        'Store_ReturnTag',
                        'Store_ReturnSystemTag',
                        'Store_PopEnvironment',
                    )
                )
                if f == 'Store_PopEnvironment':
                    if not depth:
                        continue
                    depth -= 1
                g(f, *(() if f.endswith('Environment') else (tag,)))
                live = [(a, s, z) for a, s, z in live if a < HEAP or chain(g).get(a, (0, 0))[1]]
            elif k == 20:
                g.stack(rnd.choice((0x66000, 0x66000, TOP + 0x1000, HEAP + 0x2800)))
                g('Store_X' * x + 'Store_' * (not x) + 'GetStoreInformation', INFO)
            else:
                looks(g)
                if x:
                    g('Store_XSetHeapEnd', TOP - 512)
                    g('Store_XResetHeapEnd')
        looks(g)
    except Over:
        pass


def chain(g):
    d, b = {}, HEAP
    while MEM <= b < MEM + SIZE and b + 8 not in d:
        d[b + 8] = (g.word(b), g.word(b + 4) & 1)
        b = g.word(b)
    return d


def one_part(image, part, parts):
    with acorn(
        image, {0x145: 'range error', 0x18F2D: 'range error', 0xB1D4: 'signal', 0x18F26: 'stop'}
    ) as p:
        p.limit = 5
        g = Rig(p, part, parts)
        by_hand(g)
        for i in range(24):
            if g.mine():
                strings(g, random.Random(900 + i))
        for i in range(45):
            if g.mine():
                heap(g, random.Random(i))
        start(g)
    return g.lines, g.endless


def main():
    t = time.time()
    names = ['START', 'STACK', 'POKE', *P]
    parts = int(sys.argv[3]) if len(sys.argv) > 3 else 6
    if len(sys.argv) > 4:
        pickle.dump(
            one_part(sys.argv[1], int(sys.argv[4]), parts),
            open(f'{sys.argv[2]}.{sys.argv[4]}', 'wb'),
        )
        return
    runs = [
        subprocess.Popen([sys.executable, __file__, sys.argv[1], sys.argv[2], str(parts), str(i)])
        for i in range(parts)
    ]
    if any([r.wait() for r in runs]):
        sys.exit('a part failed')
    lines, endless = [], 0
    for i in range(parts):
        q = pathlib.Path(f'{sys.argv[2]}.{i}')
        l, e = pickle.loads(q.read_bytes())
        q.unlink()
        lines += l
        endless += e
    with open(sys.argv[2], 'w', newline='\n') as f:
        f.write(
            "/* Written by calls_original.py from what Acorn's own code did */\nstatic const struct call calls[] = {\n"
        )
        for n, a, how, r, e, crc, text in lines:
            f.write(
                f"{{P_{n}, {{{','.join(f'0x{x:x}u' for x in a) or 0}}}, {how}, 0x{r:x}u, 0x{e:x}u, 0x{crc:x}u, {c_string(text)}, {len(text)}}},\n"
            )
        f.write('};\n')
    pathlib.Path(sys.argv[2]).with_name('calls_names.h').write_text(
        "/* Written by calls_original.py */\nenum {\n"
        + ''.join(f'    P_{n},\n' for n in [*names, 'END'])
        + '};\n',
        newline='\n',
    )
    used = {l[0] for l in lines}
    print(
        len(lines),
        'calls in',
        sum(l[0] == 'START' for l in lines),
        'sessions,',
        round(time.time() - t, 1),
        's;',
        endless,
        'endless;',
        {k: sum(l[2] == v for l in lines) for k, v in HOW.items()},
        '; not used:',
        [n for n in P if n not in used],
    )


if __name__ == '__main__':
    main()
