"""Run Acorn's own Error and GlobalString (Panos 1.40) in Beebium, and save what each call does.

usage: error_original.py PanData PError error_vectors.h [PARTS]
It also writes error_names.h beside it, and error_file.h, which is the file as C.
PError is the file !PError from the Panos 1.40 disc. See acorn.py and calls_original.py.

ErrorRig is also the base of the one in io_original.py, as IO uses both modules.

Replaced in the 32016, besides what calls_original.py replaces. calls_system.c does the same for the C:
  File.GetFileInformation, File.LoadFile, and Pandora's OS_ERROR, and OS_WORD for the clock
"""

import pathlib
import pickle
import random
import struct
import subprocess
import sys
import time
import zlib

import calls_original
from acorn import BASE, acorn
from calls_original import BUF, HEAP, HOW, MEM, OUT, OUT_AT, SIZE, TOP, VAR, Over, Rig
from make_c import s as c_string

NIL = 0x80000000
FILE_NOT_FOUND = 0xF0F0FE03
OS_ERROR, OS_ERROR_AT, OS_WORD = 31, 0x417, 7


def table(text):
    """name: module, address, arguments"""
    rows = (x.split() for x in text.split(','))
    return {n: (int(m), int(a, 16), int(k)) for n, m, a, k in rows}


ERROR = table("""Error_Initialise 4 b3f 0,Error_LoadTexts 4 385 0,Error_WithText 4 3d0 4,Error_FromBBC 4 4f9 1,
    Error_FromBBCWithText 4 4db 3,Error_SetErrorInformation 4 a5e 3,Error_GetErrorInformation 4 65e 4,
    Error_ClearErrorInformationCache 4 b34 0,Error_GetErrorMessage 4 854 10,Error_XGetErrorInformation 4 6a2 3,
    Error_XGetErrorMessage 4 a24 9,Error_BufferError 4 4b9 1,
    GlobalString_Initialise 25 a758 1,GlobalString_GetGlobalString 25 ac4a 5,GlobalString_SetGlobalString 25 acd1 4,
    GlobalString_DeleteGlobalString 25 ad1d 2,GlobalString_GetGlobalStringName 25 adcf 4,
    GlobalString_XGetGlobalString 25 ae44 4,GlobalString_XSetGlobalString 25 ae86 4,
    GlobalString_XDeleteGlobalString 25 ae6b 2,GlobalString_XGetGlobalStringName 25 aea7 4""")
ERROR_NO_RESULT = {
    'Error_Initialise',
    'Error_LoadTexts',
    'Error_ClearErrorInformationCache',
    'GlobalString_Initialise',
    'GlobalString_XSetGlobalString',
    'GlobalString_XDeleteGlobalString',
    'GlobalString_XGetGlobalStringName',
}
SETTINGS = ['CLOCK', 'LAST_ERROR', 'FILE']  # what the machine and other modules will answer
FILES = [b'!PError', b'$.!PError']
MISSING, THERE, UNREADABLE = range(3)


class ErrorRig(Rig):
    """Adds the calls of Error and GlobalString to Rig, and answers for what they use."""

    procedures = ERROR
    no_result = ERROR_NO_RESULT

    def __init__(s, p, part, parts):
        super().__init__(p, part, parts)
        for a in (0x4D4C, 0x4CA1):
            p.bus.write(BASE + a, bytes((0xA2, 0x32, 16)))  # NOP; RXP
        s.error = p.r.mods[3]['sb'] + BASE
        p.hooks |= {
            'last error': s.last_error,
            'information': s.file_information,
            'load': s.load_file,
            'read clock': s.read_clock,
            'set clock': s.set_clock,
        }

    # ---- What the hooks need ----

    def read(s, a, n):
        return bytes(s.p.bus.read(a, n))

    def words(s, a, n):
        return struct.unpack(f'<{n}I', s.read(a, 4 * n))

    def put_words(s, a, *v):
        s.p.bus.write(a, struct.pack(f'<{len(v)}I', *v))

    def text(s, a, n):
        return s.read(a, min(n, 400)).split(b'\0')[0]

    def note(s, b):
        (at,) = s.words(OUT_AT, 1)
        s.p.bus.write(at, b)
        s.put_words(OUT_AT, at + len(b))

    def arguments(s, n):
        return s.words(s.p.regs['SP'] + 8, n)

    def leave(s, result):
        s.p.c.cpu.update(R0=result & 0xFFFFFFFF, PC=s.p.regs['PC'] + 1)

    # ---- The hooks ----

    def last_error(s, p):
        g = p.regs
        assert g['R0'] == OS_ERROR, g
        text = s.settings['LAST_ERROR']
        p.bus.write(g['R1'], text[: g['R2']])
        p.c.cpu.update(R2=min(len(text), g['R2']), PC=g['PC'] + 2, PSR=g['PSR'] & ~0x20)

    def os_word(s, p, number):
        g = p.regs
        assert (g['R0'], g['R1']) == (OS_WORD, number), g
        p.c.cpu.update(PC=g['PC'] + 2, PSR=g['PSR'] & ~0x20)
        return g['R2']

    def read_clock(s, p):
        p.bus.write(s.os_word(p, 1), struct.pack('<2I', *s.now)[:5])

    def set_clock(s, p):
        s.note(b'C' + s.read(s.os_word(p, 2), 5))

    def file(s, name, count):
        name = s.read(name, count)
        s.note(name + b'|')
        return s.files[FILES.index(name)]

    def file_information(s, _):
        information, _, name, count = s.arguments(4)
        how, content = s.file(name, count)
        if how == MISSING:
            return s.leave(FILE_NOT_FOUND)
        s.put_words(information + 8, len(content))
        s.leave(1)

    def load_file(s, _):
        name, count, length, address = s.arguments(4)
        how, content = s.file(name, count)
        assert length == len(content)
        if how == UNREADABLE:
            return s.leave(FILE_NOT_FOUND)
        s.p.bus.write(address, content)
        s.leave(0)

    # ---- Calls ----

    def begin(s):
        s.settings = dict.fromkeys(SETTINGS, b'')
        s.now = (0, 0)
        s.files = [(MISSING, b'')] * 2
        s.put_words(s.error + 16, 0, 0)  # no texts, as when Panos is loaded
        super().begin()

    def set(s, name, value):
        s.settings[name] = value
        s.record(name, (), 0, 0, 0, value)

    def set_now(s, stamp):
        s.now = stamp & 0xFFFFFFFF, stamp >> 32
        s.record('CLOCK', s.now, 0, 0, 0, b'')

    def set_file(s, index, how, content=b''):
        s.files[index] = how, content
        s.record('FILE', (index, how), 0, 0, 0, content)

    def crc(s):
        return zlib.crc32(s.mem)

    def record(s, n, args, how, r, extra, text):
        super().record(n, args, how, r, extra, text)
        *rest, _, t = s.lines[-1]
        s.lines[-1] = (*rest, s.crc(), t)

    def real_arguments(s, n, args):
        return args

    def __call__(s, n, *args):
        if n not in s.procedures:
            return super().__call__(n, *args)
        m, a, k = s.procedures[n]
        assert len(args) == k, n
        s.put_words(OUT_AT, OUT)
        how, r = s.p.call(m, a, *s.real_arguments(n, args))
        if how not in HOW:
            sys.exit(f'{n} {args}: {how}')
        (end,) = s.words(OUT_AT, 1)
        text = s.read(OUT, end - OUT) if end > OUT else b''
        extra = 0
        if how == 'signal':
            r, extra = s.arguments(2)
        elif how == 'returned':
            (extra,) = s.words(s.sb + calls_original.HEAP_END, 1)
        elif how == 'ended':
            (r,) = s.arguments(1)
        if how not in ('signal', 'ended') and (how != 'returned' or n in s.no_result):
            r = 0
        s.tidy(n, args, r)
        if how == 'returned' and not r & NIL:
            s.clear_unset(n, args, text)
        s.mem = s.clear_free_blocks(s.read(MEM, SIZE))
        s.record(n, [x & 0xFFFFFFFF for x in args], HOW[how], r, extra, text)
        if how == 'stop':
            raise Over
        return r

    def clear_unset(s, n, args, text):
        pass

    def tidy(s, n, args, r):
        pass

    def clear_free_blocks(s, mem):
        """Returns the memory as it is then. calls_memory.c says why this is done."""
        mem, block = bytearray(mem), HEAP
        while block != NIL:
            following, info = struct.unpack_from('<2I', mem, block - MEM)
            start, end = block + 8 - MEM, (TOP if following == NIL else following) - MEM
            if not info & 1 and any(mem[start:end]):
                mem[start:end] = bytes(end - start)
                s.p.bus.write(start + MEM, bytes(end - start))
            block = following
        return bytes(mem)


def string(g, text, at=BUF, extra=1):
    """Puts a string in memory, and returns its address and count."""
    b = text if isinstance(text, bytes) else text.encode('latin1')
    g.poke(at, b + b'\0')
    return at, len(b) + extra


def set_global(g, name, value):
    return g('GlobalString_SetGlobalString', *string(g, name), *string(g, value, BUF + 0x200))


# ---- Error ----

A, B, C, LENGTHS = BUF + 0x300, BUF + 0x340, BUF + 0x380, VAR


def message(g, error, counts=(20, 20, 100)):
    """Everything about an error."""
    a, b, c = zip((A, B, C), counts)
    g('Error_GetErrorMessage', *a, LENGTHS, *b, LENGTHS + 4, *c, LENGTHS + 8, error)
    g('Error_XGetErrorMessage', *a, *b, LENGTHS + 4, *c, LENGTHS + 8, error)
    g('Error_GetErrorInformation', *c, LENGTHS, error)
    g('Error_XGetErrorInformation', *c, error)


def start(g, texts=None, size=512):
    calls_original.start(g)
    g('Error_Initialise')
    if texts is not None:
        g.set_file(0, THERE, texts)
        g('Error_LoadTexts')
    if size:
        g('GlobalString_Initialise', size)


def session(g, f, *arguments, **options):
    if g.mine():
        try:
            start(g, **options)
            f(*arguments)
        except Over:
            pass


def error_number(facility, code, interface=None):
    interface = facility if interface is None else interface
    return 0xF0000E00 + code | facility << 12 | interface << 20


def error_sessions(g, content):
    def every_text(numbers):
        for n in numbers:
            message(g, g('Error_WithText', n >> 8, n & 255, *string(g, 'a file')))

    numbers = [int(l[:4], 16) for l in content.split(b'\n') if l and l[:1] != b'~']
    numbers += [0x0099, 0x0305, 0x0E1C, 0x0C11, 0x05FF]
    for i in range(0, len(numbers), 30):
        session(g, every_text, numbers[i : i + 30], texts=content)

    def facilities():
        for f in range(256):
            if f < 26 or f > 250 or f % 32 == 0:
                message(g, error_number(f, 0x1FF))
                message(g, error_number(16, 1, f))
                g('Error_BufferError', f)

    session(g, facilities, texts=content)

    def odd_numbers():
        for e in (
            0,
            1,
            0x7FFFFFFF,
            0x80000000,
            0xFFFFFFFF,
            *(0x80000000 + (i << 28) for i in range(8)),
        ):
            message(g, e)
            message(g, e & ~0xFF1FF | 0x3103)

    session(g, odd_numbers, texts=content)

    pieces = b"0301One %.\n0302%% and %\n0303\n0304None\n0C01Never\n0d05Key %\n03fF<%>\n0301Twice"

    def information():
        texts = ('plain', 'two%parts', '%', '%%', 'a%', '%b', 'x' * 90, 'x%y%z%w', '', '50%off')
        for t in texts:
            for f, c in (
                (3, 1),
                (3, 2),
                (3, 3),
                (3, 4),
                (3, 0xFF),
                (3, 0x101),
                (14, 5),
                (13, 5),
                (12, 9),
            ):
                message(g, g('Error_WithText', f, c, *string(g, t)))
        for extra in (0, 1, 2, 20):
            message(
                g, g('Error_SetErrorInformation', 0xF0303E01, *string(g, 'cut off', extra=extra))
            )
            message(
                g, g('Error_SetErrorInformation', 0x70303E01, *string(g, 'positive', extra=extra))
            )

    session(g, information, texts=pieces)

    def small_arrays():
        e = g('Error_WithText', 3, 1, *string(g, 'twelve chars'))
        other = error_number(9, 0x1AB)
        for x in (e, other):
            for n in (1, 2, 3, 6, 7, 8, 11, 12, 13, 16, 17, 18, 19):
                message(g, x, (n, n, n))
        message(g, e, (0, 0, 20))

    session(g, small_arrays, texts=pieces)

    def replaced():
        made = [g('Error_WithText', 3, i % 3, *string(g, f'text {i}')) for i in range(12)]
        for e in made:
            message(g, e)
            message(g, e & ~0x0FF00000 | 0x01200000)  # another interface
        g('Error_ClearErrorInformationCache')
        for e in made[-5:]:
            message(g, e)
        message(g, g('Error_WithText', 3, 2, *string(g, 'again')))
        g('Error_ClearErrorInformationCache')

    session(g, replaced, texts=pieces)

    def bbc():
        for n in (0, 1, 13, 80, 96, 97, 98, 99, 100):
            g.set('LAST_ERROR', b'm' * n)
            message(g, g('Error_FromBBC', 0x1D6))
            for t in ('', 'x', 'some more', 'y' * 40, 'z%'):
                message(g, g('Error_FromBBCWithText', 0x3D6, *string(g, t)))

    session(g, bbc, texts=pieces)

    def full(left):
        g('Store_SetHeapEnd', g.words(g.sb + calls_original.HEAP_END, 1)[0] + left)
        made = [g('Error_WithText', 3, 1, *string(g, 'n' * n)) for n in (30, 60, 10, 90, 5, 40, 1)]
        for e in made:
            message(g, e)

    for left in (0, 20, 60, 120, 200, 300):
        session(g, full, left, texts=pieces)

    def no_texts():
        message(g, g('Error_WithText', 3, 1, *string(g, 'a')))
        message(g, g('Error_WithText', 12, 1, *string(g, 'a')))

    session(g, no_texts)


def file_sessions(g, content):
    line = b'0301' + b'x' * 300
    good = [b'', b'\n', b'~', b'~\n', b'0301', b'0301\n', b'0301a', b'\n\n0301a\n\nzz\n0302b', content[:17],
            b'0301' + b'x' * 255, b'0301' + b'x' * 255 + b'\n0302b\n', b'0aBcMixed\nFfFfcapitals\n']  # fmt: skip
    good += [
        b'0301abcd\n' + b'~' * (saving - 3) + b'\n' for saving in range(14, 24)
    ]  # what packing saves
    bad = [
        b'0',
        b'03',
        b'030',
        b'03g1x\n',
        b'030\n1x',
        b'0301a\n1\n',
        line[:260],
        line,
        b'030G',
        b'a line',
    ]

    def load(files, look=True):
        for i, f in enumerate(files):
            g.set_file(i, *f)
        g('Error_LoadTexts')
        for e in (0xF0303E01, 0xF0303E02, 0xF0A0AEBC, 0xF0000E00) if look else ():
            message(g, e)
        calls_original.looks(g)

    for c in good + bad:
        session(g, load, [(THERE, c)], size=0)
    ok = (THERE, b'0301from a file\n')
    for files in (
        [(MISSING, b''), ok],
        [(UNREADABLE, b'0301first\n'), ok],
        [(UNREADABLE, b'0301first\n'), (UNREADABLE, b'0301second\n')],
        [(THERE, b'~' * 0x2900), ok],  # there isn't store for it
        [(MISSING, b''), (MISSING, b'')],
    ):
        session(g, load, files, size=0)


# ---- GlobalString ----

NAMES = """a A abc ABC Abd x$y Context$ context$x CONTEXT$X Context$xy Context File$ File$- file$dfs:- File$dfs:-x File$dfs:x
    FILE$DFS:-X File$dfs Program$a Alias$cp alias$CP CLI$Path CLI$Commands Link$Lib Link$Library link$libX Link$ SYS$Time
    sys$date Sys$Version SYS$ SYS$other SYS SYSX""".split() + ['', '@[`{', '\x80', '\x80x', '\x81:', '\x86ary', 'a b', 'x\xe1\xc1']  # fmt: skip


def names_of_all(g, most=40):
    for i in range(most):
        if g('GlobalString_GetGlobalStringName', BUF, 60, VAR, i) & NIL:
            return


def get(g, name, count=60, x=''):
    if x:
        g('GlobalString_XGetGlobalString', BUF + 0x200, count, *string(g, name))
    else:
        g('GlobalString_GetGlobalString', BUF + 0x200, count, VAR, *string(g, name))


def global_sessions(g):
    def every_name():
        for i, n in enumerate(NAMES):
            get(g, n)
            set_global(g, n, f'value {i}')
            get(g, n)
        names_of_all(g)
        for n in NAMES:
            get(g, n)
        for n in NAMES[::2]:
            g('GlobalString_DeleteGlobalString', *string(g, n))
            get(g, n)
            g('GlobalString_DeleteGlobalString', *string(g, n))
        names_of_all(g)

    session(g, every_name, size=1024)

    def signals():
        for n in ('a', 'Context$b', 'SYS$Time'):
            get(g, n, x='X')
            g('GlobalString_XSetGlobalString', *string(g, n), *string(g, 'v', BUF + 0x200))
            get(g, n, x='X')
            for i in (0, 1, 2, 3, 9):
                g('GlobalString_XGetGlobalStringName', BUF, 40, VAR, i)
            g('GlobalString_XDeleteGlobalString', *string(g, n))
        for n in (0, 1, 7, 8, 12):
            get(g, 'SYS$Time', n, x='X')

    session(g, signals)

    def special():
        for t in (0, 0x3F2A8B4C11, 0xFFFFFFFFFF):  # not set, 8 April 1986, and too late
            g.set_now(t)
            for n in ('SYS$Time', 'sys$DATE', 'SYS$Version'):
                for count in (0, 1, 3, 4, 7, 8, 9, 31, 32, 33):
                    get(g, n, count)

    session(g, special)

    def small_arrays():
        set_global(g, 'Context$abc', 'twelve chars')
        set_global(g, 'File$dfs:-', '')
        set_global(g, 'n', '1\0hidden')
        for count in range(1, 16):
            for n in ('Context$abc', 'File$dfs:-', 'n'):
                get(g, n, count)
            for i in range(8):
                g('GlobalString_GetGlobalStringName', BUF + 0x200, count, VAR, i)

    session(g, small_arrays)

    def lengths():
        for n in (254, 255, 256):
            set_global(g, 'v', 'x' * n)
            get(g, 'v', 300)
            set_global(g, 'N' * n, 'v')
            get(g, 'n' * n)
            set_global(g, 'Context$' + 'N' * n, 'v')
            get(g, 'Context$' + 'n' * n)
        for extra in (0, 1, 2, 9):
            g('GlobalString_SetGlobalString', *string(g, 'abc', extra=extra),
              *string(g, 'def', BUF + 0x200, extra=extra))  # fmt: skip
        names_of_all(g)

    session(g, lengths, size=1800)

    def fill():
        for i in range(12):
            set_global(g, f'n{i}', 'v' * i)
        set_global(g, 'n1', 'a much longer value')  # the old one goes, and this doesn't fit
        get(g, 'n1')
        names_of_all(g)
        for i in range(12):
            set_global(g, f'n{i}', '')
        names_of_all(g)

    for size in (4, 5, 64, 90, 100, 101, 102):
        session(g, fill, size=size)
    session(g, lambda: g('GlobalString_Initialise', 0x4000), size=0)


def by_chance(g, rnd):
    names = rnd.sample(NAMES, 14) + [rnd.choice(NAMES) + rnd.choice('abc') for _ in range(6)]
    for _ in range(45):
        n = rnd.choice(names)
        k = rnd.randrange(8)
        if k < 3:
            set_global(g, n, 'v' * rnd.choice((0, 1, 5, 20, 60)))
        elif k < 5:
            get(g, n, rnd.choice((1, 5, 20, 60, 80)))
        elif k == 5:
            g('GlobalString_DeleteGlobalString', *string(g, n))
        elif k == 6:
            g(
                'GlobalString_GetGlobalStringName',
                BUF,
                rnd.choice((4, 9, 40)),
                VAR,
                rnd.randrange(12),
            )
        else:
            message(g, g('Error_WithText', rnd.randrange(22), rnd.randrange(6), *string(g, n)))


STOPS = {
    0x145: 'range error',
    0x18F2D: 'range error',
    0xB1D4: 'signal',
    0x18F26: 'stop',
    0x4D4C: 'information',
    0x4CA1: 'load',
    0xD6D: 'read clock',
    0xD87: 'set clock',
    OS_ERROR_AT: 'last error',
}


def start_modules(p):
    p.call(6, 0xBBB)  # its start, which fills in Convert's digits
    p.call(22, 0x6E2C)  # the strings of one character that others use, such as "-"
    p.call(27, 0xB1C0)  # the version
    p.call(7, 0x16E0)  # the days before each month


def one_part(arguments, part, parts):
    content = pathlib.Path(arguments[1]).read_bytes()
    with acorn(arguments[0], STOPS) as p:
        p.limit = 5
        g = ErrorRig(p, part, parts)
        start_modules(p)
        error_sessions(g, content)
        file_sessions(g, content)
        global_sessions(g)
        for i in range(36):
            session(g, by_chance, g, random.Random(5000 + i), size=300, texts=content[:3000])
        calls_original.start(g)
    return g.lines


# ---- Writing ----


def write_calls(path, name, script, lines):
    with open(path, 'w', newline='\n') as f:
        f.write(f"/* Written by {script} from what Acorn's own code did */\n")
        f.write(f'static const struct call {name}[] = {{\n')
        for n, a, how, r, e, crc, text in lines:
            args = ','.join(f'0x{x:x}u' for x in a) or 0
            f.write(
                f'{{P_{n}, {{{args}}}, {how}, 0x{r:x}u, 0x{e:x}u, 0x{crc:x}u, {c_string(text)}, {len(text)}}},\n'
            )
        f.write('};\n')


def write_names(path, script, first, names):
    lines = ''.join(f'    P_{n},\n' for n in names[1:])
    path.write_text(
        f'/* Written by {script} */\nenum {{\n    P_{names[0]} = {first},\n{lines}}};\n',
        newline='\n',
    )


def write_file(path, content):
    lines = '\n'.join(c_string(l + b'\n') for l in content.split(b'\n')[:-1])
    path.write_text(
        '/* Written by error_original.py: the file !PError, which is Acorn\'s */\n'
        f'static const char error_file[] = {lines};\n',
        newline='\n',
    )


def run_parts(script, one_part, number_of_arguments):
    """Divides the sessions among several emulators at once. Each saves its part in a file."""
    arguments = sys.argv[1 : 1 + number_of_arguments]
    more = sys.argv[1 + number_of_arguments :]
    parts = int(more[0]) if more else 6
    part_path = lambda i: pathlib.Path(f'{arguments[-1]}.{i}')
    if len(more) > 1:
        i = int(more[1])
        part_path(i).write_bytes(pickle.dumps(one_part(arguments, i, parts)))
        sys.exit()
    command = [sys.executable, script, *arguments, str(parts)]
    runs = [subprocess.Popen([*command, str(i)]) for i in range(parts)]
    if any([r.wait() for r in runs]):
        sys.exit('a part failed')
    lines = []
    for i in range(parts):
        lines += pickle.loads(part_path(i).read_bytes())
        part_path(i).unlink()
    return pathlib.Path(arguments[-1]), lines


def report(lines, started, procedures):
    used = {l[0] for l in lines}
    sessions = sum(l[0] == 'START' for l in lines)
    endings = {k: sum(l[2] == v for l in lines) for k, v in HOW.items()}
    print(f'{len(lines)} calls in {sessions} sessions, {time.time() - started:.1f} s; {endings}')
    print('not used:', [n for n in procedures if n not in used])


def main():
    started = time.time()
    path, lines = run_parts(__file__, one_part, 3)
    name = 'error_original.py'
    write_calls(path, 'error_calls', name, lines)
    write_names(path.with_name('error_names.h'), name, 'P_END', [*SETTINGS, *ERROR, 'ERROR_END'])
    write_file(path.with_name('error_file.h'), pathlib.Path(sys.argv[2]).read_bytes())
    report(lines, started, ERROR)


if __name__ == '__main__':
    main()
