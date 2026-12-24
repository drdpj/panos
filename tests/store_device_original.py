"""Run Acorn's own device "store:" (Panos 1.40) in Beebium, and save what each call does.

usage: store_device_original.py PanData store_device_vectors.h [PARTS]     it also writes store_device_names.h beside it
See io_original.py and file_original.py. The calls are those of File and IO, and nothing of the device is replaced.

One number is changed: a file whose length isn't known gets 400 bytes at a time, and not 16400, as the tests have only
10 KB for the heap. store_device_tests.c does the same.
"""

import itertools
import random
import struct
import time

import calls_original
import error_original
import file_original
from acorn import BASE, MODS, acorn
from calls_original import BUF, HEAP_END, INFO, VAR, Over
from error_original import NIL, start_modules, string
from file_original import DATE, NAME2, OUTPUT, FileRig

MODULE, CODE_START, DRIVER, STREAM = 48, 0x16534, 0x158A4, 0x161F6
EXTENT_SIZE_AT, EXTENT_SIZE = 0x15169, 400
DEVICE_NAME = 0x5700  # this isn't in the memory that is compared
OPEN_FILES = 28  # where the module has the address of its table
BLOCK = BUF + 0x400  # 3 KB, to the end of the memory


class StoreRig(FileRig):
    """Adds the start of the device to FileRig."""

    procedures = FileRig.procedures | {'StoreDevice_Start': (34, 0xDF20, 1)}

    def __init__(s, p, part, parts):
        super().__init__(p, part, parts)
        module = p.r.mods[MODULE - 1]
        s.variables = module['sb'] + BASE
        code = lambda a: MODS + 16 * (MODULE - 1) | (a - module['code']) << 16
        s.store_driver, s.store_stream = code(DRIVER), code(STREAM)
        s.codes |= {s.store_driver: 0x0ACE0000 + 18, s.store_stream: 0x0ACE0000 + 19}
        assert p.image[EXTENT_SIZE_AT : EXTENT_SIZE_AT + 2] == b'\xbf\xf0'
        p.bus.write(BASE + EXTENT_SIZE_AT, (0x10000 - EXTENT_SIZE).to_bytes(2, 'big'))
        p.bus.write(DEVICE_NAME, b'store\0')

    def real_arguments(s, n, args):
        if n == 'StoreDevice_Start':
            if args[0]:
                s.p.call(MODULE, CODE_START)
            return DEVICE_NAME, 5, s.store_driver
        return super().real_arguments(n, args)

    def clear_unset(s, n, args, text):
        super(FileRig, s).clear_unset(
            n, args, text
        )  # the driver doesn't set all of a device's type

    def never_ends(s, stream, wanted):
        """Would reading so much go on for ever? store_device_stream.c says when that is."""
        (procedure,), (number,) = s.words(stream + 8, 1), s.words(stream + 60, 1)
        if procedure != s.store_stream:
            return False
        table = s.words(s.variables + OPEN_FILES, 1)[0] + 20 * (number - 1)
        _, mode, file, offset, length = s.words(table, 5)
        (extent,), room = s.words(file + 52, 1), 0
        while extent != NIL:
            _, high, _, extent = s.words(extent, 4)
            room += high + 1
        return mode == 2 and wanted > 0 and offset + wanted > length and max(offset, length) < room

    def __call__(s, n, *args):
        if n == 'IO_SBlockRead' and s.never_ends(args[1], args[2]):
            return 0
        return super().__call__(n, *args)


# ---- Sessions ----

FINDS = 'Input', 'Output', 'Update'
NOW = 0x9ED45A5D80  # a time in 1986, in hundredths of a second


def begin(g, now=NOW):
    error_original.start(g, size=256)
    g.set_now(now)
    for name, value in {'Context$s': 'store:$.', 'Context$d': 's:Dir.'}.items():
        error_original.set_global(g, name, value)
    g('IO_Initialise')
    g('StoreDevice_Start', 1)
    g('IO_AddDevice', *string(g, ''))  # Panos needs it to find the default device
    g('File_SetWorkingDirectory', *string(g, 'store:$'))


def session(g, f, *arguments, **options):
    if g.mine():
        try:
            begin(g, **options)
            f(g, *arguments)
        except Over:
            pass


def fill(g, length, seed=7):
    g.poke(BLOCK, bytes((i * seed + (i >> 8)) & 255 for i in range(length)))


def save(g, name, length=5, seed=7):
    fill(g, length, seed)
    return g('File_SaveFile', *string(g, name), length, BLOCK)


def load(g, name, room=3000):
    fill(g, 1200, 0)
    return g('File_LoadFile', *string(g, name), room, BLOCK)


def look(g, name):
    g('File_GetFileInformation', INFO, DATE, *string(g, name))


def set_attributes(g, name, attributes, seed=1):
    v = [seed * x & 0xFFFFFFFF for x in (0x11223344, 0x55667788, 0, 0, 0x3579BD, 0x12)]
    v[2], v[3] = 0x999, attributes
    g.poke(INFO, struct.pack('<4I', *v[:4]))
    g.poke(DATE, struct.pack('<2I', *v[4:]))
    g('File_SetFileInformation', *string(g, name), INFO, DATE)


def rename(g, old, new):
    return g('File_RenameFile', *string(g, old), *string(g, new, NAME2))


def list_all(g, *names):
    """What files there are."""
    for name in names or ('...', '*'):
        g('File_ExpandWithInfo', *string(g, name), 0, 0, 0)


def make_tree(g):
    for d in 'Dir', 'Dir.Sub', 'Dir.Sub.Low', 'Empty':
        g('File_CreateDirectory', *string(g, d))
    for i, f in enumerate(('a', 'Dir.a', 'Dir.b', 'Dir.Sub.c-mod', 'Dir.Sub.Low.d', 'Zoo-mod')):
        save(g, f, 3 * i + 1)


def current(g):
    g('File_GetWorkingDirectory', OUTPUT, 60, VAR)


NAMES = """a b new new-mod c-mod Dir dir DIR.A Dir.new Dir.Sub Dir.Sub.c-mod Dir.Sub.C-MOD Dir.Sub.nosuch Dir.nosuch.x a.x $ & @ ^ $.a &.a &.$ &.$.a
    @.a @.Dir.b ^.a Dir.^.a Dir.Sub.^.^.a Dir.Sub.^.b Dir.Sub.^.^.^.^.a $.Dir.^ $.^ $.^.a &.Dir.^.a &.^ Empty Empty.x Dir- a- a-- c- $.Dir- store:a
    store: store:$ s:a s:Dir.b d:a d:Sub d: STORE:$.Dir.b store#1:a store:$.Dir.Sub.Low.d fifteenletters1 sixteenletters12 Dir.sixteenletters12
    Zoo-mod Zoo zoo-MOD a..b .a a. Dir.^b Dir.a^ a.^.b :0.a store::0.$.a Dir.Sub.Low.^.^.Sub.c-mod Dir.Sub.Low.^.^.^.a nosuch.^.a""".split()  # fmt: skip
NAMES += ['', '$.' + 'x' * 118, '$.' + 'x' * 121, '$.' + 'x' * 122, '$.' + 'x' * 130, '$.Dir.' + '^.Dir.' * 18 + 'a',
          'Dir.' + '^.Dir.' * 20 + 'b']  # fmt: skip


def one_name(g, name, directory):
    make_tree(g)
    g('File_SetWorkingDirectory', *string(g, directory))
    current(g)
    g('File_PhysicalFileName', OUTPUT, 30, VAR, OUTPUT + 0x40, 150, VAR + 4, *string(g, name))
    g('IO_FullDeviceType', INFO, *string(g, name))
    look(g, name)
    load(g, name)
    g('File_StoreFileAddress', VAR + 4, VAR, *string(g, name))
    g('File_CreateFile', *string(g, name), 9)
    g('File_CreateDirectory', *string(g, name))
    look(g, name)
    save(g, name, 20)
    load(g, name)
    set_attributes(g, name, 0x33)
    look(g, name)
    g('File_Touch', *string(g, name))
    g('File_DeleteFile', *string(g, name))
    set_attributes(g, name, 0x3B)
    g('File_DeleteFile', *string(g, name))
    g('File_SetWorkingDirectory', *string(g, name))
    current(g)
    g('File_PhysicalDirReadWithInfo', *string(g, name), 0, 0)
    g('File_DeleteFile', *string(g, name))
    g('File_Logon', *string(g, name), *string(g, 'me', NAME2))
    g('File_Logoff', *string(g, name), *string(g, 'me', NAME2))


RENAMES = """a b A new-mod Dir.b Dir.new-mod Dir.Sub.c-mod Dir Dir.Sub Dir.Sub.Low Empty Empty.x Dir.Sub.Low.in $ $.a $.Dir.a nosuch nosuch.x a.x
    fifteenletters1 sixteenletters12 seventeenletters3 Dir.seventeenletters3 Low-x ^.b @ test:x""".split()  # fmt: skip


def renames(g, old, news, directory, unlocked):
    """Renames a file to each of these, and back. The memory that is compared has every file's record."""
    make_tree(g)
    g('File_SetWorkingDirectory', *string(g, directory))
    if unlocked:
        for name in 'Dir', 'Dir.Sub', 'Dir.Sub.Low', 'Empty':
            set_attributes(g, '$.' + name, 3)
    for new in news:
        if rename(g, old, new) is not None:
            current(g)
            look(g, new)
            rename(g, new, old)
    list_all(g, '$...')
    save(g, 'after')
    for name in (old, news[-1]):
        g('File_DeleteFile', *string(g, name))


def every_rename(g):
    for old in RENAMES:
        # These can stop the program, or lose the files of the ones after them.
        alone = [
            n for n in RENAMES if n.startswith((old + '.', '$.' + old + '.')) or 'seventeen' in n
        ]
        others = [n for n in RENAMES if n not in alone]
        for news in [[n] for n in alone] + [others[i : i + 6] for i in range(0, len(others), 6)]:
            session(g, renames, old, news, '$', True)


def attributes(g, first):
    """What can be done with each of these."""
    for value in range(first, first + 8):
        for f in (
            lambda n: load(g, n),
            lambda n: save(g, n),
            lambda n: rename(g, n, 'Other'),
            lambda n: g('File_DeleteFile', *string(g, n)),
            *(lambda n, m=m: open_and_close(g, m, n) for m in FINDS),
        ):
            save(g, 'Name', 4)
            set_attributes(g, 'Name', value, value + 1)
            look(g, 'Name')
            f('NAME')
            look(g, 'Name')
            for n in 'Name', 'Other':
                set_attributes(g, n, 3)
                g('File_DeleteFile', *string(g, n))
    for value in (1 << i for i in range(4, 32)):
        save(g, 'Name', 4)
        set_attributes(g, 'Name', value | 3, value)
        look(g, 'Name')
        set_attributes(g, '$', value)
        look(g, '$')
        g('File_SetDateStamp', *string(g, 'Name'), DATE)
        g('File_GetDateStamp', DATE, *string(g, 'Name'))


def open_and_close(g, find, name):
    h = g(f'IO_Find{find}', *string(g, name))
    if h:
        g('IO_CloseStream', h)


# ---- Streams ----

LENGTHS = 0, 1, 5, 383, 384, 385, 767, 768, 769, 1200


def place(g, h):
    g('IO_GetFileOffset', VAR, h)
    g('IO_BytesOutstanding', VAR, h)


def every_function(g, find, length):
    save(g, 'File', length)
    h = g(f'IO_Find{find}', *string(g, 'file'))
    g('IO_StreamType', INFO, h)
    g('IO_FullStreamType', INFO, h)
    place(g, h)
    for n in ('SCurrentByte', 'SReadByte', 'SReadByte', 'EndOfFile'):
        g(f'IO_{n}', h)
    place(g, h)
    for c in b'abc':
        g('IO_SWriteByte', h, c)
    place(g, h)
    g('IO_SFlushOutput', h)
    for n in (0, 5, 377, 384, 385, 900):
        g('IO_SBlockRead', VAR, h, n, BLOCK)
        place(g, h)
    g('IO_EndOfFile', h)
    for n in (0, 5, 377, 384, 385, 900):
        g('IO_SBlockWrite', VAR, h, n, BLOCK)
        place(g, h)
    g('IO_CloseStream', h)
    look(g, 'File')
    load(g, 'File')
    g('File_StoreFileAddress', VAR + 4, VAR, *string(g, 'File'))


def offsets(g, find, length):
    save(g, 'File', length)
    h = g(f'IO_Find{find}', *string(g, 'File'))
    places = {0, 1, 3, 382, 383, 384, 385, 767, 768, length // 2, max(length - 1, 0), length}
    for n in (*sorted(places), *sorted(places, reverse=True), length + 1, length + 700, 5):
        g('IO_SetFileOffset', h, n)
        place(g, h)
        g('IO_SReadByte', h)
        g('IO_EndOfFile', h)
        g('IO_SWriteByte', h, n & 255)
        g('IO_SBlockRead', VAR, h, 40, BLOCK)
    g('IO_CloseStream', h)
    load(g, 'File')


def write_file(g, name, *blocks):
    h = g('IO_FindOutput', *string(g, name))
    for n in blocks:
        if h:
            fill(g, n, n)
            g('IO_SBlockWrite', VAR, h, n, BLOCK)
    if h:
        g('IO_CloseStream', h)


def in_pieces(g, blocks):
    """Files that are more than one extent long, and what is left at the end of the last."""
    write_file(g, 'first', *blocks)
    write_file(g, 'second', 9)
    for name in 'first', 'second':
        look(g, name)
        load(g, name)
        load(g, name, sum(blocks))
        load(g, name, max(sum(blocks) - 1, 0))
        g('File_StoreFileAddress', VAR + 4, VAR, *string(g, name))
        h = g('IO_FindInput', *string(g, name))
        while g('IO_SBlockRead', VAR, h, 100, BLOCK) is not None:
            pass
        place(g, h)
        g('IO_CloseStream', h)
        h = g('IO_FindUpdate', *string(g, name))
        g('IO_SetFileOffset', h, sum(blocks) // 2)
        g('IO_SBlockWrite', VAR, h, 420, BLOCK)
        g('IO_CloseStream', h)
        load(g, name)
    save(g, 'third', 33)
    for name in 'first', 'second', 'third':
        g('File_DeleteFile', *string(g, name))


def two_streams(g, first, second):
    """The same file, more than once."""
    save(g, 'File', 30)
    a = g(f'IO_Find{first}', *string(g, 'File'))
    if second == 'Output' or first == 'Output':
        second = 'Input' if first == 'Output' else 'Update'
    b = g(f'IO_Find{second}', *string(g, 'File'))
    for h in (a, b, a, b):
        if h:
            g('IO_SReadByte', h)
            g('IO_SWriteByte', h, 65)
            place(g, h)
    for h in (a, b):
        if h:
            g('IO_CloseStream', h)
    load(g, 'File')


def many_open(g, find):
    names = [f'f{i}' for i in range(12)]
    for n in names:
        save(g, n, 3)
    streams = [g(f'IO_Find{find}', *string(g, n)) for n in names]
    for n in ('new', 'f1'):
        g('File_CreateFile', *string(g, n), 10)
        load(g, n)
        g('File_DeleteFile', *string(g, 'new'))
    g('IO_CloseStream', streams[4])
    streams[4] = g(f'IO_Find{find}', *string(g, 'f11'))
    for h in streams:
        if h:
            g('IO_SReadByte', h)
            g('IO_CloseStream', h)


def many_directories(g, order):
    """More than one section of them, which are given back in different orders."""
    names = [f'd{i}' for i in range(23)]
    for n in names:
        g('File_CreateDirectory', *string(g, n))
    for n in random.Random(order).sample(names, len(names)) if order else names:
        set_attributes(g, n, 0)
        g('File_DeleteFile', *string(g, n))
        if n in ('d3', 'd12', 'd20'):
            g('File_CreateDirectory', *string(g, n + 'x'))
    list_all(g)


def full(g, left):
    make_tree(g)
    g('Store_SetHeapEnd', g.words(g.sb + HEAP_END, 1)[0] + left)
    save(g, 'large', 200)
    h = g('IO_FindOutput', *string(g, 'x'))
    for n in (3, 100, 300, 300):
        if h:
            g('IO_SBlockWrite', VAR, h, n, BLOCK)
            g('IO_SWriteByte', h, 1)
            place(g, h)
    if h:
        g('IO_CloseStream', h)
    g('File_CreateFile', *string(g, 'y'), 60)
    for i in range(8):
        g('File_CreateDirectory', *string(g, f'e{i}'))
    g('File_PhysicalDirReadWithInfo', *string(g, '$'), 0, 0)


def no_room(g, left):
    """How much is left for the first piece of a file changes by a few bytes at a time."""
    g('Store_SetHeapEnd', g.words(g.sb + HEAP_END, 1)[0] + left)
    h = g('IO_FindOutput', *string(g, 'x'))
    if h:
        g('IO_SBlockWrite', VAR, h, 2, BLOCK)
        g('IO_CloseStream', h)
    g('File_CreateFile', *string(g, 'y'), 4)


def current_directory(g, directory, *names):
    """Neither the current directory nor those that it is in can be deleted or renamed. "Di" isn't one of those."""
    make_tree(g)
    g('File_CreateDirectory', *string(g, '$.Di'))
    g('File_CreateDirectory', *string(g, 'Dir.Su'))
    for name in 'Di', 'Dir', 'Dir.Su', 'Dir.Sub', 'Dir.Sub.Low', 'Dir.Sub.Low.d', 'Empty':
        set_attributes(g, name, 3)
    g('File_DeleteFile', *string(g, 'Dir.Sub.Low.d'))
    g('File_SetWorkingDirectory', *string(g, directory))
    for name in names:
        g('File_DeleteFile', *string(g, name))
        rename(g, name, '$.moved')
        look(g, name)
    current(g)


def far_away(g):
    save(g, 'File', 10)
    h = g('IO_FindUpdate', *string(g, 'File'))
    for n in (100000, 0x7FFFFFFF, 0xFFFFFFFF, 2):
        g('IO_SetFileOffset', h, n)
        place(g, h)
        g('IO_SWriteByte', h, 1)
        g('IO_SBlockWrite', VAR, h, 5, BLOCK)
    g('IO_CloseStream', h)
    look(g, 'File')


def removed(g):
    make_tree(g)
    g('IO_RemoveDevice', *string(g, 'store'))
    look(g, 'store:a')
    g('StoreDevice_Start', 0)  # the old files are still in the store, but can't be found
    look(g, 'store:a')
    save(g, 'store:b')
    list_all(g, 'store:*')


def no_clock(g):
    g('File_CreateDirectory', *string(g, 'Dir'))
    save(g, 'Dir.a')
    g('File_CreateFile', *string(g, 'b'), 3)
    g('File_Touch', *string(g, 'b'))
    list_all(g)


def visits(g):
    make_tree(g)
    for n in 'File_PhysicalDirRead', 'File_PhysicalDirReadWithInfo':
        for ending in 0, 1, 0x100:
            for name in '$', 'Dir', 'Empty', 'a', 'nosuch':
                g(n, *string(g, name), 0, ending)
                g.set_event(0)
    for name in 'Dir.*', '*', '...', '...*-mod', 'D*.S*.*', '...a', '*.*':
        list_all(g, name)
        g('File_InitDirRead', VAR, *string(g, 'Dir'), 1, 0, *string(g, '', NAME2))
        g('File_EndDirRead', g.words(VAR, 1)[0])


def by_chance(g, rnd):
    names = 'a b c-mod Dir D2 Dir.a Dir.b Dir.D3 Dir.D3.x D2.y D2.b ^.a $.Dir.b @.c-mod'.split()
    streams, busy = [], set()
    for _ in range(45):
        name, k = rnd.choice(names), rnd.randrange(14)
        if k < 2:
            if not busy:
                save(g, name, rnd.choice((0, 1, 20, 200, 384, 500)), rnd.randrange(1, 9))
        elif k == 2:
            g('File_CreateDirectory', *string(g, name))
        elif (
            k == 3 and not busy
        ):  # store_device_driver.c says what is wrong with loading an open file
            load(g, name, rnd.choice((0, 100, 3000)))
        elif k == 4 and not busy:
            g('File_DeleteFile', *string(g, name))
        elif k == 5:
            set_attributes(g, name, rnd.choice((3, 3, 3, 3, 0, 1, 2, 11)), rnd.randrange(9))
        elif k == 6:
            rename(g, name, rnd.choice(names))
        elif k == 7:
            g('File_SetWorkingDirectory', *string(g, rnd.choice(('$', 'Dir', 'Dir.D3', '^', name))))
            current(g)
        elif k == 8:
            g('File_PhysicalDirReadWithInfo', *string(g, name), 0, 0)
        elif k == 9 and len(streams) < 3:
            find = rnd.choice(('Input', 'Update') if busy else FINDS)
            h = g(f'IO_Find{find}', *string(g, name))
            if h:
                streams.append(h)
                busy.add(h)
        elif streams:
            h = rnd.choice(streams)
            n = rnd.choice((0, 1, 9, 150, 383, 384, 400))
            if k == 10:
                g('IO_SBlockRead', VAR, h, n, BLOCK)
            elif k == 11:
                g('IO_SBlockWrite', VAR, h, n, BLOCK + rnd.randrange(30))
            elif k == 12:
                g('IO_SetFileOffset', h, n)
                g('IO_SReadByte', h)
                g('IO_SWriteByte', h, n & 255)
            else:
                g('IO_CloseStream', h)
                streams.remove(h)
                busy.discard(h)
            place(g, h)
    for h in streams:
        g('IO_CloseStream', h)
    list_all(g, '*')


def by_hand(g):
    for name in NAMES:
        session(g, one_name, name, 'Dir.Sub')
        if not name.startswith(('$', '&', 's')):  # those mean the same in every directory
            session(g, one_name, name, '$')
    every_rename(g)
    olds = 'a', '$.Dir', '$.Dir.Sub', '$.Dir.Sub.Low', '$.Empty'
    for old, directory in itertools.product(olds, ('Dir', 'Dir.Sub', 'DIR.sub.low')):
        for unlocked in False, True:
            session(g, renames, old, ('new', '$.new', '^.new', '$'), directory, unlocked)
    for first in 0, 8:
        session(g, attributes, first)
    for find in FINDS:
        for length in LENGTHS:
            session(g, every_function, find, length)
            session(g, offsets, find, length)
        for second in FINDS:
            session(g, two_streams, find, second)
        session(g, many_open, find)
    for blocks in (
        (),
        (0,),
        (5,),
        (300,),
        (353,),
        (354,),
        (355,),
        (384,),
        (385,),
        (384, 1),
        (200, 200, 200),
        (900,),
        (384, 354),
        (768, 40, 700),
    ):
        session(g, in_pieces, blocks)
    for order in range(6):
        session(g, many_directories, order)
    for left in (
        0,
        20,
        40,
        64,
        70,
        80,
        90,
        100,
        130,
        150,
        200,
        220,
        260,
        300,
        400,
        500,
        600,
        700,
        1000,
    ):
        session(g, full, left)
    for left in range(0, 240, 4):
        session(g, no_room, left)
    for directory in 'Dir.Sub.Low', 'dir.sub.LOW', 'Empty', 'Dir.Sub', '$':
        session(
            g,
            current_directory,
            directory,
            '@',
            '$.Empty',
            '$.Dir.Sub.Low',
            '^.Low',
            '$.Dir.Su',
            '$.Di',
            '$.Dir.Sub',
            '^',
            '$.Dir',
        )
    for f in far_away, removed, visits:
        session(g, f)
    session(g, no_clock, now=0)


def one_part(arguments, part, parts):
    with acorn(arguments[0], file_original.STOPS) as p:
        p.limit = 5
        p.writable = {f'R{i}' for i in range(8)} | {'FP', 'SP', 'SB', 'MOD', 'PC', 'PSR'}
        g = StoreRig(p, part, parts)
        start_modules(p)
        p.call(21, 0x6D8A)
        by_hand(g)
        for i in range(80):
            session(g, by_chance, random.Random(1987 + i))
        calls_original.start(g)
    return g.lines


def main():
    started = time.time()
    path, lines = error_original.run_parts(__file__, one_part, 2)
    name = 'store_device_original.py'
    error_original.write_calls(path, 'store_device_calls', name, lines)
    names = ['StoreDevice_Start', 'STORE_DEVICE_END']
    error_original.write_names(path.with_name('store_device_names.h'), name, 'P_COMMAND_END', names)
    error_original.report(lines, started, ['StoreDevice_Start'])


if __name__ == '__main__':
    main()
