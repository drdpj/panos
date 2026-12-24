"""Run Acorn's own File and Wild (Panos 1.40) in Beebium, and save what each call does.

usage: file_original.py PanData file_vectors.h [PARTS]     it also writes file_names.h beside it
See acorn.py, calls_original.py, error_original.py and io_original.py. IO is Acorn's too.

There are two devices, "test:" and "flat:". Python answers for their driver, from a list of files that never
change. calls_tree.c does the same for the C, and says how the devices differ and what a '!' in a path does.
"""

import pathlib
import random
import struct
import subprocess
import tempfile
import time

import calls_original
import error_original
import io_original
from acorn import BASE, MODS, STACK, acorn
from calls_original import BUF, HEAP_END, INFO, VAR, Over
from error_original import NIL, start_modules, string, table
from io_original import TEST_ERROR, TEST_MODULE, IORig

FILE = table("""File_Logon 21 4ac1 4,File_Logoff 21 4ada 4,File_SetWorkingDirectory 21 4af3 2,
    File_GetWorkingDirectory 21 4b1b 3,File_CreateFile 21 4b5b 3,File_CreateDirectory 21 4b82 2,
    File_DeleteFile 21 4bce 2,File_RenameFile 21 4be4 4,File_LoadFile 21 4ca1 4,File_SaveFile 21 4ccd 4,
    File_GetFileInformation 21 4d4c 4,File_SetFileInformation 21 4d63 4,File_SetDateStamp 21 4da7 3,
    File_GetDateStamp 21 4de4 3,File_Touch 21 4e05 2,File_PhysicalDirRead 21 4eca 4,
    File_PhysicalDirReadWithInfo 21 4f9f 4,File_PhysicalFileName 21 50eb 8,File_StoreFileAddress 21 5110 4,
    File_InitDirRead 21 5c77 7,File_GetDirEntry 21 5fa8 6,File_EndDirRead 21 6033 1,File_Expand 21 6636 5,
    File_ExpandWithInfo 21 6669 5,File_FileReplace 21 6ae9 9,File_IsWild 21 6d21 2,File_CheckName 21 47f0 3,
    File_XLogon 54 16f1c 4,File_XLogoff 54 16f3d 4,File_XSetWorkingDirectory 54 16f5e 2,
    File_XGetWorkingDirectory 54 16f79 2,File_XCreateFile 54 16f9a 3,File_XCreateDirectory 54 16fb8 2,
    File_XDeleteFile 54 16fd3 2,File_XRenameFile 54 16fee 4,File_XLoadFile 54 1700f 4,File_XSaveFile 54 17030 4,
    File_XGetFileInformation 54 17051 4,File_XSetFileInformation 54 17074 4,File_XSetDateStamp 54 17097 3,
    File_XGetDateStamp 54 170b5 3,File_XTouch 54 170d3 2,File_XPhysicalFileName 54 17134 7,
    File_XStoreFileAddress 54 17165 3,File_XInitDirRead 54 1718a 7,File_XGetDirEntry 54 171b7 5,
    File_XEndDirRead 54 171e1 1,File_XFileReplace 54 17245 8,
    Wild_Match 49 1669f 5,Wild_XMatch 49 166cc 4,Wild_Replace 49 166f3 9,Wild_XReplace 49 168f0 8""")
NO_RESULT = {
    f'File_X{n}'
    for n in """Logon Logoff SetWorkingDirectory CreateFile CreateDirectory DeleteFile RenameFile LoadFile SaveFile
        SetDateStamp GetDateStamp Touch EndDirRead""".split()
}
# Those that are given a visitor, and whether it wants information.
VISITORS = {
    'File_PhysicalDirRead': 0,
    'File_Expand': 0,
    'File_PhysicalDirReadWithInfo': 1,
    'File_ExpandWithInfo': 1,
}
VISIT, VISIT_INFORMATION = 0x5320, 0x5330
NESTED, NESTED_DESC, NESTED_VAR = 0x4200, 0x4110, 0x5500
MOST_FILES = 24  # in one directory
STORAGE_ALLOCATE = 10, 0x1CB0
NOT_FOUND, NO_ROOM, ESCAPED = 0xF0F0FE03, 0xF0303E0C, 0xF0303E17


# ---- The files ----


def tree():
    """Paths as the disc has them, and what is known of each: the kind, two addresses, length, attributes and date."""
    paths = """$/ $.work/ $.work.a $.work.b $.work._mod/ $.work._mod.Hello $.work._mod.help $.work._mod.zed $.work._def/
        $.work._def.Hello $.work.Zoo $.work.apple $.work.Banana $.work.sub/ $.work.sub.a $.work.sub.deep/
        $.work.sub.deep.Hello $.work.sub.deep._mod/ $.work.sub.deep._mod.Hello $.work.sub._mod/ $.work.sub._mod.inner
        $.work.sub.deep.lower/ $.work.sub.deep.lower.a $.work.empty/ $.Hello $._mod/ $._mod.Hello $._mod.old
        $._text/ $._text.notes $._a/ $._a.b $.tenletters $.nolist!n/ $.noname!q/ $.bad!j $._mod!n/ $.part/ $.part.x $.part._mod!n/
        $.one/ $.one.two/ $.one.two.three/ $.one.two.three.four $.one.two.three._mod/ $.one.two.three._mod.five""".split()
    rnd, rows = random.Random(1986), []
    for p in paths:
        directory = p.endswith('/')
        words = [
            1 + directory,
            *(rnd.randrange(1 << 32) for _ in range(2)),
            rnd.randrange(1 << 20),
            rnd.randrange(256),
        ]
        rows.append((p.rstrip('/'), [*words, *(rnd.randrange(1 << 32) for _ in range(2))]))
    # In a directory that keeps names as they are.
    for name in 'x-mod Hello-mod hello-MOD x-text -mod xmod a-b long-extn y'.split():
        rows.append(('$.flat.' + name, [1, 1, 2, 3, 4, 5, 6]))
    rows.append(('$.flat', [2, 0, 0, 0, 0, 0, 0]))
    return rows


def assemble_allocations():
    """Calls of Storage.Allocate one after another, for 48 bytes each. The last ones are used for fewer."""
    calls = f"        .org H'{NESTED:X}\n" + ''.join(
        f'        MOVZBD 48, TOS\n        ADDR @H\'{NESTED_VAR + 4 * i:X}, TOS\n        CXPD @H\'{NESTED_DESC:X}\n'
        for i in range(MOST_FILES)
    )
    with tempfile.TemporaryDirectory() as d:
        a = pathlib.Path(d) / 's.s'
        a.write_text(calls)
        command = ['panasm', 'asm', str(a), '-o', str(a.with_suffix('.bin')), '--no-inf']
        subprocess.run(command, check=True, capture_output=True)
        return a.with_suffix('.bin').read_bytes()


def parent_and_name(path):
    parent, _, name = path.rpartition('.')
    return parent, name


def whole_path(name, data, flat):
    path = data if data[:1] == '$' else '$.' + data if data else '$'
    if flat:
        return path
    directory, last = parent_and_name(path)
    if '-' in last:
        base, _, extension = last.partition('-')
        last = f'_{extension}.{base}' if extension else base
        path = f'{directory}.{last}' if directory else last
    return path


class FileRig(IORig):
    """Adds the calls of File to IORig, and a driver with files."""

    procedures = IORig.procedures | FILE
    no_result = IORig.no_result | NO_RESULT

    def __init__(s, p, part, parts):
        super().__init__(p, part, parts)
        for a in (0x4D4C, 0x4CA1, 0x47F0):  # these are Acorn's again
            p.bus.write(BASE + a, p.image[a : a + 3])
        p.bus.write(VISIT, bytes((0xA2, 0x32, 12)))
        p.bus.write(VISIT_INFORMATION, bytes((0xA2, 0x32, 16)))
        code = assemble_allocations()
        s.allocation_size = len(code) // MOST_FILES
        s.allocated = NESTED + s.allocation_size * MOST_FILES
        p.bus.write(NESTED, code)
        p.stops[s.allocated] = 'nested'
        p.c.debugger.add_breakpoint(s.allocated, stop_counterpart=True)
        module = MODS + 16 * TEST_MODULE
        s.visitors = [module | (a - io_original.DRIVER) << 16 for a in (VISIT, VISIT_INFORMATION)]
        s.handler = p.r.mods[31]['sb'] + BASE
        s.tree = tree()
        p.hooks |= {'visit': s.visit, 'visit information': s.visit_information}

    # ---- The hooks ----

    def allocate(s, count):
        """Calls Acorn's own Storage while the driver is running, once for each file."""
        p, before = s.p, dict(s.p.regs)
        module, at = STORAGE_ALLOCATE
        sp = before['SP'] - 256  # what Acorn's code has on the stack stays as it is
        s.p.bus.write(
            NESTED_DESC,
            struct.pack('<HH', MODS + 16 * (module - 1), at - p.r.mods[module - 1]['code']),
        )
        p.c.cpu.update(PC=s.allocated - count * s.allocation_size, SP=sp)
        how = p._run(at)
        assert how == 'nested', how
        p.c.cpu.update(**{k: v for k, v in before.items() if k in p.writable})
        p.regs = before
        return s.words(NESTED_VAR + 4 * (MOST_FILES - count), count)

    def find(s, path):
        return next((v for p, v in s.tree if p.lower() == path.lower()), None)

    def list_files(s, path):
        """Returns the list, and the result for the driver."""
        first, files = NIL, []
        for p, v in s.tree:
            parent, name = parent_and_name(p)
            if parent and parent.lower() == path.lower():
                files.append((name, v))
        for node, (name, v) in zip(s.allocate(len(files)) if files else (), files):
            if node == NIL:
                return first, NO_ROOM
            kind, load, execute, length, attributes, *date = v
            fixed = struct.pack('<I15sx', first, name.encode())
            s.p.bus.write(
                node,
                fixed + struct.pack('<7I', kind == 2, load, execute, length, attributes, *date),
            )
            first = node
        return first, 0

    def give_text(s, text, parameter):
        address, count = s.words(parameter, 2)
        s.p.bus.write(address, (text.encode() + b'\0')[:count])
        s.put_words(parameter + 4, len(text))

    def test_driver(s, _):
        function, name, name_count, data, data_count, parameter = s.arguments(6)
        name, data = s.text(name, name_count), s.text(data, data_count)
        s.note(bytes((ord('D'), function)) + name + b'|' + data + b'|')
        count = {3: 2, 4: 2, 5: 1, 6: 1}.get(function, 0)
        s.note(s.read(parameter, 4 * count) if count else b'')
        if function == 8:
            s.note(s.text(*s.words(parameter, 2)) + b'|')
        if function == 10:
            s.note(s.read(parameter + 4, 24))
        if b'!' in data and data.partition(b'!')[2][:1] == bytes((ord('a') + function,)):
            return s.leave(TEST_ERROR)
        name, data = name.decode('latin1'), data.decode('latin1')
        flat = name[:1] in ('f', 'F')
        s.leave(s.driver_function(function, name, whole_path(name, data, flat), flat, parameter))

    def driver_function(s, function, name, path, flat, parameter):
        found = s.find(path)
        if function == 9:
            if not found:
                return NOT_FOUND
            kind, load, execute, length, attributes, *date = found
            s.put_words(parameter, kind, length, attributes, *date, load, execute)
            return 0
        if function == 13:
            if not found or found[0] != 2:
                return NOT_FOUND
            files, result = s.list_files(path)
            s.put_words(parameter, files)
            return result
        if function == 14:
            s.put_words(parameter, 61, 0, 0, 0, not flat, 0, 0, 0, 0, 0)
            return 0
        if function == 15:
            s.put_words(parameter, 0x12345, 77)
            return 0
        if function in (11, 16):
            s.give_text(
                'test:$.work' if function == 11 else path if flat else f'{name}:{path}', parameter
            )
            return 0
        return function

    def end_visit(s, argument):
        s.visits += 1
        if s.visits == argument >> 8 & 255:
            s.put_words(s.handler + 12, 1, ESCAPED)
        s.leave(NO_ROOM if s.visits == argument & 255 else 0)

    def visit(s, _):
        name, count, argument = s.arguments(3)
        s.note(b'V' + s.read(name, count) + b'|')
        s.end_visit(argument)

    def visit_information(s, _):
        name, count, information, argument = s.arguments(4)
        s.note(b'W' + s.read(name, count) + b'|' + s.read(information, 28))
        s.end_visit(argument)

    # ---- Calls ----

    def begin(s):
        s.put_words(s.handler + 12, 0, 0)
        super().begin()
        s.record('TREE', (), 0, 0, 0, b'')

    def set_event(s, waiting, error=0):
        s.put_words(s.handler + 12, waiting, error)
        s.record('EVENT', (waiting, error), 0, 0, 0, b'')

    def real_arguments(s, n, args):
        s.visits = 0
        if n.startswith(('Wild', 'File_FileReplace', 'File_XFileReplace')):
            s.p.bus.write(
                STACK - 2048, bytes(2048)
            )  # wild.c says what the original does with what is there
        if n in VISITORS:
            return (*args[:2], s.visitors[VISITORS[n]], *args[3:])
        return super().real_arguments(n, args)

    def tidy(s, n, args, r):
        """After an error these are whatever was on the stack. The C makes them 0."""
        if 'StoreFileAddress' in n and r & NIL:
            s.put_words(args[0], 0)
            if n == 'File_StoreFileAddress':
                s.put_words(args[1], 0)

    def clear_unset(s, n, args, text):
        pass


# ---- Sessions ----

NAME2, OUTPUT, DATE = BUF + 0x200, BUF + 0x400, INFO + 0x40
GLOBALS = {
    'Context$al': 'test:$.work.',
    'Context$two': 'al:sub.',
    'Context$loop': 'loop:x',
    'Context$fl': 'flat:$.flat.',
}


def begin(g, size=700):
    error_original.start(g, size=size)
    for name, value in GLOBALS.items():
        error_original.set_global(g, name, value)
    g('IO_Initialise')
    for d in ('test', 'flat', ''):  # Panos needs the last to find the default device
        g('IO_AddDevice', *string(g, d))
    g('File_SetWorkingDirectory', *string(g, 'test:$.work'))


def session(g, f, *arguments):
    if g.mine():
        try:
            begin(g)
            f(*arguments)
        except Over:
            pass


CHARACTERS = " !$&-.:@^_a/#*?%\x80\x01~[{"
GOOD = """a $ $.a a.b $.a.b-mod a-mod a- - -a a-b-c a-long a-toolong @ @.a ^ ^.^.a & &.a :0 :0.$ :0.$.a :0.& :0.&.a : :. :0a.b :0.0
    a..b .a a. $a $$ $.$ a.$ a.& a.@ a.^ a@ @a ^a _mod.a $._mod.a a._mod a_b a-_b a-m.b a/b a!b !a /a -_ --a a-- a--b a-b- a.-b
    $.-b &a &.& &.$ :0-a :-a :a-b.c a.:0 a:b""".split()


def names(g):
    texts = [
        *GOOD,
        '',
        ' ',
        'a ',
        'a   ',
        ' a',
        'a b',
        'a. b',
        'a .b',
        '$ ',
        '$ .a',
        'a-mod ',
        'a-mod x',
        '. ',
        'a-toolong ',
        'a- mod',
    ]
    for text in texts:
        for logical in (0, 1):
            g('File_CheckName', *string(g, text), logical)
            g('File_CheckName', *string(g, text, extra=0), logical)
        g('File_IsWild', *string(g, text))


def odd_names(g, i):
    c = CHARACTERS[i]
    for d in CHARACTERS:
        for text in (
            c + d,
            'a' + c + d,
            c + 'a' + d,
            'a' + c + d + 'a',
            '$.' + c + d + 'a',
            'a-' + c + d,
        ):
            g('File_CheckName', *string(g, text), len(text) & 1)


def wild_names(g):
    for text in ('*', 'a?', '...', 'a...', '..', '....', 'a..', '..*', 'abc', '', 'a...b', '. . .'):
        for extra in (-1, 0, 1, 3):
            if len(text) + extra >= 0:
                g('File_IsWild', *string(g, text, extra=extra))


SOME = """test:$.work.a a -mod Hello-mod hello-MOD test:Hello-mod $.work.Hello-mod $.work.nosuch $.work $ al:Hello-def two:a two:deep.Hello
    al: al:sub two:deep. flat:$.flat.x-mod flat:$.flat FLAT:x-mod fl:x-mod loop:a nosuch:a test#3:$.work.a $.bad!j $.x!d $.x!e
    $.x!f $.x!g $.x!h $.x!i $.x!k $.x!l $.x!m $.x!p $.x!q $._mod.Hello $._mod test: : :0.$.a a..b a*b $.work.a- kb: vdu:a""".split()
SOME += [
    '',
    '$.' + 'x' * 100 + '.a-mod',
    '$.' + 'x' * 131,
    '$.' + 'x' * 132,
    '$.' + 'x' * 133,
    'a ',
]


def use(g, name, x):
    f = lambda n, *a: g(f'File_{x}{n}', *a)
    length = () if x else (VAR,)
    information = struct.pack('<4I2I', *range(0x1001, 0x7001, 0x1000))
    g.poke(INFO, information[:16])
    g.poke(DATE, information[16:])
    at = string(g, name)
    f('GetFileInformation', INFO, DATE, *at)
    f('SetFileInformation', *at, INFO, DATE)
    f('SetDateStamp', *at, DATE)
    f('GetDateStamp', DATE, *at)
    f('Touch', *at)
    f('LoadFile', *at, 0x123, 0x456789)
    f('SaveFile', *at, 0x321, 0x987654)
    f('CreateFile', *at, 0x777)
    f('CreateDirectory', *at)
    f('DeleteFile', *at)
    f('StoreFileAddress', VAR + 4, *length, *at)
    f('PhysicalFileName', OUTPUT, 30, *length, OUTPUT + 0x40, 150, VAR + 4, *at)
    f('Logon', *at, *string(g, 'user name', NAME2))
    f('Logoff', *at, *string(g, 'me', NAME2))


def rename(g, first):
    for x in ('', 'X'):
        for second in ('b', 'x-mod', 'flat:b', 'test:$.b-c', 'nosuch:a', 'a..b', '$.new!i', ''):
            g(f'File_{x}RenameFile', *string(g, first), *string(g, second, NAME2))


def working_directory(g):
    for x in ('', 'X'):
        for name in SOME:
            g(f'File_{x}SetWorkingDirectory', *string(g, name))
            for n in (0, 5, 11, 40):
                g(f'File_{x}GetWorkingDirectory', OUTPUT, n, *(() if x else (VAR,)))
            g(f'File_{x}GetFileInformation', INFO, DATE, *string(g, 'Hello-mod'))


def small_arrays(g):
    for name in ('test:$.work.a', 'flat:$.flat.x-mod', 'test:Hello-mod'):
        for a, b in (
            (4, 80),
            (3, 80),
            (5, 80),
            (30, 7),
            (30, 8),
            (30, 9),
            (30, 17),
            (0, 0),
            (30, 20),
            (30, 0),
        ):
            g('File_PhysicalFileName', OUTPUT, a, VAR, OUTPUT + 0x40, b, VAR + 4, *string(g, name))
            g('File_XPhysicalFileName', OUTPUT, a, OUTPUT + 0x40, b, VAR + 4, *string(g, name))


ENDINGS = 0, 1, 3, 0x100, 0x200, 0x202, 0x500, 5
DIRECTORIES = (
    """$ $.work $.work.sub $.work.sub.deep $.work.empty $.nolist!n $.noname!q $.part $.one.two.three al: two: test:
    fl: flat:$.flat flat:$.work $.work.a $.nosuch $._mod $.work._mod nosuch: kb: a..b loop:""".split()
    + ['', '$.' + 'x' * 132]
)


def physical(g, name):
    for ending in ENDINGS:
        for n in ('File_PhysicalDirRead', 'File_PhysicalDirReadWithInfo'):
            g(n, *string(g, name), 0, ending)
            g.set_event(0)
    g.set_event(1, ESCAPED)
    g('File_PhysicalDirRead', *string(g, name), 0, 0)
    g.set_event(0)


EXTENSIONS = (
    '',
    '-mod',
    'mod',
    '*-mod',
    '-*',
    '-',
    '-m?d',
    'a.b-mod',
    '-MOD',
    '-none',
    '-long',
    '-toolong',
    'x-mod.a',
    'x-m.a',
    '-mod ',
)


def read_directory(g, name, extension, x=''):
    entry = OUTPUT
    for with_information in (0, 1):
        for without_extensions in (0, 1):
            if extension not in EXTENSIONS[:2] and (without_extensions or not with_information):
                continue
            n = g(f'File_{x}InitDirRead', VAR, *string(g, name), with_information, without_extensions,
                  *string(g, extension, NAME2))  # fmt: skip
            if n is None:
                continue
            (handle,) = g.words(VAR, 1)
            numbers = (
                (1,) if extension else range(1, n + 2)
            )  # the CRC shows that the others are right
            for i in (*numbers, 0, 0x80000001):
                g(f'File_{x}GetDirEntry', entry, 16, *(() if x else (VAR + 4,)), INFO, i, handle)
            for count in (0, 1, 4, 5, 6):
                g(f'File_{x}GetDirEntry', entry, count, *(() if x else (VAR + 4,)), INFO, 1, handle)
            g(f'File_{x}EndDirRead', handle)
            g(f'File_{x}EndDirRead', handle)
            g(f'File_{x}GetDirEntry', entry, 16, *(() if x else (VAR + 4,)), INFO, 1, handle)


def directories(g, name, x):
    for extension in EXTENSIONS[:2] if x else EXTENSIONS:
        read_directory(g, name, extension, x)


def bad_handles(g):
    for x in ('', 'X'):
        for handle in (NIL, BUF):
            g(f'File_{x}EndDirRead', handle)
            g(f'File_{x}GetDirEntry', OUTPUT, 16, *(() if x else (VAR,)), INFO, 1, handle)


def interrupted(g):
    g.set_event(1, ESCAPED)
    for name in ('$.work', '$.nosuch', 'fl:'):
        for extension in ('', '-mod', '-none'):
            g('File_InitDirRead', VAR, *string(g, name), 1, 0, *string(g, extension, NAME2))
        g('File_Expand', *string(g, name + '.*'), 0, 0, 0)


PATTERNS = """* a* *-mod Hello-* *-* ... ...* ...*-mod ...a ...Hello-mod $...Hello-mod $.*.* $.*.a $.work... $.work...a
    $.work...*-mod $.work.sub...deep $.work...sub.* $.work...sub...a a..b a.. $.w*.s*.d*.* $.work.sub.*.Hello $.one...
    $.one...five-mod $.one.*...f* $.one.*... a nosuch nosuch.* nosuch* $.work.a.* ?ello-mod H???? test:* al:* two:*...* fl:* fl:*-mod fl:...
    flat:$.flat.* flat:$.f*.*-mod flat:$...* nosuch:* kb:* loop:* $.nolist!n.* $.part.* $.part... $ $.* test:$ test: @.* ^.* _mod.*
    $._mod.* $._*.* $.work._* *-m* ?-mod *.*-mod $...*.* $...work.a ....a .... a... a...b *...a *...*""".split()  # fmt: skip
PATTERNS += [
    '',
    '$.' + 'x' * 120 + '.*',
    'test:$.' + 'x' * 129 + '.*',
    '*' * 11,
    '*a*b*c*d*e*f*g*h*i*j*',
    '*' * 10,
]


def expand(g, pattern):
    for without_extensions in (0, 1):
        for ending in (0,) if without_extensions else (0, 1, 0x200):
            g('File_Expand', *string(g, pattern), 0, ending, without_extensions)
            g.set_event(0)
        g('File_ExpandWithInfo', *string(g, pattern), 0, 0, without_extensions)


REPLACE = [  # the old pattern, a name and the new pattern
    ('*-old', 'Hello-old', '*-new'), ('*', 'a', '*'), ('*', 'a', 'b*'), ('a*b*', 'axbyy', '*.*'), ('a?c', 'abc', '?x'), ('??', 'ab', '?-?'),
    ('*', 'abc', '?'), ('?', 'a', '*'), ('a', 'a', 'b'), ('a', 'b', 'c'), ('a*', 'b', '*'), ('*', '', 'x*'), ('*a', 'a', '*b'), ('a*', 'a', '*b'),
    ('**', 'abc', '*.*'), ('*' * 11, 'a', '*' * 11), ('*a*b*c', 'xxaxbabcabc', '*1*2*3'), ('?*', 'abc', '?*'), ('A*', 'aB', '*C'),
    ('test:*', 'test:a', 'flat:*'), ('$.a.*', '$.a.b', '$.b.*'), ('$.*.*', '$.a.b', '*.*'), ('$.a.*', '$.a.b.c', '*'), ('*', 'test:a', '*'),
    ('test:*', 'a', '*'), ('...*', 'a.b.c', '...*'), ('$...*-mod', '$.a.b.c-mod', '$.x...*-old'), ('$.a...b.*', '$.a.x.y.b.c', '$...z.*'),
    ('$...*', '$.a', '$.b...*'), ('$.a...b.c', '$.a.c', '$...x'), ('...', '$.a.b', '$.z...'), ('$...', '$.a.b', 'flat:$.z...'), ('$...', '$', '$...'),
    ('...*', 'a', '*'), ('*', 'a', '...*'), ('a..b', 'a', 'a'), ('a', 'a..b', 'a'), ('a', 'a', 'a..'), ('...a...', 'a', 'a'), ('$.a...', '$', '...'),
    ('...*', 'test:$.a.b', 'flat:...*'), ('$...?', '$.a.b', '$...x?'), ('al:*', 'al:a', '*'), ('loop:*', 'a', '*'), ('nosuch:a', 'a', 'b'),
    ('*', 'x' * 134, 'y*'), ('*', 'x' * 135, '*'), ('...*', 'x' * 120 + '.b', 'y' * 20 + '...*'), ('$...a', '$.b.c', '$...a'),
]  # fmt: skip


def replace(g, old, name, new):
    third = NAME2 + 0x100
    texts = (*string(g, old), *string(g, name, NAME2), *string(g, new, third))
    kinds = 'File_FileReplace', 'File_XFileReplace', 'Wild_Replace', 'Wild_XReplace'
    if old == name + '*':
        kinds = kinds[2:]  # File leaves something on the stack, and the last '*' becomes that
    for kind in kinds:
        for count in (200, 9, 5, 4, 3, 1, 0):
            length = () if 'X' in kind else (VAR,)
            g(kind, OUTPUT, count, *length, *texts)
    g('Wild_Match', VAR, *texts[:4])
    g('Wild_XMatch', *texts[:4])


def match_by_chance(g, rnd):
    for _ in range(60):
        name = ''.join(rnd.choice('aAb') for _ in range(rnd.randrange(8)))
        pattern = ''.join(
            rnd.choice('aB**?' if rnd.random() < 0.8 else '*') for _ in range(rnd.randrange(7))
        )
        g(
            'Wild_Match',
            VAR,
            *string(g, pattern, extra=rnd.randrange(2)),
            *string(g, name, NAME2, extra=rnd.randrange(2)),
        )
        if '?' not in pattern.partition('*')[2]:  # the original gets that wrong
            new = ''.join(rnd.sample(pattern, len(pattern))) + 'x'
            g('Wild_Replace', OUTPUT, rnd.choice((4, 9, 30)), VAR, *string(g, pattern), *string(g, name, NAME2),
              *string(g, new, NAME2 + 0x100))  # fmt: skip


def full(g, left):
    g('Store_SetHeapEnd', g.words(g.sb + HEAP_END, 1)[0] + left)
    g('File_InitDirRead', VAR, *string(g, '$.work'), 1, 0, *string(g, '', NAME2))
    g('File_PhysicalDirRead', *string(g, '$.work'), 0, 0)


def by_chance(g, rnd):
    part = lambda: rnd.choice(
        ('$', 'work', 'sub', 'deep', 'one', 'two', '*', 's*', '???', 'a', 'Hello', '..')
    )
    for _ in range(12):
        pattern = '.'.join(part() for _ in range(rnd.randrange(1, 5))) + rnd.choice(
            ('', '', '-mod', '-*')
        )
        g('File_Expand', *string(g, pattern), 0, rnd.choice((0, 0, 0, 2)), rnd.randrange(2))


def by_hand(g):
    session(g, names, g)
    session(g, wild_names, g)
    session(g, working_directory, g)
    session(g, small_arrays, g)
    session(g, bad_handles, g)
    session(g, interrupted, g)
    for i in range(len(CHARACTERS)):
        session(g, odd_names, g, i)
    for name in SOME:
        session(g, rename, g, name)
        for x in ('', 'X'):
            session(g, use, g, name, x)
    for name in DIRECTORIES:
        session(g, physical, g, name)
        for x in ('', 'X'):
            session(g, directories, g, name, x)
    for pattern in PATTERNS:
        session(g, expand, g, pattern)
    for row in REPLACE:
        session(g, replace, g, *row)
    for left in (300, 400, 600, 700):  # with less, File itself uses the address NIL
        session(g, full, g, left)


STOPS = {
    a: n for a, n in io_original.STOPS.items() if n not in ('information', 'load', 'check')
} | {
    VISIT - BASE: 'visit',
    VISIT_INFORMATION - BASE: 'visit information',
}


def one_part(arguments, part, parts):
    with acorn(arguments[0], STOPS) as p:
        p.limit = 5
        p.writable = {f'R{i}' for i in range(8)} | {'FP', 'SP', 'SB', 'MOD', 'PC', 'PSR'}
        g = FileRig(p, part, parts)
        start_modules(p)
        p.call(21, 0x6D8A)
        by_hand(g)
        for i in range(24):
            session(g, by_chance, g, random.Random(2100 + i))
            session(g, match_by_chance, g, random.Random(4900 + i))
        calls_original.start(g)
    return g.lines


def write_tree(path):
    rows = ''.join(
        f'    {{"{p}", {k}, {load:#x}u, {execute:#x}u, {length:#x}u, {attributes:#x}u, {{{a:#x}u, {b:#x}u}}}},\n'
        for p, (k, load, execute, length, attributes, a, b) in tree()
    )
    head = '/* Written by file_original.py: the files of the test devices */\n'
    path.write_text(f'{head}static const struct tree_file tree[] = {{\n{rows}}};\n', newline='\n')


def main():
    started = time.time()
    path, lines = error_original.run_parts(__file__, one_part, 2)
    name = 'file_original.py'
    error_original.write_calls(path, 'file_calls', name, lines)
    error_original.write_names(
        path.with_name('file_names.h'), name, 'P_IO_END', ['TREE', 'EVENT', *FILE, 'FILE_END']
    )
    write_tree(path.with_name('file_tree.h'))
    error_original.report(lines, started, FILE)


if __name__ == '__main__':
    main()
