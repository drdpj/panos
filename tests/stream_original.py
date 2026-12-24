"""Run Acorn's own streams on files (Panos 1.40) in Beebium, and save what each call does.

usage: stream_original.py PanData stream_vectors.h [PARTS]     it also writes stream_names.h beside it
See io_original.py and file_original.py. The calls are those of IO.

There is one file, in Python. Replaced in the 32016, besides what those two replace, all in Filing (module 24) or the
one after it (31). calls_open.c does the same for the C:
  the calls that read, write, find the length, flush and close (OS_GBPB, OS_ARGS and OS_FIND)
  opening the file, and finding out that it isn't a directory
"""

import random
import struct
import time

import calls_original
import error_original
import file_original
import io_original
from acorn import BASE, MODS, acorn
from calls_original import BUF, HEAP_END, INFO, VAR, Over
from error_original import NIL, start_modules, string
from file_original import NESTED_DESC, FileRig
from io_original import TEST_ERROR

OPEN = 0x4600  # calls Acorn's code that opens a stream
FILE, SIZE = 0x502, 16384
FILING_OPEN = 24, 0x9AF3
REPLACED = {  # address: its name here, and how it returns
    0x7B8E: ('kind', b'\x32\x10'),
    0x9A58: ('open file', b'\x12\x04'),
    0x985B: ('load whole', b'\x32\x10'),
    0xBF59: ('transfer', b'\x32\x0c'),
    0xBE7E: ('length', b'\x32\x0c'),
    0xBE52: ('close file', b'\x32\x04'),
}
WRITE_AT, READ_AT = 1, 3  # of OS_GBPB
OS_ARGS_LENGTH, OS_ARGS_FLUSH = 2, 0xFF
END_OF_FILE = 0xF0C0CEFE  # the BBC Micro's error, which the stream looks for


class StreamRig(FileRig):
    """Adds a driver whose files can be opened, to FileRig."""

    def __init__(s, p, part, parts):
        super().__init__(p, part, parts)
        for a, (name, code) in REPLACED.items():
            p.bus.write(BASE + a, b'\xa2' + code)
        p.bus.write(
            OPEN,
            bytes.fromhex('7fa8')
            + (0xC0000000 | NESTED_DESC).to_bytes(4, 'big')
            + bytes.fromhex('ea00'),
        )
        p.stops[OPEN + 6] = 'nested'
        p.c.debugger.add_breakpoint(OPEN + 6, stop_counterpart=True)
        s.put_words(p.r.mods[23]['sb'] + BASE + 24, 2)  # the filing system is ADFS
        code = MODS + 16 * 30 | (0xC600 - p.r.mods[30]['code']) << 16
        s.codes[code] = 0x0ACE0000 + 15
        names = (s.kind, s.open_file, s.load_whole, s.transfer, s.length, s.close_file)
        p.hooks |= {name: f for (name, _), f in zip(REPLACED.values(), names)}

    # ---- The file ----

    def operation(s, what, offset=0, length=0):
        """Records it, and returns whether it should fail."""
        s.note(what.encode() + struct.pack('<2I', offset, length))
        if s.failing != what:
            return False
        if s.before_that:
            s.before_that -= 1
            return False
        s.failing = ''
        return True

    def read_file(s, offset, length, to):
        """Returns how much was read, and the result."""
        if s.operation('R', offset, length):
            return 0, TEST_ERROR
        data = s.content[offset : offset + length]
        if data:
            s.p.bus.write(to, bytes(data))
        return len(data), 0

    # ---- The hooks ----

    def kind(s, _):
        s.leave(1)

    def open_file(s, p):
        (link,) = s.words(p.regs['SP'] + 4, 1)  # the variables of the procedure outside this one
        s.put_words(s.words(link - 4, 1)[0], FILE, NIL)
        s.leave(5)

    def load_whole(s, _):
        _, _, length, to = s.arguments(4)
        s.leave(s.read_file(0, length, to)[1])

    def transfer(s, _):
        kind, _, parameters = s.arguments(3)
        address, length, offset = s.words(parameters, 3)
        if kind == READ_AT:
            done, result = s.read_file(offset, length, address)
            s.put_words(parameters, address + done, length - done, offset + done)
            return s.leave(result or (END_OF_FILE if done < length else 0))
        assert kind == WRITE_AT, kind
        if s.operation('W', offset, length):
            return s.leave(TEST_ERROR)
        s.content[len(s.content) :] = bytes(max(0, offset - len(s.content)))
        s.content[offset : offset + length] = s.read(address, length)
        s.leave(0)

    def length(s, _):
        to, kind, _ = s.arguments(3)
        if kind == OS_ARGS_FLUSH:
            return s.leave(TEST_ERROR if s.operation('F') else 0)
        assert kind == OS_ARGS_LENGTH, kind
        s.put_words(to, len(s.content))
        s.leave(TEST_ERROR if s.operation('L') else 0)

    def close_file(s, _):
        s.leave(TEST_ERROR if s.operation('C') else 0)

    def driver_function(s, function, name, path, flat, parameter):
        if function != 2:
            return super().driver_function(function, name, path, flat, parameter)
        mode, stream = s.words(parameter, 2)
        p, before = s.p, dict(s.p.regs)
        module, at = FILING_OPEN
        sp = before['SP'] - 256
        s.put_words(sp, mode, BUF, 1, stream)
        p.bus.write(
            NESTED_DESC,
            struct.pack('<HH', MODS + 16 * (module - 1), at - p.r.mods[module - 1]['code']),
        )
        p.c.cpu.update(PC=OPEN, SP=sp)
        while (how := p._run(at)) != 'nested':
            p.hooks[how](p)
        result = p.regs['R0']
        p.c.cpu.update(**{k: v for k, v in before.items() if k in p.writable})
        p.regs = before
        return result

    # ---- Calls ----

    def begin(s):
        s.content, s.failing = bytearray(), ''
        super().begin()

    def __call__(s, n, *args):
        if n == 'IO_SBlockRead':
            (mode,), (position, valid) = s.words(args[1] + 16, 1), s.words(args[1] + 36, 2)
            if mode != 1 and position > valid:
                return 0  # the original would copy memory without end. file_transfer.c says why
        return super().__call__(n, *args)

    def set_content(s, length):
        s.content = bytearray((i * 7 + (i >> 8)) & 255 for i in range(length))
        s.record('CONTENT', (length,), 0, 0, 0, b'')

    def fail(s, what, after=0):
        s.failing, s.before_that = what, after
        s.record('FAIL', (ord(what) if what else 0, after), 0, 0, 0, b'')


# ---- Sessions ----

BLOCK = BUF + 0x400  # 3 KB, to the end of the memory
FINDS = 'Input', 'Output', 'Update'


def session(g, f, *arguments):
    if g.mine():
        try:
            file_original.begin(g)
            f(*arguments)
        except Over:
            pass


def open_stream(g, find, length):
    g.set_content(length)
    return g(f'IO_Find{find}', *string(g, 'test:file'))


def look(g, h):
    g('IO_GetFileOffset', VAR, h)
    g('IO_BytesOutstanding', VAR, h)


SIZES = 0, 1, 2, 511, 512, 513, 1024, 2047, 2048, 2049, 3000, 5120


def every_function(g, find, length):
    h = open_stream(g, find, length)
    g('IO_StreamType', INFO, h)
    look(g, h)
    for n in ('SCurrentByte', 'SReadByte', 'SReadByte', 'EndOfFile'):
        g(f'IO_{n}', h)
    look(g, h)
    for c in b'abc':
        g('IO_SWriteByte', h, c)
    look(g, h)
    g('IO_SFlushOutput', h)
    look(g, h)
    for n in (0, 5, 511, 512, 600, 1500):
        g('IO_SBlockRead', VAR, h, n, BLOCK)
        look(g, h)
    g('IO_EndOfFile', h)
    for n in (0, 5, 511, 512, 600, 1500):
        g('IO_SBlockWrite', VAR, h, n, BLOCK)
        look(g, h)
    g('IO_CloseStream', h)


def offsets(g, find, length):
    h = open_stream(g, find, length)
    places = {0, 1, 3, 510, 511, 512, 513, 1024, length // 2, max(length - 1, 0), length}
    for n in (*sorted(places), *sorted(places, reverse=True), 3, length, 0):
        g('IO_SetFileOffset', h, n)
        look(g, h)
        g('IO_SReadByte', h)
        g('IO_EndOfFile', h)
        g('IO_SWriteByte', h, n & 255)
    for n in (length + 1, length + 700, 5):
        g('IO_SetFileOffset', h, n)
        g('IO_GetFileOffset', VAR, h)
        g('IO_SReadByte', h)
        g('IO_SWriteByte', h, 1)
        g('IO_SetFileOffset', h, 0)
    g('IO_CloseStream', h)


def to_the_end(g, find, length):
    """Blocks across the end of a buffer, and to the end of the file."""
    h = open_stream(g, find, length)
    g('IO_SetFileOffset', h, max(length - 520, 0))
    for _ in range(8):
        g('IO_SBlockRead', VAR, h, 100, BLOCK)
    for _ in range(3):
        g('IO_SReadByte', h)
    g('IO_CloseStream', h)


def failures(g, find, what, after, length):
    g.fail(what, after)
    h = open_stream(g, find, length)
    if h is None:
        g.fail('')
        h = open_stream(g, find, length)
        g.fail(what, after)
    for n in (600, 5, 700):
        g('IO_SBlockRead', VAR, h, n, BLOCK)
        g('IO_SBlockWrite', VAR, h, n, BLOCK)
        look(g, h)
    g('IO_SReadByte', h)
    g('IO_SWriteByte', h, 7)
    g('IO_SFlushOutput', h)
    g('IO_SetFileOffset', h, 9)
    g('IO_SetFileOffset', h, 2000)
    look(g, h)
    g('IO_CloseStream', h)


def failing_close(g, find, what):
    """There is something left to write when the stream is closed."""
    h = open_stream(g, find, 1000)
    g('IO_SBlockWrite', VAR, h, 10, BLOCK)
    g.fail(what)
    g('IO_CloseStream', h)


def two_streams(g, first, second):
    a = open_stream(g, first, 1300)
    b = g(f'IO_Find{second}', *string(g, 'test:other'))
    for n in (3, 600, 90):
        for h in (a, b):
            g('IO_SBlockWrite', VAR, h, n, BLOCK)
            g('IO_SBlockRead', VAR, h, n, BLOCK)
            g('IO_SetFileOffset', h, n)
    g('IO_SelectInput', a)
    g('IO_SelectOutput', b)
    for _ in range(3):
        g('IO_WriteByte', 65)
        g('IO_ReadByte')
    g('IO_CloseStream', a)
    g('IO_CloseStream', b)


def full(g, find, left, length):
    g('Store_SetHeapEnd', g.words(g.sb + HEAP_END, 1)[0] + left)
    h = open_stream(g, find, length)
    if h:
        g('IO_SBlockRead', VAR, h, 20, BLOCK)
        g('IO_CloseStream', h)


def by_chance(g, rnd):
    find = rnd.choice((*FINDS, 'Update', 'Update'))
    length = rnd.choice((*SIZES, rnd.randrange(3500)))
    h = open_stream(g, find, length)
    small = lambda: rnd.choice((0, 1, 2, 30, 200, 300, 500, 511, 512, 513, 900, 1100))
    for _ in range(30):
        size = len(g.content)
        if size > 12000:
            break
        k = rnd.randrange(9)
        if k == 0:
            g('IO_SReadByte', h)
        elif k == 1:
            g('IO_SWriteByte', h, rnd.randrange(256))
        elif k < 4:
            g('IO_SBlockRead', VAR, h, small(), BLOCK)
        elif k < 6:
            g('IO_SBlockWrite', VAR, h, small(), BLOCK + rnd.randrange(50))
        elif k == 6:
            g('IO_SetFileOffset', h, rnd.choice((0, size, rnd.randrange(size + 1), size + 300)))
        elif k == 7:
            g(rnd.choice(('IO_SFlushOutput', 'IO_EndOfFile', 'IO_SCurrentByte')), h)
        else:
            look(g, h)
    g('IO_CloseStream', h)


def by_hand(g):
    for find in FINDS:
        for length in SIZES:
            session(g, every_function, g, find, length)
            session(g, offsets, g, find, length)
        for length in (0, 100, 1024, 2500):
            session(g, to_the_end, g, find, length)
        for what in 'RWLFC':
            for after in (0, 1, 2, 4):
                if (what, after) != ('C', 0) or find != 'Input':
                    session(g, failures, g, find, what, after, 2600)
        session(g, failures, g, find, 'R', 0, 500)
        if find != 'Input':  # that would stop Panos
            session(g, failures, g, find, 'C', 0, 500)
        for what in 'WC':
            session(g, failing_close, g, find, what)
        for second in FINDS:
            session(g, two_streams, g, find, second)
        for left in (0, 100, 300, 560, 600, 700):
            session(g, full, g, find, left, 300)
            session(g, full, g, find, left, 1000)


STOPS = file_original.STOPS | {a: name for a, (name, _) in REPLACED.items()}


def one_part(arguments, part, parts):
    with acorn(arguments[0], STOPS) as p:
        p.limit = 5
        p.writable = {f'R{i}' for i in range(8)} | {'FP', 'SP', 'SB', 'MOD', 'PC', 'PSR'}
        g = StreamRig(p, part, parts)
        start_modules(p)
        p.call(21, 0x6D8A)
        p.call(31, 0xC7D3)
        by_hand(g)
        for i in range(120):
            session(g, by_chance, g, random.Random(3100 + i))
        calls_original.start(g)
    return g.lines


def main():
    started = time.time()
    path, lines = error_original.run_parts(__file__, one_part, 2)
    name = 'stream_original.py'
    error_original.write_calls(path, 'stream_calls', name, lines)
    names = ['CONTENT', 'FAIL', 'STREAM_END']
    error_original.write_names(path.with_name('stream_names.h'), name, 'P_FILE_END', names)
    error_original.report(lines, started, io_original.P)


if __name__ == '__main__':
    main()
