"""Run Acorn's own IO module, and the console and null devices (Panos 1.40), in Beebium, and save what each call does.

usage: io_original.py PanData io_vectors.h [PARTS]     it also writes io_names.h beside it
See acorn.py, calls_original.py and error_original.py. Needs panasm on the PATH.

Replaced in the 32016, besides what those two replace. calls_stand_ins.c and calls_device.c do the same for the C:
  the two procedures of the console that read a key and write a character, as in console_original.py
  OS_BYTE, and File's check of a name: Python answers these
  the devices that aren't converted: they are not added, and there is no default device
"""

import random
import struct
import time
import zlib

import calls_original
import error_original
from acorn import BASE, MODS, acorn
from calls_original import BUF, HEAP, INFO, MEM, SIZE, VAR, Over
from console_original import ESC, GET, KEY_AT, PUT, assemble
from error_original import NIL, ErrorRig, start_modules, string

KEYS, DRIVER, STREAM = 0x5400, 0x5300, 0x5310
TEST_MODULE = 61
END_OF_FILE, TEST_ERROR, BAD_NAME = 0xF0303E09, 0xF0303E63, 0xF0F0FE28

# name: module, address, arguments
IO = {
    n: (m, int(a, 16), int(k))
    for m, t in {
        34: """AddDevice df20 2,RemoveDevice e078 2,DeviceType e57b 3,FullDeviceType e4f3 3,SetTabs e60a 2,GetTabs e619 3,
            FindInput e188 2,FindOutput e199 2,FindUpdate e1aa 2,CloseStream e1bb 1,SelectInput e233 1,SelectOutput e244 1,
            SelectUpdate e255 1,SetControlStream e26c 1,SetErrorStream e27d 1,InputStream e2a4 0,OutputStream e2b0 0,
            ControlStream e2bc 0,ErrorStream e2c8 0,ReadByte e2e7 0,CurrentByte e2f9 0,WriteByte e2d4 1,BlockRead e30b 3,
            BlockWrite e32b 3,FlushOutput e483 0,SReadByte e36d 1,SCurrentByte e38e 1,SWriteByte e34b 2,SBlockRead e3af 4,
            SBlockWrite e3dd 4,SFlushOutput e4d2 1,GetFileOffset e40b 2,SetFileOffset e435 2,BytesOutstanding e459 2,
            EndOfFile e495 1,StreamType e5d5 2,FullStreamType e5b3 2,
            Initialise dbe4 0,PushEnvironment dcb3 0,PopEnvironment dd39 0,RemoveAllDevices dd92 0""",
        40: """XAddDevice 131a0 2,XRemoveDevice 131be 2,XDeviceType 134db 3,XFullDeviceType 134f9 3,XSetTabs 1354d 2,
            XGetTabs 13568 2,XFindInput 131d9 2,XFindOutput 131f6 2,XFindUpdate 13213 2,XCloseStream 13230 1,
            XSelectInput 13248 1,XSelectOutput 13260 1,XSelectUpdate 13278 1,XSetControlStream 13290 1,
            XSetErrorStream 132a8 1,XInputStream 132c0 0,XOutputStream 132d7 0,XControlStream 132ee 0,XErrorStream 13305 0,
            XReadByte 13334 0,XCurrentByte 1334b 0,XWriteByte 1331c 1,XBlockRead 13362 2,XBlockWrite 13383 2,
            XFlushOutput 1348c 0,XSReadByte 133bc 1,XSCurrentByte 133d6 1,XSWriteByte 133a1 2,XSBlockRead 133f0 3,
            XSBlockWrite 13414 3,XSFlushOutput 134a1 1,XGetFileOffset 13435 1,XSetFileOffset 13453 2,
            XBytesOutstanding 1346e 1,XEndOfFile 134b9 1,XStreamType 13517 2,XFullStreamType 13532 2""",
    }.items()
    for n, a, k in (x.split() for x in t.split(','))
}
P = {f'IO_{n}': v for n, v in IO.items()} | {'Device_ResetConsole': (23, 0x756C, 0)}
NO_RESULT = {
    f'IO_{n}'
    for n in """Initialise PopEnvironment RemoveAllDevices XAddDevice XRemoveDevice XDeviceType XFullDeviceType XSetTabs
        XCloseStream XSelectInput XSelectOutput XSelectUpdate XSetControlStream XSetErrorStream XWriteByte XBlockWrite
        XFlushOutput XSWriteByte XSBlockWrite XSFlushOutput XSetFileOffset XStreamType XFullStreamType""".split()
} | {'Device_ResetConsole'}

# The procedures whose addresses are in records, in the order that calls_memory.c has them.
PROCEDURES = [
    (34, 0xDC25), (34, 0xDFD1), (46, 0x146E4), (46, 0x1475B), (47, 0x147EC), (47, 0x14DD0), (47, 0x14DAD), (47, 0x14DB8),
    (47, 0x14DC5), (47, 0x14C62), (47, 0x14D5E), (47, 0x14CB6), (47, 0x14D93),
]  # fmt: skip

GLOBALS = {
    'Context$al': 'kb:',
    'Context$two': 'al:',
    'Context$tdir': 'test:$.dir.',
    'Context$nested': 'tdir:sub.',
    'Context$plain': 'just data',
    'Context$empty': '',
    'Context$loop': 'loop:x',
    'Context$long': 'test:' + 'd' * 130,
    'Context$badname': 'n' * 35 + ':x',
    'Context$colon': ':x',
    'Context$out': 'output:',
} | {f'Context$c{i}': f'c{i + 1}:{i}' for i in range(12)}


class IORig(ErrorRig):
    """Adds IO's calls to ErrorRig, and answers for the machine and the other modules."""

    procedures = ErrorRig.procedures | P
    no_result = ErrorRig.no_result | NO_RESULT

    def __init__(s, p, part, parts):
        super().__init__(p, part, parts)
        w = p.bus.write
        get, put = assemble()
        w(BASE + GET, get)
        w(BASE + PUT, put)
        # The raw write, in the same way: store the byte, and return 0.
        w(BASE + 0x14D93, bytes.fromhex('57a8c000500454ca08008f08570dc00050045f003204'))
        w(BASE + 0x7428, bytes.fromhex('a2a2'))  # the filing system's number isn't wanted
        w(BASE + 0x74A1, bytes.fromhex('ea80c4'))  # BR to 7565, after the console's devices
        w(BASE + 0x47F0, bytes((0xA2, 0x32, 12)))  # NOP; RXP
        for a in (0x13FF7, 0x14003):  # another device's
            w(BASE + a, bytes.fromhex('3200'))
        w(DRIVER, bytes((0xA2, 0x32, 24)))
        w(STREAM, bytes((0xA2, 0x32, 12)))
        w(MODS + 16 * TEST_MODULE, struct.pack('<4I', 0, 0, DRIVER, 0))
        s.io = p.r.mods[33]['sb'] + BASE
        s.device = p.r.mods[22]['sb'] + BASE
        code = lambda m, a: MODS + 16 * (m - 1) | (a - p.r.mods[m - 1]['code']) << 16
        test = [MODS + 16 * TEST_MODULE, MODS + 16 * TEST_MODULE | (STREAM - DRIVER) << 16]
        s.driver, s.stream = test
        s.codes = {v: 0x0ACE0000 + i for i, v in enumerate([code(*q) for q in PROCEDURES] + test)}
        p.hooks |= {
            'osbyte': s.osbyte,
            'check': s.check_name,
            'driver': s.test_driver,
            'stream': s.test_stream,
        }

    # ---- The hooks ----

    def osbyte(s, p):
        g = p.regs
        a, x, y = g['R1'] & 255, g['R2'] & 255, 0
        assert g['R0'] == 6, g
        s.note(bytes((ord('B'), a, x)))
        if a == 3:
            x, s.output = s.output, x
        elif a == 128:
            x = 5
        elif a == 160:
            x, y = 23, 79
        p.c.cpu.update(R2=x, R3=y, PC=g['PC'] + 2, PSR=g['PSR'] & ~0x20)  # F clear: no error

    def check_name(s, _):
        name, count, wild = s.arguments(3)
        name = s.text(name, count)
        s.note(bytes((ord('N'), wild)) + name + b'|')
        s.leave(BAD_NAME if b'?' in name else 0)

    def test_driver(s, _):
        function, name, name_count, data, data_count, parameter = s.arguments(6)
        name, data = s.text(name, name_count), s.text(data, data_count)
        s.note(bytes((ord('D'), function)) + name + b'|' + data + b'|')
        if function == 0:
            return s.leave(TEST_ERROR if name.startswith(b'x') else 0)
        if function == 2:
            mode, stream = s.words(parameter, 2)
            if data.startswith(b'!'):
                return s.leave(TEST_ERROR)
            s.put_words(stream + 8, s.stream, 0, mode)
            s.put_words(stream + 56, (data + b'\0')[0])
            return s.leave(0)
        if function == 14:
            s.put_words(parameter, *range(200, 210))
            return s.leave(TEST_ERROR if data.startswith(b'!') else 0)
        s.leave(TEST_ERROR)

    def test_stream(s, _):
        stream, function, argument = s.arguments(3)
        kind = chr(s.words(stream + 56, 1)[0] & 255)
        (parameter,) = s.words(stream + 24, 1)
        s.note(bytes((ord('S'), function)) + struct.pack('<I', parameter))
        if function == 0:
            s.put_words(argument, *range(100, 110))
            return s.leave(0)
        if function == 1:
            return s.leave(TEST_ERROR if kind == 'c' else 0)
        if function in (2, 3):
            return s.leave({'e': END_OF_FILE, 'f': TEST_ERROR}.get(kind, ord('A')))
        if function in (6, 7):
            if function == 6 and parameter:
                s.p.bus.write(argument, b'Z')
            s.put_words(stream + 24, parameter // 2)
            return s.leave(TEST_ERROR if kind == 'f' else 0)
        s.note(struct.pack('<I', argument))
        s.put_words(stream + 24, (parameter + function) & 0xFFFFFFFF)
        s.leave(function)

    # ---- Calls ----

    def begin(s):
        s.output = 0
        s.put_words(s.io + 24, *[0] * 7)
        s.p.call(47, 0x14F8A)  # the console's start
        super().begin()
        s.set_keys(b'', record=False)

    def set_keys(s, keys, record=True):
        v = [ESC if k == 27 else k for k in keys] + [ESC] * 40
        s.put_words(KEYS, *v)
        s.put_words(KEY_AT, KEYS)
        if record:
            s.record('KEYS', (), 0, 0, 0, keys)

    def set_default(s, device):
        s.put_words(s.device + 12, device)
        s.record('DEFAULT', (device,), 0, 0, 0, b'')

    def crc(s):
        v = struct.unpack(f'<{SIZE // 4}I', s.mem)
        v = [s.codes.get(x, x) for x in v]
        environment, _, *streams = s.words(s.io + 24, 6)
        return zlib.crc32(struct.pack(f'<{len(v) + 6}I', *v, environment, *streams, s.null()))

    def null(s):
        return s.words(s.io + 48, 1)[0]

    def __call__(s, n, *args):
        """Returns None for an error, which none of the sessions use."""
        r = super().__call__(n, *args)
        return None if r is None or r & NIL else r

    def real_arguments(s, n, args):
        return (*args, s.driver) if n.endswith('AddDevice') else args

    def clear_unset(s, n, args, text):
        """The words that no driver sets are whatever was on the stack. The C makes them 0."""
        if not n.endswith('FullDeviceType') or b'D\x0e' in text:
            return
        name = s.text(*args[1:]).lower()
        if name.split(b':')[0] not in (b'input', b'output', b'control', b'error', b'out'):
            s.put_words(args[0] + 16, *[0] * 6)


NAMES = """null: kb: tt: vdu: rawkb: rawvdu: bbc: KB: Tt:abc test:a test:e test:f test:c test:! test: test:$.a.b. test:.. test:...
    test:a? input: output: control: error: Output:x al:q two:z tdir:f nested:g plain:q empty:q loop:q long:q long:xyz
    badname:q colon:q out: c0:q c2:q c3:q nosuch:q plain test#2:a test#:a kb#1: nosuch#1:q #3:a input#1: :x :x:y t: a
    abcdefghijklm:q abcdefghijk#1:q""".split()
NAMES += [
    '',
    '.',
    'n' * 29 + ':q',
    'n' * 30 + ':q',
    'test:' + 'l' * 133,
    'test:' + 'l' * 134,
    'l' * 134,
    'l' * 135,
    'test:a\0b',
]
DEVICES = ['test', 'Test', 'other', 'kb', 'xbad', 'tenletters', 'elevenchars', '', 'null']


def set_globals(g):
    """Puts all the names and values in memory at once, which is quicker, and then sets them."""
    places, block = [], b''
    for text in (t for item in GLOBALS.items() for t in item):
        places.append((BUF + len(block), len(text) + 1))
        block += text.encode() + b'\0'
    g.poke(BUF, block)
    for name, value in zip(places[::2], places[1::2]):
        g('GlobalString_SetGlobalString', *name, *value)


def begin(g, devices=('test',)):
    error_original.start(g, size=1024)
    set_globals(g)
    g('IO_Initialise')
    g('IO_SetTabs', *string(g, '*   *   *'))
    for d in devices:
        g('IO_AddDevice', *string(g, d))


def session(g, f, **options):
    if g.mine():
        try:
            begin(g, **options)
            f()
        except Over:
            pass


# ---- Sessions written by hand ----


def look(g, stream):
    for n in ('IO_StreamType', 'IO_FullStreamType', 'IO_XStreamType', 'IO_XFullStreamType'):
        g(n, INFO, stream)
    g('IO_BytesOutstanding', VAR, stream)


def use(g, stream, x=''):
    """Everything that can be done to a stream."""
    look(g, stream)
    g.set_keys(b'ab\tc\rd\r\x04')
    buffer = BUF + 0x800
    if x:
        for n in (
            'SReadByte',
            'SCurrentByte',
            'EndOfFile',
            'GetFileOffset',
            'BytesOutstanding',
            'SFlushOutput',
        ):
            g(f'IO_X{n}', stream)
        g('IO_XSBlockRead', stream, 9, buffer)
        g('IO_XSBlockWrite', stream, 3, buffer)
        g('IO_XSWriteByte', stream, 0x41)
        g('IO_XSetFileOffset', stream, 77)
        return
    for n in ('SCurrentByte', 'SReadByte', 'EndOfFile'):
        g(f'IO_{n}', stream)
    for length in (2, 0, 20, 20, 20):
        g('IO_SBlockRead', VAR, stream, length, buffer)
    g.poke(buffer, b'x\ty\n\x01z')
    g('IO_SBlockWrite', VAR, stream, 6, buffer)
    g('IO_SBlockWrite', VAR, stream, 0, buffer)
    g('IO_SWriteByte', stream, 0x141)
    g('IO_GetFileOffset', VAR, stream)
    g('IO_SetFileOffset', stream, 77)
    g('IO_SFlushOutput', stream)
    g.set_keys(b'\x04')
    for n in ('EndOfFile', 'SCurrentByte', 'EndOfFile', 'SCurrentByte', 'SReadByte', 'SReadByte'):
        g(f'IO_{n}', stream)


def use_selected(g, x=''):
    g.set_keys(b'q\rrs\r')
    buffer = BUF + 0x800
    var = () if x else (VAR,)
    for n in ('CurrentByte', 'ReadByte', 'ReadByte', 'FlushOutput'):
        g(f'IO_{x}{n}')
    g(f'IO_{x}BlockRead', *var, 8, buffer)
    g(f'IO_{x}BlockWrite', *var, 4, buffer)
    g(f'IO_{x}WriteByte', 0x42)


def closed(g, stream):
    for n in (
        'CloseStream',
        'SelectInput',
        'SelectOutput',
        'SelectUpdate',
        'SetControlStream',
        'SetErrorStream',
    ):
        g(f'IO_{n}', stream)
        g(f'IO_X{n}', stream)
    use(g, stream)
    use(g, stream, 'X')


STREAMS = ('Input', 'Output', 'Control', 'Error')


def remembered(g):
    for x in ('', 'X'):
        for n in STREAMS:
            g(f'IO_{x}{n}Stream')


def by_hand(g):
    def every_name(find, names, x):
        def f():
            g('IO_SelectUpdate', g('IO_FindUpdate', *string(g, 'tt:')))
            g('IO_SetControlStream', g('IO_FindInput', *string(g, 'kb:')))
            for name in names:
                h = g(f'IO_{x}Find{find}', *string(g, name))
                g(f'IO_{x}DeviceType', INFO, *string(g, name))
                g(f'IO_{x}FullDeviceType', INFO, *string(g, name))
                if h:
                    look(g, h)
                    g('IO_CloseStream', h)
            remembered(g)

        return f

    for find in ('Input', 'Output', 'Update'):
        for x in ('', 'X'):
            for i in range(0, len(NAMES), 12):
                session(g, every_name(find, NAMES[i : i + 12], x))

    def one_stream(name, find, x):
        def f():
            h = g(f'IO_Find{find}', *string(g, name))
            if h:
                use(g, h, x)
                for n in ('Input', 'Output', 'Update'):
                    g(f'IO_{x}Select{n}', h)
                    remembered(g)
                g(f'IO_{x}SetControlStream', h)
                g(f'IO_{x}SetErrorStream', h)
                remembered(g)
                use_selected(g, x)
                g(f'IO_{x}CloseStream', h)
                remembered(g)
                closed(g, h)
            use_selected(g, x)

        return f

    for name in (
        'null:',
        'kb:',
        'tt:',
        'vdu:',
        'rawkb:',
        'rawvdu:',
        'bbc:',
        'test:a',
        'test:e',
        'test:f',
        'test:c',
    ):
        for find in ('Input', 'Output', 'Update'):
            for x in ('', 'X'):
                session(g, one_stream(name, find, x))

    def devices():
        for x in ('', 'X'):
            for d in DEVICES * 2:
                g(f'IO_{x}AddDevice', *string(g, d))
                g(f'IO_{x}FullDeviceType', INFO, *string(g, d + ':!'))
                g(f'IO_{x}FullDeviceType', INFO, *string(g, d + ':a'))
            for d in DEVICES * 2:
                h = g('IO_FindInput', *string(g, d + ':c'))
                g(f'IO_{x}RemoveDevice', *string(g, d))
                if h:
                    use(g, h)
        g('IO_RemoveAllDevices')
        g('IO_FindInput', *string(g, 'kb:'))
        g('IO_RemoveAllDevices')

    session(g, devices)

    def environments():
        h = g('IO_FindUpdate', *string(g, 'tt:'))
        for n in ('SelectInput', 'SelectOutput', 'SetControlStream', 'SetErrorStream'):
            g(f'IO_{n}', h)
        g.set_keys(b'abc\r')
        g('IO_ReadByte')
        g('IO_PushEnvironment')
        g('IO_CloseStream', h)  # it belongs to the other environment
        g('IO_SReadByte', h)
        for d in ('test', 'mine', 'kb', 'third'):
            g('IO_AddDevice', *string(g, d))
        g('IO_RemoveDevice', *string(g, 'vdu'))
        g('IO_RemoveDevice', *string(g, 'third'))
        inner = [
            g('IO_FindUpdate', *string(g, n)) for n in ('test:c', 'mine:a', 'null:', 'kb:a') * 5
        ]
        g('IO_SelectUpdate', inner[1])
        g('IO_SetErrorStream', inner[2])
        g('IO_PushEnvironment')
        g('IO_FindUpdate', *string(g, 'mine:z'))
        g('IO_PopEnvironment')
        g('IO_PopEnvironment')
        remembered(g)
        g('IO_FindInput', *string(g, 'mine:a'))
        g('IO_FindInput', *string(g, 'test:a'))
        g('IO_ReadByte')
        g('Device_ResetConsole')
        g('IO_GetTabs', BUF, 300, VAR)
        g('IO_PopEnvironment')

    session(g, environments)

    def null_stream():
        for x in ('', 'X'):
            closed(g, g.null())
            for n in (
                'SelectInput',
                'SelectOutput',
                'SelectUpdate',
                'SetControlStream',
                'SetErrorStream',
                'CloseStream',
            ):
                g(f'IO_{x}{n}', g.null())
            use_selected(g, x)
            remembered(g)

    session(g, null_stream)

    def default(name, find):
        def f():
            (first,) = g.words(g.io + 52, 1)
            g.set_default(first)
            for n in ('a', '', '#1:a', '#:b', 'plain:q', '.', ':x', 'nosuch:a', 'test#1:q'):
                h = g(f'IO_Find{find}', *string(g, n))
                g('IO_FullDeviceType', INFO, *string(g, n))
                if h:
                    g('IO_SCurrentByte', h)

        return f

    for d in ('test', 'tenletters'):
        for find in ('Input', 'Output'):
            session(g, default(d, find), devices=(d,))

    def tabs():
        for x in ('', 'X'):
            for t in ('* *', '', '*' * 256, ' ' * 255 + '*', '*' * 257, 'a*b'):
                g(f'IO_{x}SetTabs', *string(g, t))
                for n in (1, 5, 256, 257, 300):
                    g(f'IO_{x}GetTabs', BUF, n, *([] if x else [VAR]))

    session(g, tabs)

    def full(left):
        def f():
            g('Store_SetHeapEnd', g.words(g.sb + calls_original.HEAP_END, 1)[0] + left)
            handles = [g('IO_FindInput', *string(g, 'test:' + 'n' * 30)) for _ in range(12)]
            g('IO_AddDevice', *string(g, 'late'))
            g('IO_PushEnvironment')
            for h in handles[:3]:
                if h:
                    g('IO_CloseStream', h)
            g('IO_FindInput', *string(g, 'test:n'))

        return f

    for left in (0, 40, 100, 200, 400, 560, 600, 700, 1000):
        session(g, full(left))
    session(g, lambda: g('IO_PopEnvironment'))
    if g.mine():  # no room at the start
        g.begin()
        try:
            g('Store_Initialise', MEM, HEAP, HEAP, HEAP + 300)
            g('IO_Initialise')
        except Over:
            pass


# ---- Sessions by chance ----


def by_chance(g, rnd):
    streams = [0]
    buffer = BUF + 0x800

    def name(names):
        return string(g, rnd.choice(names))

    def stream():
        return rnd.choice(streams[-6:])

    def find():
        h = g(
            'IO_Find' + rnd.choice(('Input', 'Output', 'Update')), *name(NAMES[:18] + NAMES[19:35])
        )
        if h:
            streams.append(h)

    def select():
        g(
            'IO_'
            + rnd.choice(
                (
                    'SelectInput',
                    'SelectOutput',
                    'SelectUpdate',
                    'SetControlStream',
                    'SetErrorStream',
                )
            ),
            stream(),
        )

    def transfer():
        n = rnd.choice(('SReadByte', 'SCurrentByte', 'EndOfFile', 'SFlushOutput'))
        g('IO_' + n, stream())
        g('IO_S' + rnd.choice(('BlockRead', 'BlockWrite')), VAR, stream(), rnd.randrange(9), buffer)
        g('IO_SWriteByte', stream(), rnd.choice(b'ab\t\n\x07'))

    def selected():
        g('IO_' + rnd.choice(('ReadByte', 'CurrentByte', 'FlushOutput')))
        g('IO_WriteByte', rnd.choice(b'ab\t\n\x07'))
        g('IO_Block' + rnd.choice(('Read', 'Write')), VAR, rnd.randrange(9), buffer)

    def device():
        g('IO_' + rnd.choice(('AddDevice', 'RemoveDevice')), *name(DEVICES))

    def environment():
        if depth[0] == 0 or rnd.random() < 0.5:
            depth[0] += 1
            g('IO_PushEnvironment')
        else:
            depth[0] -= 1
            g('IO_PopEnvironment')

    def keys():
        g.set_keys(
            bytes(rnd.choice(b'abc\t\r\r\x7f\x15\x04\x1b') for _ in range(rnd.randrange(12)))
        )

    depth = [0]
    streams[0] = g('IO_FindUpdate', *string(g, 'tt:'))
    for _ in range(35):
        rnd.choice(
            (find, find, find, select, transfer, transfer, selected, device, environment, keys)
            + ((lambda: g('IO_CloseStream', stream())),) * 2
        )()


STOPS = error_original.STOPS | {
    0x14B78: 'osbyte',
    0x14C44: 'osbyte',
    0x1456E: 'osbyte',
    0x6EDE: 'osbyte',
    0x47F0: 'check',
    DRIVER - BASE: 'driver',
    STREAM - BASE: 'stream',
}


def one_part(arguments, part, parts):
    with acorn(arguments[0], STOPS) as p:
        p.limit = 5
        g = IORig(p, part, parts)
        start_modules(p)
        by_hand(g)
        for i in range(48):
            rnd = random.Random(3500 + i)
            session(g, lambda r=rnd: by_chance(g, r))
        calls_original.start(g)
    return g.lines


def main():
    started = time.time()
    path, lines = error_original.run_parts(__file__, one_part, 2)
    name = 'io_original.py'
    error_original.write_calls(path, 'io_calls', name, lines)
    error_original.write_names(
        path.with_name('io_names.h'), name, 'P_TIME_END', ['KEYS', 'DEFAULT', *P, 'IO_END']
    )
    error_original.report(lines, started, P)


if __name__ == '__main__':
    main()
