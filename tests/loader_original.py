"""Run Acorn's own Loader (Panos 1.40) in Beebium, and save what each call does.

usage: loader_original.py PanData loader_vectors.h [PARTS]     it also writes loader_names.h beside it
See handler_original.py and store_device_original.py. The images are made here. They are loaded from "store:", which is
Acorn's own, and from "test:", for which Python answers. Panos's own modules are a few made up here too.

Replaced in the 32016, besides what those two replace: running a program, whose result is set here. calls_loader.c does
the same for the C. The original keeps the address of a variable as the start of the program's stack. Here it is the
address that STACK sets. It uses the wrong register to find where a procedure's code begins (loader_find.c says more),
so Python does that instruction as it should have been.
"""

import random
import struct
import time

import calls_original
import error_original
import file_original
import handler_original
import store_device_original
from acorn import BASE, MODS, acorn
from calls_original import BUF, HEAP_END, INFO, VAR, Over
from error_original import NIL, start_modules, string, table
from handler_original import HandlerRig
from io_original import DRIVER, TEST_ERROR, TEST_MODULE
from store_device_original import BLOCK, StoreRig

LOADER = table("""Loader_DeclareData 19 36cf 5,Loader_DeclareProc 19 3773 6,Loader_DeclarePanosData 19 35d9 5,
    Loader_XDeclareData 19 374f 5,Loader_XDeclareProc 19 37f4 6,Loader_FindProcedure 19 3944 5,
    Loader_PushEnvironment 19 45c2 0,Loader_PopEnvironment 19 4612 0,Loader_RunFile 19 44f5 8,
    Loader_ForEachModule 19 4714 1,Loader_GetProgramInfo 19 4743 1,Dump_Dump 53 16e73 4,Dump_XDump 53 16ee4 4""")
NO_RESULT = {
    f'Loader_{n}'
    for n in """DeclarePanosData XDeclareData XDeclareProc PopEnvironment ForEachModule
        GetProgramInfo""".split()
} | {'Dump_XDump'}
SETTINGS = ['PANOS_MODULES', 'OUTCOME', 'IMAGE']
RUN_PROGRAM, KEEP_STACK, DECLARE, CODE_ADDRESS = 0xB9D3, 0x4539, 0x35D9, 0x39AD
VISIT_MODULE = 0x5340
DUMP_STACK = 0x16E8F  # an instruction of Dump that keeps where its own stack is
PANOS_MODULES, PROGRAM, PROGRAM_MODULES = 12, 16, 20  # variables of the Loader
STACK_TOP = 0x66000  # what Rig.begin sets
NOT_FOUND, NO_ROOM = 0xF0F0FE03, 0xF0303E0C
LOAD, INFORMATION, FILE_ADDRESS = 3, 9, 15  # functions of a driver
TABLE = BUF + 0xE00  # Panos's modules. An image can have the 2560 bytes from BLOCK to here
NAME, NAME2, ARGUMENTS = BUF, BUF + 0x200, BUF + 0x300
MODULE = handler_original.MODULE_AT


class LoaderRig(HandlerRig, StoreRig):
    procedures = HandlerRig.procedures | StoreRig.procedures | LOADER
    no_result = HandlerRig.no_result | StoreRig.no_result | NO_RESULT

    def __init__(s, p, part, parts):
        super().__init__(p, part, parts)
        p.bus.write(BASE + RUN_PROGRAM, bytes((0xA2, 0x32, 28)))
        p.bus.write(VISIT_MODULE, bytes((0xA2, 0x32, 8)))
        s.visitor = MODS + 16 * TEST_MODULE | (VISIT_MODULE - DRIVER) << 16
        p.hooks |= {
            'run program': s.run_program,
            'keep stack': s.keep_stack,
            'visit module': s.visit_module,
            'code address': s.code_address,
            'dump stack': s.dump_stack,
        }

    # ---- The hooks ----

    def dump_stack(s, p):
        """Dump dumps the stack from where it is itself. Here that is the address that STACK sets."""
        s.put_words(p.regs['FP'] - 4, *s.words(s.sb + 52, 1))
        p.c.cpu.update(PC=p.regs['PC'] + 3)

    def condition(s, p):
        handler, request, reason, place, _ = s.arguments(5)
        if place:
            return super().condition(p)
        s.note(b'L' + struct.pack('<3I', handler, request, reason))
        s.failing -= 1
        s.leave(s.failure if s.failing == 0 else 0)

    def run_program(s, _):
        entry, *texts = s.arguments(7)
        s.note(b'R' + struct.pack('<I', entry))
        for i in 0, 2, 4:
            s.note(s.text(*texts[i : i + 2]) + b'|')
        s.leave(s.ended)

    def keep_stack(s, p):
        s.put_words(s.words(s.loader + PROGRAM, 1)[0] + 48, STACK_TOP)
        p.c.cpu.update(PC=p.regs['PC'] + 4)

    def code_address(s, p):
        g = p.regs
        p.c.cpu.update(R0=g['R0'] + s.words(g['R6'] + 8, 1)[0], PC=g['PC'] + 3)

    def visit_module(s, _):
        s.note(b'M' + struct.pack('<2I', *s.arguments(2)))
        s.leave(0)

    def driver_function(s, function, name, path, flat, parameter):
        if s.image is None or function not in (LOAD, INFORMATION, FILE_ADDRESS):
            return super().driver_function(function, name, path, flat, parameter)
        kind, length, fails = s.image_is
        if function == FILE_ADDRESS:
            return NOT_FOUND
        if function == INFORMATION:
            if kind == 0:
                return NOT_FOUND
            s.put_words(parameter, kind, length, 0, 0, 0, 0, 0)
            return 0
        address, room = s.words(parameter, 2)
        if fails:
            return TEST_ERROR
        if len(s.image) > room:
            return NO_ROOM
        s.p.bus.write(address, s.image)
        return 0

    # ---- Calls ----

    def begin(s):
        s.image, s.ended, s.failing, s.failure = None, 0, 0, 0
        s.put_words(s.loader + PANOS_MODULES, NIL, NIL, NIL)
        super().begin()

    def real_arguments(s, n, args):
        if n == 'Loader_RunFile':
            return (*args[:4], 0, 0, *args[4:])
        if n == 'Loader_ForEachModule':
            return s.visitor, *args
        return super().real_arguments(n, args)

    def __call__(s, n, *args):
        if n != 'Loader_DeclarePanosData':
            return super().__call__(n, *args)
        s.p.bus.write(BASE + DECLARE, s.p.image[DECLARE : DECLARE + 2])
        try:
            return super().__call__(n, *args)
        finally:
            s.p.bus.write(BASE + DECLARE, bytes((0x32, 20)))

    def set_panos_modules(s, address):
        s.put_words(s.loader + PANOS_MODULES, address)
        s.record('PANOS_MODULES', (address,), 0, 0, 0, b'')

    def set_outcome(s, ended=0, failing=0, failure=0):
        """What a program ends with, and which of the calls of the modules' handlers fails."""
        s.ended, s.failing, s.failure = ended, failing, failure
        s.record('OUTCOME', (ended, failing, failure), 0, 0, 0, b'')

    def set_image(s, image, kind=1, length=None, fails=0):
        """What the file on "test:" is. Its length can be wrong."""
        s.image, s.image_is = image, (kind, len(image) if length is None else length, fails)
        s.record('IMAGE', s.image_is, 0, 0, 0, image)


# ---- Images ----

CONSTANT, OF_MODULE, PURE, READ, WRITE, UNINITIALISED, PROCEDURE, DATA = range(8)
round_up = lambda n, unit: (n + unit - 1) // unit * unit


def nibbles(numbers, unit):
    numbers = [*numbers, *[0] * (-len(numbers) % unit)]
    return bytes(a | b << 4 for a, b in zip(numbers[::2], numbers[1::2]))


def words(numbers):
    return struct.pack(f'<{len(numbers)}I', *(n & 0xFFFFFFFF for n in numbers))


class Image:
    """The parts of an image, which can be changed before it is made.

    modules are three pairs each, for the data, links and code: how it is relocated, and the word. links are pairs too.
    places are the other words that are relocated: how, which section, where in it, and the word."""

    def __init__(s, pure=20, read=8, write=12, uninitialised=0, seed=1):
        rnd = random.Random(seed)
        s.pure, s.read, s.write = (bytearray(rnd.randbytes(n)) for n in (pure, read, write))
        s.read[-4:] = bytes(4)  # the first module has no handler
        s.uninitialised, s.kind, s.entry = uninitialised, 0, 1 | 4 << 16
        s.names, s.name_places = b'', {}
        s.modules = [((WRITE, 0), (READ, read), (PURE, 0))]
        s.links = [(CONSTANT, 0), (CONSTANT, 7), (OF_MODULE, 1 | 8 << 16), (WRITE, 4)]
        s.places, s.header, s.fourth = [], {}, {}

    def name(s, text):
        """Returns its place, in units of 4 bytes."""
        if text not in s.name_places:
            s.name_places[text] = len(s.names) // 4
            b = bytes((len(text),)) + text.encode('latin1')
            s.names += b + b'\xaa' * (-len(b) % 4)
        return s.name_places[text]

    def named(s, module, name):
        return s.name(name) | s.name(module) << 16

    def make(s):
        links, module_count = len(s.links), len(s.modules)
        padded = lambda b: b + b'\xbb' * (-len(b) % 16)
        sections = [
            padded(s.pure),
            padded(s.read + words([w for _, w in s.links])),
            padded(s.write),
        ]
        how = [h for i, m in enumerate(s.modules) for h in (*(h for h, _ in m), s.fourth.get(i, 0))]
        table = words([w for m in s.modules for w in (*(w for _, w in m), 0x4444)])
        start = nibbles(how, 8) + nibbles([h for h, _ in s.links], 8)
        places = sorted(s.places, key=lambda p: p[0])
        first = 128 + len(start) + 4 * len(places) + len(s.names) + len(table)
        begins = [first, first + len(sections[0]), first + len(sections[0]) + len(sections[1])]
        offsets = []
        for _, section, offset, word in places:
            offsets.append(begins[section - PURE] + offset)
            if 0 <= offset and word is not None:
                part = sections[section - PURE]
                sections[section - PURE] = part[:offset] + words([word]) + part[offset + 4 :]
        counts = [sum(p[0] == h for p in places) for h in range(1, 8)]
        sizes = len(s.names), len(s.pure), len(s.read), len(s.write), s.uninitialised, s.kind
        header = [0x22331480, s.entry, module_count, links, *counts, *sizes, *[0x5555] * 15]
        for i, w in s.header.items():
            header[i] = w
        return b''.join((words(header), start, words(offsets), s.names, table, *sections))


def with_everything(kind=0, uninitialised=0, handlers=(0,), seed=1):
    """An image that uses everything. Each module of the list has a handler if its number isn't 0, and a number that is
    the same as the last means that it has the same links as well."""
    image = Image(40, 24, 36, uninitialised, seed)
    image.kind, image.modules, image.links = kind, [], [(CONSTANT, 0)]
    last = None
    for i, h in enumerate(handlers):
        if h == 0 or h != last:
            image.links.append((OF_MODULE, i + 1 | 0x20 + h << 16) if h else (CONSTANT, 0))
            at = 24 + 4 * len(image.links)
            image.links += [
                (WRITE, 4 * i),
                (PROCEDURE, image.named('IO', 'SReadByte')),
                (PROCEDURE, image.named('IO', 'XSReadByte')),
                (DATA, image.named('Store', 'HeapEnd')),
            ]
        image.modules.append(((WRITE, 4 * i), (READ, at), (PURE, 8 * i)))
        last = h
    image.entry = len(handlers) | 12 << 16
    image.places = [
        (OF_MODULE, READ, 0, 1 | 0x99 << 16),
        (PURE, READ, 4, 5),
        (READ, WRITE, 1, 6),
        (WRITE, WRITE, 8, 7),
        (UNINITIALISED, WRITE, 12, 8),
        (PROCEDURE, WRITE, 18, image.named('IO', 'SReadByte')),
        (DATA, READ, 8, image.named('Store', 'HeapEnd')),
        (DATA, WRITE, 24, image.named('IO', 'SReadByte')),
        (DATA, WRITE, 32, image.named('IO', 'XSReadByte')),
    ]
    return image


# ---- Sessions ----


def procedure(i, offset):
    return MODULE + 16 * i | offset << 16


# Names of Panos's modules, with data and procedures. A 0 means that there is no such version.
PANOS = {
    'IO': ({}, {'SReadByte': (procedure(0, 0x11), procedure(0, 0x22)), 'One': (procedure(1, 5), 0),
                'Xtra': (procedure(0, 0x33), procedure(0, 0x44))}),
    'Store': ({'HeapEnd': 0x62345}, {'HeapEnd': (procedure(1, 6), procedure(1, 7)), 'New': (0, procedure(1, 8))}),
    'Io': ({}, {}),
}  # fmt: skip


def make_panos(g):
    """Writes the records of Panos's modules in the test memory."""
    block, first, at = b'', NIL, lambda: TABLE + len(block)
    for module, (data, procedures) in PANOS.items():
        lists = []
        for things in data, procedures:
            following = NIL
            for name, value in things.items():
                b = bytes((len(name),)) + name.encode()
                name_at, block = at(), block + b + bytes(-len(b) % 4)
                value = value if isinstance(value, tuple) else (value,)
                following, block = at(), block + words([following, name_at, *value])
            lists.append(following)
        b = bytes((len(module),)) + module.encode()
        name_at, block = at(), block + b + bytes(-len(b) % 4)
        first, block = at(), block + words([first, name_at, *lists])
    assert at() <= calls_original.MEM + calls_original.SIZE
    g.poke(TABLE, block)
    g.set_panos_modules(first)


def begin(g):
    store_device_original.begin(g)
    for d in 'test', 'flat':
        g('IO_AddDevice', *string(g, d))
    g('Handler_Initialise', 100)
    for i in range(2):
        g.set_module(i, 0x60800, 0x61000 + 0x1000 * i)
    make_panos(g)


def session(g, f, *arguments):
    if g.mine():
        try:
            begin(g)
            f(g, *arguments)
        except Over:
            pass


def names(g, module, name):
    return *string(g, module, NAME, 0), *string(g, name, NAME2, 0)


def data(g, module, name, value=0x1234, x=''):
    return g(f'Loader_{x}DeclareData', *names(g, module, name), value)


def proc(g, module, name, of=1, signalling=2, x=''):
    return g(f'Loader_{x}DeclareProc', *names(g, module, name), of, signalling)


def find(g, module, name):
    return g('Loader_FindProcedure', *names(g, module, name), VAR)


def push(g):
    g('Loader_PushEnvironment')


def pop(g):
    g('Loader_PopEnvironment')


def about(g):
    g('Loader_ForEachModule', 77)
    g('Loader_GetProgramInfo', INFO)


NAMES = ['a', 'IO', 'Mod', 'a b', ' ', '~', 'a\0b', '\0', 'a\x7f', 'a\x1f', '\x80', 'a\xe9', 'X', 'XX', 'n' * 254, 'n' * 255]  # fmt: skip


def some_names(g, some, x):
    for n in some:
        for pair in ((n, 'thing'), ('module', n)):
            data(g, *pair, x=x)
            proc(g, *pair, x=x)
            find(g, *pair)


FIND = ('IO', 'SReadByte'), ('IO', 'XSReadByte'), ('IO', 'One'), ('IO', 'XOne'), ('IO', 'Xtra'), ('IO', 'XXtra'), \
    ('IO', 'sreadbyte'), ('IO', 'SReadByt'), ('Io', 'SReadByte'), ('Store', 'HeapEnd'), ('Store', 'XHeapEnd'), \
    ('Store', 'New'), ('Store', 'XNew'), ('No', 'New'), ('IO', 'Mine'), ('Mine', 'Mine'), ('Mine', 'XMine'), \
    ('Mine', 'X'), ('Mine', 'XX'), ('', ''), ('IO', '')  # fmt: skip


def every_find(g):
    for f in FIND:
        find(g, *f)


def finds(g):
    every_find(g)
    proc(g, 'IO', 'Mine')
    proc(g, 'Mine', 'Mine', 0, 5)
    every_find(g)
    proc(g, 'IO', 'SReadByte', 0, 9)
    proc(g, 'Store', 'New', 7, 0)
    proc(g, 'Mine', 'XMine', 0x44, 0x55)
    proc(g, 'Mine', 'X', 0x66, 0x77)
    data(g, 'No', 'New')
    every_find(g)


def nested(g, waiting):
    """What programs have declared goes when they end."""
    data(g, 'Outside', 'a')
    for depth in range(3):
        push(g)
        about(g)
        for module in 'One', f'Level{depth}', 'Outside':
            data(g, module, 'a', depth)
            proc(g, module, 'p', depth + 1)
            data(g, module, f'b{depth}')
            proc(g, module, f'q{depth}')
            data(g, module, 'a', depth + 8)
    for depth in range(3):
        find(g, 'One', 'p')
        find(g, 'Level1', 'p')
        g('Handler_SetEventStatus', 6, 2)
        if waiting == depth:
            g('Handler_EventHappened', 6)
        pop(g)
    find(g, 'One', 'p')
    find(g, 'Outside', 'p')
    g('Store_GetStoreInformation', INFO)
    pop(g)


def none_running(g, n):
    g(f'Loader_{n}', *{'ForEachModule': (1,), 'GetProgramInfo': (INFO,)}.get(n, ()))


def limit(g, left):
    g('Store_SetHeapEnd', g.words(g.sb + HEAP_END, 1)[0] + left)


def full(g, left):
    limit(g, left)
    for n in 'a', 'b':
        data(g, 'module' + n, 'name')
        proc(g, 'module' + n, 'name')
    push(g)


def panos_data(g, module, name):
    g('Loader_DeclarePanosData', *names(g, module, name), 0x1234)
    g('Loader_DeclarePanosData', *names(g, 'Store', 'HeapEnd'), 0x5678)
    find(g, 'Store', 'HeapEnd')
    push(g)
    from_test(g, with_everything().make())


def panos_data_full(g):
    limit(g, 8)
    g('Loader_DeclarePanosData', *names(g, 'Store', 'a'), 0x1234)


def run(g, file, information=NIL, name='my name', arguments=' some arguments'):
    g(
        'Loader_RunFile',
        VAR,
        information,
        *string(g, file, NAME),
        *string(g, name, NAME2),
        *string(g, arguments, ARGUMENTS),
    )


def from_test(g, image, information=NIL, file='test:x', **options):
    g.set_image(image, **options)
    run(g, file, information)


def finish(g):
    about(g)
    pop(g)
    g('Store_GetStoreInformation', INFO)


def one_image(g, image, where, *outcome):
    """An image from "test:", or from "store:" in one piece or in more, or with what is known about the file."""
    b = image if isinstance(image, bytes) else image.make()
    assert len(b) <= TABLE - BLOCK, len(b)
    if where in ('store', 'pieces'):
        g.poke(BLOCK, b)
        if where == 'store':
            g('File_SaveFile', *string(g, 'x-rif'), len(b), BLOCK)
        else:
            h = g('IO_FindOutput', *string(g, 'x-rif'))
            g('IO_SBlockWrite', VAR, h, len(b), BLOCK)
            g('IO_CloseStream', h)
    push(g)
    g('Handler_SetEventStatus', 6, 1)
    g.set_outcome(*outcome or (5,))
    if where in ('store', 'pieces'):
        run(g, 'store:x')
    elif where == 'known':
        g.poke(INFO, words([1, 2, len(b), 3]))
        from_test(g, b, INFO)
    else:
        from_test(g, b)
    g('Handler_EventStatus', 6)
    finish(g)
    if where == 'store':
        push(g)
        run(g, 'store:x-rif')
        finish(g)
        g('File_LoadFile', *string(g, 'x-rif'), 2560, BLOCK)
        g('File_DeleteFile', *string(g, 'x-rif'))


WHERE = 'test', 'store', 'pieces', 'known'
HANDLERS = (0,), (1,), (1, 1), (1, 1, 2), (0, 0, 1), (1, 2, 3), (1, 0, 2, 2, 2, 3), (0, 1, 1, 0, 0)
SIZES = 0, 1, 4, 15, 16, 17


def good_images(g):
    for where in WHERE:
        for kind in range(5):
            session(g, one_image, with_everything(kind), where)
        for handlers in HANDLERS:
            for failing in range(5):
                image = with_everything(handlers=handlers, uninitialised=40)
                outcome = 0xF0404E09 if failing == 4 else 9, failing, 0xF0202E05
                session(g, one_image, image, where, *outcome)
        for n in SIZES:
            session(g, one_image, Image(pure=n + 16), where)
            session(g, one_image, Image(write=n), where)
            session(g, one_image, Image(uninitialised=n), where)
            session(g, one_image, Image(read=4 * n + 4), where)
        for n in (100, 140, 144, 148, 152, 156, 160, 164, 168, 200, 1000, 9000, 20000):
            session(g, one_image, Image(uninitialised=n), where)


def bad_image(g, change):
    """An image with something wrong, from each kind of place."""
    for where in 'test', 'store':
        image = with_everything(uninitialised=20)
        b = change(image) or image.make()
        one_image(g, b, where)
        g('Error_GetErrorInformation', BUF + 0x380, 60, VAR + 4, 0xF0404E01)


def set_header(i, value):
    return lambda image: image.header.update({i: value})


def set_link(how, word, i=2):
    return lambda image: image.links.__setitem__(i, (how, word))


def set_module(part, how, word):
    def change(image):
        m = list(image.modules[0])
        m[part] = how, word
        image.modules[0] = tuple(m)

    return change


def add_place(how, section, offset, word):
    return lambda image: image.places.append((how, section, offset, word))


def link_to(how, module, name):
    return lambda image: image.links.append((how, image.named(module, name)))


def place_of(how, module, name):
    return lambda image: image.places.append((how, WRITE, 28, image.named(module, name)))


def changes():
    """Everything that can be wrong with an image."""
    for i, values in {
        0: (0, 0x22331481), 1: (0, 2, 0x50001, 0xFFFF), 2: (0, 2, 4096, 4097), 3: (3, 4, 9), 4: (0, 2, 3), 7: (0, 2), 9: (2,),
        10: (2,), 11: (0, 2, 4, 20, 24), 12: (39, 48, 49, 100), 13: (20, 22, 28, 1000), 14: (0, 33, 48, 49), 15: (1, 50, 0x7FFFFFF0),
        16: (1, 4, 0xFFFFFFFF),
    }.items():  # fmt: skip
        for v in values:
            yield set_header(i, v)
    for cut in (4, 1, 16, 400):
        yield lambda image, cut=cut: image.make()[:-cut]
    for extra in (4, 16, 3):
        yield lambda image, extra=extra: image.make() + bytes(extra)
    for how in range(16):
        yield set_link(how, 1)
        # Links that aren't in the test memory can't be compared.
        for part in (0, 2) if how in (CONSTANT, OF_MODULE, PROCEDURE, DATA) else range(3):
            yield set_module(part, how, 0x10001 if how in (1, 6, 7) else 0)
        yield lambda image, how=how: image.fourth.update({0: how})
    for word in (0, 2, 0xFFFF, 0x20001, 0x7FFF0001):
        yield set_link(OF_MODULE, word)
        yield add_place(OF_MODULE, WRITE, 28, word)
    for how in (PROCEDURE, DATA):
        for word in (6, 7, 8, 9, 0xFFFF, 0x60000, 0x70000, 0x80000, 0xFFFF0000):
            yield set_link(how, word)
        for pair in FIND[:14]:
            yield link_to(how, *pair)
            yield place_of(how, *pair)
    for section, offset in ((PURE, 0), (PURE, 40), (PURE, 44), (PURE, 45), (WRITE, 44), (WRITE, 45), (WRITE, 48), (PURE, -200), (READ, 1)):  # fmt: skip
        for how in (OF_MODULE, WRITE, PROCEDURE):
            yield add_place(how, section, offset, None if offset > 40 or offset < 0 else 1)


def files(g):
    """Files that aren't there, or can't be loaded, and lengths that are wrong."""
    b = Image().make()
    push(g)
    for options in ({'kind': 0}, {'kind': 2}, {'fails': 1}, {'length': 0}, {'length': len(b) - 4}, {'length': len(b) + 16}, {'length': 100}):  # fmt: skip
        from_test(g, b, **options)
        g.poke(INFO, words([1, 2, options.get('length', len(b)), 3]))
        from_test(g, b, INFO, **options)
    for file in ('test:x-abc', 'test:' + 'y' * 170, 'nosuch:x', '', 'store:nosuch', 'store:$'):
        from_test(g, b, file=file)
    finish(g)


def not_enough(g, left, where):
    """There isn't room for some part of what a program needs."""
    image = with_everything(uninitialised=600, handlers=(1, 2)).make()
    if where == 'store':
        g.poke(BLOCK, image)
        g('File_SaveFile', *string(g, 'x-rif'), len(image), BLOCK)
    push(g)
    limit(g, left)
    if where == 'store':
        run(g, 'store:x')
    else:
        from_test(g, image)
    finish(g)


def many_modules(g, count):
    image = Image()
    image.modules *= count
    one_image(g, image, 'test')


def programs_in_programs(g, waiting):
    """One program runs another, which uses what the first has declared."""
    push(g)
    from_test(g, with_everything(handlers=(1, 2), uninitialised=20).make())
    proc(g, 'Mine', 'Mine', procedure(0, 0x77), procedure(1, 0x88))
    proc(g, 'IO', 'SReadByte', procedure(0, 0x99), 0)
    data(g, 'Mine', 'Value', 0xABCDEF)
    push(g)
    image = with_everything(handlers=(1, 1, 3))
    image.links += [(h, image.named('Mine', n)) for h, n in ((PROCEDURE, 'Mine'), (PROCEDURE, 'XMine'), (DATA, 'Value'), (DATA, 'XMine'))]  # fmt: skip
    from_test(g, image.make())
    about(g)
    if waiting:
        g('Handler_SetEventStatus', 6, 2)
        g('Handler_EventHappened', 6)
    pop(g)
    finish(g)
    push(g)
    from_test(g, image.make())
    finish(g)


def by_chance(g, seed):
    """An image with parts of any size, and perhaps something wrong."""
    rnd = random.Random(seed)
    image = Image(rnd.randrange(60), 4 * rnd.randrange(1, 12), rnd.randrange(8, 90), rnd.choice((0, rnd.randrange(400))), seed)  # fmt: skip
    pair = lambda: image.named(*rnd.choice(FIND[:6]))
    word = lambda how: {CONSTANT: 0, OF_MODULE: rnd.randrange(1, count + 1) | rnd.randrange(99) << 16, PROCEDURE: pair()}.get(how) or (pair() if how == DATA else rnd.randrange(64))  # fmt: skip
    count = rnd.randrange(1, 6)
    for _ in range(rnd.randrange(0, 14)):
        how = rnd.randrange(8)
        image.links.append((how, word(how)))
    image.modules = [((rnd.randrange(3, 6), rnd.randrange(40)), (READ, len(image.read) if rnd.randrange(2) else len(image.read) + 4), (PURE, rnd.randrange(40))) for _ in range(count)]  # fmt: skip
    image.entry = rnd.randrange(1, count + 1) | rnd.randrange(40) << 16
    for _ in range(rnd.randrange(12)):
        how, section = rnd.randrange(1, 8), rnd.choice((READ, WRITE))
        room = len(image.read if section == READ else image.write) - 4
        image.places.append((how, section, rnd.randrange(room + 1), word(how)))
    if rnd.randrange(4) == 0:
        rnd.choice(list(changes()))(image)
    b = image.make()
    if len(b) <= TABLE - BLOCK:
        one_image(g, b, rnd.choice(WHERE), rnd.randrange(9), rnd.randrange(5), 0xF0202E05)


PLACE = BUF + 0x380


def dumps(g, wanted, where, place=PLACE, x=''):
    """Dumps a program that has two modules and some store. The file is read back."""
    push(g)
    from_test(g, with_everything(handlers=(1, 2), uninitialised=20).make())
    for size in (12, 40):
        g('Store_Allocate', VAR, size)
    g.poke(PLACE, words(range(0x100, 0x100 + 23)))
    g(f'Dump_{x}Dump', *string(g, where), wanted, place)
    h = g('IO_FindInput', *string(g, where))
    if h is not None and h >> 31 == 0:
        for _ in range(4):
            g('IO_SBlockRead', VAR, h, 512, BLOCK)
        g('IO_CloseStream', h)
    finish(g)


def dump_without_room(g, left):
    push(g)
    from_test(g, with_everything(handlers=(1,)).make())
    limit(g, left)
    g('Dump_Dump', *string(g, 'store:d'), 0x3FF, NIL)
    finish(g)


def every_dump(g):
    for part in range(10):
        session(g, dumps, 1 << part, 'store:d')
    for wanted in (0, 0x3FF, 0x3FE, 0xFFFFFFFF, 0x300, 0x78, 7):
        session(g, dumps, wanted, 'store:d')
        session(g, dumps, wanted, 'store:d', NIL)
    for where in ('null:', 'none:', 'store:', 'no-such-name-is-good'):
        for x in ('', 'X'):
            session(g, dumps, 0x3FF, where, PLACE, x)


def by_hand(g):
    for x in ('', 'X'):
        for i in range(0, len(NAMES), 4):
            session(g, some_names, NAMES[i : i + 4], x)
    for f in (finds, files):
        session(g, f)
    for waiting in range(4):
        session(g, nested, waiting)
    for n in ('PopEnvironment', 'ForEachModule', 'GetProgramInfo'):
        session(g, none_running, n)
    for left in (0, 8, 20, 28, 40, 60, 80, 100, 130):
        session(g, full, left)
    for pair in (
        ('Store', 'New'),
        ('IO', 'Mine'),
        ('No', 'a'),
        ('', 'a'),
        ('IO', ''),
        ('IO', 'a\x01'),
    ):
        session(g, panos_data, *pair)
    session(g, panos_data_full)
    good_images(g)
    for change in changes():
        session(g, bad_image, change)
    for left in (0, 100, 300, 600, 700, 760, 800, 900, 1200, 1300, 1400, 1500):
        for where in ('test', 'store'):
            session(g, not_enough, left, where)
    for count in (2, 60, 63, 64, 65, 70):
        session(g, many_modules, count)
    for waiting in range(2):
        session(g, programs_in_programs, waiting)
    every_dump(g)
    for left in range(0, 1200, 60):
        session(g, dump_without_room, left)


STOPS = (
    file_original.STOPS
    | handler_original.STOPS
    | {
        RUN_PROGRAM: 'run program',
        KEEP_STACK: 'keep stack',
        CODE_ADDRESS: 'code address',
        DUMP_STACK: 'dump stack',
        VISIT_MODULE - BASE: 'visit module',
    }
)
for a in [a for a, n in STOPS.items() if n in ('information', 'load', 'check')]:
    del STOPS[a]  # these are Acorn's again


def one_part(arguments, part, parts):
    with acorn(arguments[0], STOPS) as p:
        p.limit = 5
        p.writable = {f'R{i}' for i in range(8)} | {'FP', 'SP', 'SB', 'MOD', 'PC', 'PSR'}
        g = LoaderRig(p, part, parts)
        start_modules(p)
        p.call(21, 0x6D8A)
        p.call(31, 0xC7D3)
        p.call(19, 0x4776)
        by_hand(g)
        for i in range(400):
            session(g, by_chance, 1900 + i)
        calls_original.start(g)
    return g.lines


def main():
    started = time.time()
    path, lines = error_original.run_parts(__file__, one_part, 2)
    name = 'loader_original.py'
    error_original.write_calls(path, 'loader_calls', name, lines)
    names = [*SETTINGS, *LOADER, 'LOADER_END']
    error_original.write_names(path.with_name('loader_names.h'), name, 'P_STORE_DEVICE_END', names)
    error_original.report(lines, started, LOADER)


if __name__ == '__main__':
    main()
