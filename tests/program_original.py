"""Run Acorn's own Program and Random (Panos 1.40) in Beebium, and save what each call does.

usage: program_original.py PanData program_vectors.h [PARTS]     it also writes program_names.h beside it
See stream_original.py and handler_original.py. Every name opens the one file of the first, whose first byte can be set.

The programs that are run do nothing. Python says what comes of them, and records what they were given. Replaced in the
32016, besides what those two replace: running an image and what the Loader keeps for a program (19), and obeying a
command file (39). calls_program.c does the same for the C.

Program.Execute uses a result that nothing has set. Python makes it 0, as the C does.
"""

import random
import struct
import time

import calls_original
import error_original
import file_original
import handler_original
import stream_original
from acorn import BASE, acorn
from calls_original import BUF, HEAP_END, VAR, Over
from decode_original import DECODE
from error_original import NIL, start_modules, string, table
from file_original import FileRig
from handler_original import HandlerRig
from stream_original import StreamRig

PROGRAM = table("""Program_Initialise 37 1152b 0,Program_RunFile 37 10cdf 7,Program_ObeyFile 37 10d46 7,
    Program_CallProcedure 37 10dad 9,Program_Call 37 10ded 6,Program_Run 37 10e45 4,Program_Obey 37 10e92 4,
    Program_Execute 37 11083 7,Program_CallRunOrObey 37 111d8 6,Program_Invoke 37 1122a 4,
    Program_SetKnownCommandsPath 37 11335 2,Program_Name 37 112fb 2,Program_XRunFile 37 10d19 6,
    Program_XObeyFile 37 10d80 6,Program_XCallProcedure 37 10db8 8,Program_XCall 37 10e1c 6,Program_XRun 37 10e6e 4,
    Program_XObey 37 10ebb 4,Program_XExecute 37 111ab 6,Program_XCallRunOrObey 37 11201 6,Program_XInvoke 37 11245 4,
    Program_XSetKnownCommandsPath 37 11366 2,Random_Initialise 38 115f7 0,Random_Random 38 115ce 0,
    Random_SetRandomSeed 38 115eb 1""")
NO_RESULT = {
    'Program_Initialise',
    'Program_XSetKnownCommandsPath',
    'Random_Initialise',
    'Random_SetRandomSeed',
}
SETTINGS = ['ACTION', 'LOADER', 'NEW_FILE', 'FIRST_BYTE']
REPLACED = {  # address: its name here, and how many bytes of arguments it takes away
    0x44F5: ('run', 40),
    0x11B3A: ('obey', 40),
    0x45C2: ('push loader', 0),
    0x4612: ('pop loader', 0),
}
RUNNING = 0x5700  # what Program knows about the program that is running
EXECUTE = 0x11089  # an instruction near its start
NEXT_RANDOM = lambda x: (x * 0x7FF8A3ED + 0x2AA01D31) & 0xFFFFFFFF


class ProgramRig(HandlerRig, StreamRig):
    procedures = HandlerRig.procedures | StreamRig.procedures | DECODE | PROGRAM
    no_result = HandlerRig.no_result | StreamRig.no_result | NO_RESULT

    def __init__(s, p, part, parts):
        super().__init__(p, part, parts)
        for a, (_, size) in REPLACED.items():
            p.bus.write(BASE + a, bytes((0xA2, 0x32, size)))
        s.program = p.r.mods[36]['sb'] + BASE
        (s.random,) = s.words(p.r.mods[37]['sb'] + BASE + 12, 1)
        s.first_tree = s.tree
        p.hooks |= {
            'run': lambda _: s.action(b'G'),
            'obey': lambda _: s.action(b'O'),
            'push loader': s.push_loader,
            'pop loader': s.pop_loader,
            'execute': s.execute,
        }

    # ---- The hooks ----

    def action(s, kind):
        ended, information, *texts = s.arguments(10)
        s.note(kind)
        file, _, name, given = (s.text(*texts[i : i + 2]) for i in range(0, 8, 2))
        s.note(b'|'.join((file, name, given)) + b'|')
        if information != NIL:
            s.note(s.read(information, 16))
        record = s.words(s.words(s.program + 24, 1)[0], 7)
        for address, length in zip(record[1::2], record[2::2]):
            s.note(s.read(address, length) + b'|')
        s.note(struct.pack('<I', NEXT_RANDOM(s.words(s.random + 4, 1)[0])))
        result, end, event = s.outcome
        if event:
            s.put_words(s.handler + 12, 1, event)
        if not result & NIL:
            s.put_words(ended, end)
        s.leave(result)

    def push_loader(s, _):
        s.note(b'l')
        s.leave(s.loader_result)

    def pop_loader(s, _):
        s.note(b'p')
        s.leave(0)

    def execute(s, p):
        fp = p.regs['FP']
        s.put_words(fp - 4, 0)
        p.c.cpu.update(R6=s.words(fp + 16, 1)[0], PC=p.regs['PC'] + 3)

    # ---- Calls ----

    def begin(s):
        s.outcome, s.loader_result, s.tree = (0, 0, 0), 0, list(s.first_tree)
        super().begin()

    def set_action(s, result=0, ended=0, event=0):
        """What running a program returns, what the program ends with, and an event that happens in it."""
        s.outcome = result, ended, event
        s.record('ACTION', s.outcome, 0, 0, 0, b'')

    def set_waiting(s, waiting):
        """HandlerRig has another set_event, for one of its hooks."""
        FileRig.set_event(s, waiting)

    def set_loader(s, result):
        s.loader_result = result
        s.record('LOADER', (result,), 0, 0, 0, b'')

    def new_file(s, path, kind=1):
        s.tree.append((path, [kind, 1, 2, 3, 4, 5, 6]))
        s.record('NEW_FILE', (kind,), 0, 0, 0, path.encode())

    def set_program(s, name, arguments):
        """As in decode_original.py, but the program has the name of its file too."""
        s.put_words(RUNNING + 4, *name, *name, *arguments)
        s.put_words(s.program + 24, RUNNING)
        s.record('PROGRAM', (*name, *arguments), 0, 0, 0, b'')

    def set_first_byte(s, byte):
        s.set_content(100)
        s.content[0] = byte
        s.record('FIRST_BYTE', (byte,), 0, 0, 0, b'')


# ---- Sessions ----

FILE, NAME, ARGUMENTS = BUF, BUF + 0x200, BUF + 0x300
LENGTH = VAR + 4
EVENT_ERROR = 0xA0808E03
FILES = """$.work._cmd.both $.work._rif.both $.work._cmd.obey $.work._rif.run $.work._mod.other $.lib._rif.inlib $.lib._cmd.both
    $.lib._rif.obey $.lib._cmd.x""".split()  # fmt: skip


def begin(g):
    file_original.begin(g)
    g('Handler_Initialise', 100)
    g('Program_Initialise')
    g('Random_Initialise')
    for f in FILES:
        g.new_file(f)
    g.new_file('$.work._cmd.directory', 2)


def session(g, f, *arguments):
    if g.mine():
        try:
            begin(g)
            f(*arguments)
        except Over:
            pass


def set_path(g, path, x=''):
    return g(f'Program_{x}SetKnownCommandsPath', *string(g, path))


def every_way(g, file, name, given, x):
    """Every procedure that runs a program."""
    file, name, given = (
        string(g, t, at) for t, at in ((file, FILE), (name, NAME), (given, ARGUMENTS))
    )
    ended = () if x else (VAR,)
    for n in ('RunFile', 'ObeyFile', 'Execute'):
        g(f'Program_{x}{n}', *ended, *file, *name, *given)
    g(f'Program_{x}CallProcedure', *ended, *file, *name, *name, *given)
    g(f'Program_{x}Call', *file, *name, *given)
    g(f'Program_{x}CallRunOrObey', *name, *file, *given)
    for n in ('Run', 'Obey', 'Invoke'):
        g(f'Program_{x}{n}', *file, *given)


OUTCOMES = (0, 0), (0, 5), (0, 0xF0303E05), (0xF0404E04, 0), (0x90F0FE03, 7), (0, 9, EVENT_ERROR), (0xF0404E04, 0, EVENT_ERROR)  # fmt: skip


def outcomes(g, x):
    set_path(g, 'test:$.work')
    g.set_first_byte(ord('$'))
    for outcome in OUTCOMES:
        g.set_waiting(0)
        g.set_action(*outcome)
        every_way(g, 'obey', 'my name', ' some arguments', x)
        g('Random_Random')
    g.set_waiting(0)
    for result in (0xF0202E05, 5):
        g.set_loader(result)
        g.set_action(0, 3)
        every_way(g, 'run', 'n', '', x)


def texts(g):
    set_path(g, 'test:$.work')
    g.set_action(0, 1)
    for file, name, given in (('both', '', ''), ('', 'x', 'y'), ('nosuch', 'a\0b', 'c\0d'), ('both', 'n' * 60, 'g' * 250), ('other-mod', 'a', 'b')):  # fmt: skip
        every_way(g, file, name, given, '')
    for extra in (0, 3):
        g('Program_Invoke', *string(g, 'run', FILE, extra), *string(g, 'args', ARGUMENTS, extra))


FIND = """run obey both other inlib x nosuch run-rif obey-cmd both-rif both-cmd both-mod other-mod obey-rif run-cmd nosuch-cmd directory directory-cmd
    $.work.run test:$.work.run test:run :run @.run &.run $.lib.x $.lib.x-cmd $.lib.nosuch @.nosuch-cmd a.run lib.x ^.lib.x -cmd a-cmd $.-cmd run- run-toolong run-abcd
    run-abcde x.y-z a:b-c nosuch:run nosuch:run-cmd flat:$.flat.x-mod flat:$.flat.x $.bad!j $.x!j-cmd al:run loop:run RUN Both-CMD a..b a..b-cmd""".split()  # fmt: skip
FIND += ['-a@', '$.x-y.z', 'a-b:c', '', ' run', 'run ', 'a b']
PATHS = """|test:$.work|test:$.lib|test:$.work,test:$.lib|test:$.lib test:$.work|test:|@|test:$.work.|,, test:$.lib\t,|nosuch: test:$.work|test:$.nosuch,test:$.lib|al:|loop:,test:$.work|$.lib|
    """.replace('\n    ', '').split('|')  # fmt: skip


def find(g, path, byte):
    set_path(g, path)
    g.set_first_byte(byte)
    g.set_action(0, 3)
    for file in FIND:
        g('Program_Invoke', *string(g, file, FILE), *string(g, 'arguments', ARGUMENTS))


def bad_files(g):
    """Those whose first byte says nothing, or that can't be read."""
    set_path(g, 'test:$.work')
    call = lambda: g(
        'Program_Execute',
        VAR,
        *string(g, 'run-rif', FILE),
        *string(g, 'n', NAME),
        *string(g, 'a', ARGUMENTS),
    )
    for byte in (0, ord('#'), ord('%'), 0x7F, 0x81, 0xFF, ord('$'), 0x80):
        g.set_first_byte(byte)
        call()
        g('Error_GetErrorInformation', BUF + 0x800, 200, LENGTH, g.lines[-1][3] | NIL)
    g.set_content(0)
    call()
    for what in 'LR':
        g.set_first_byte(ord('$'))
        g.fail(what)
        call()
        g.fail('')


def closing(g):
    """A file that can't be closed: it must be long, as a short one is closed when it is opened."""
    set_path(g, 'test:$.work')
    g.set_content(3000)
    g.fail('C')
    g('Program_Invoke', *string(g, 'run-rif', FILE), *string(g, '', ARGUMENTS))


def paths(g):
    for n in (0, 1, 254, 255, 256, 257, 300):
        for x in ('', 'X'):
            set_path(g, ('test:$.lib,' + 'y' * 300)[:n], x)
            g('Program_Invoke', *string(g, 'inlib', FILE), *string(g, 'a', ARGUMENTS))
    set_path(g, 'z' * 170 + ',test:$.lib')
    g('Program_Invoke', *string(g, 'inlib', FILE), *string(g, 'a', ARGUMENTS))
    set_path(g, 'test:$.lib')
    for n in (128, 129, 130, 131, 160, 165, 170):
        for extension in ('', '-cmd'):
            g('Program_Invoke', *string(g, 'x' * n + extension, FILE), *string(g, 'a', ARGUMENTS))


def full(g, left):
    """There is no room for one of the things that a program has."""
    g('Store_SetHeapEnd', g.words(g.sb + HEAP_END, 1)[0] + left)
    for n in ('Run', 'Obey'):
        g(f'Program_{n}', *string(g, 'f', FILE), *string(g, 'a', ARGUMENTS))


def about_itself(g):
    for name, given in (('prog', ' a b'), ('', '')):
        at, given_at = string(g, name, NAME), string(g, given, ARGUMENTS)
        g.set_program((at[0], len(name)), (given_at[0], len(given)))
        for n in ('Name', 'FileName', 'Arguments'):
            for size in (0, 1, 3, 4, 5, 9):
                g(f'Program_{n}', BUF + 0x800, size)


def randoms(g):
    for seed in (None, 0, 1, 17, 0xFFFFFFFF, 0x80000000, 1984):
        if seed is not None:
            g('Random_SetRandomSeed', seed)
        for _ in range(5):
            g('Random_Random')
        g('Program_Run', *string(g, 'f', FILE), *string(g, 'a', ARGUMENTS))
        g('Random_Random')


def one_procedure(g, n, outcome):
    """Each in a session of its own, as some of them end it."""
    set_path(g, 'test:$.work')
    g.set_action(*outcome)
    count = {'RunFile': 3, 'ObeyFile': 3, 'Execute': 3, 'CallProcedure': 4, 'Call': 3, 'CallRunOrObey': 3}.get(n, 2)  # fmt: skip
    places = [string(g, t, at) for t, at in (('run', FILE), ('run', NAME), ('a', ARGUMENTS))]
    arguments = [a for i in range(count) for a in places[min(i, 2)]]
    g(f'Program_X{n}', *arguments)
    g('Random_Random')


def event_waiting(g):
    """An event has happened that ends the program outside, and it stays when the one inside has ended."""
    g('Handler_PushEnvironment')
    g('Handler_SetEventStatus', 6, 2)
    g('Handler_EventHappened', 6)
    for outcome in OUTCOMES[:5]:
        g.set_action(*outcome)
        for n in ('Run', 'Obey'):
            g(f'Program_{n}', *string(g, 'f', FILE), *string(g, 'a', ARGUMENTS))


def no_path(g):
    set_path(g, 'test:$.work')
    g('Program_Initialise')
    g('Program_Invoke', *string(g, 'run', FILE), *string(g, 'a', ARGUMENTS))


def by_chance(g, rnd):
    set_path(g, rnd.choice((' ', ',')).join(rnd.sample(PATHS[1:11], 3)))
    for _ in range(25):
        g.set_first_byte(rnd.choice((ord('$'), 0x80, 0x80, 65)))
        g.set_waiting(0)
        g.set_action(*rnd.choice(OUTCOMES))
        g(rnd.choice(('Program_Invoke', 'Program_XInvoke')), *string(g, rnd.choice(FIND), FILE),
          *string(g, rnd.choice(('', 'a', 'b c')), ARGUMENTS))  # fmt: skip


def by_hand(g):
    for x in ('', 'X'):
        session(g, outcomes, g, x)
    for f in (texts, bad_files, closing, paths, no_path, event_waiting, about_itself, randoms):
        session(g, f, g)
    for path in PATHS:
        for byte in (ord('$'), 0x80):
            session(g, find, g, path, byte)
    for left in (0, 8, 20, 40, 100, 300, 500, 700):
        session(g, full, g, left)
    for n in PROGRAM:
        if n.startswith('Program_X') and 'Path' not in n:
            for outcome in OUTCOMES[:4]:
                session(g, one_procedure, g, n[len('Program_X') :], outcome)


STOPS = (
    stream_original.STOPS
    | handler_original.STOPS
    | {a: name for a, (name, _) in REPLACED.items()}
    | {EXECUTE: 'execute'}
)
for a in [a for a, n in STOPS.items() if n in ('information', 'load', 'check')]:
    del STOPS[a]  # these are Acorn's again


def one_part(arguments, part, parts):
    with acorn(arguments[0], STOPS) as p:
        p.limit = 5
        p.writable = {f'R{i}' for i in range(8)} | {'FP', 'SP', 'SB', 'MOD', 'PC', 'PSR'}
        g = ProgramRig(p, part, parts)
        start_modules(p)
        p.call(21, 0x6D8A)
        p.call(31, 0xC7D3)
        by_hand(g)
        for i in range(24):
            session(g, by_chance, g, random.Random(1100 + i))
        calls_original.start(g)
    return g.lines


def main():
    started = time.time()
    path, lines = error_original.run_parts(__file__, one_part, 2)
    name = 'program_original.py'
    error_original.write_calls(path, 'program_calls', name, lines)
    names = [*SETTINGS, *PROGRAM, 'PROGRAM_END']
    error_original.write_names(path.with_name('program_names.h'), name, 'P_DECODE_END', names)
    error_original.report(lines, started, PROGRAM)


if __name__ == '__main__':
    main()
