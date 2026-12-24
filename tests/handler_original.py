"""Run Acorn's own Handler (Panos 1.40) in Beebium, and save what each call does.

usage: handler_original.py PanData handler_vectors.h [PARTS]     it also writes handler_names.h beside it
See io_original.py. What Handler writes goes to the screen, which is the error stream.

Python plays the programs: modules that have their link tables in the test memory, and condition handlers that do what a
list says. calls_programs.c is the same in C. Replaced in the 32016, all in module 29:
  calling the procedures of a program, going on with it, and ending it
  changing the status of events, and waiting for them, and its own start
"""

import random
import struct
import time

import calls_original
import error_original
import io_original
from acorn import BASE, MODS, STUB, acorn
from calls_original import BUF, HOW, INFO, VAR, Over
from error_original import NIL, start_modules, string, table
from io_original import IORig

HANDLER = table("""Handler_Initialise 32 da87 1,Handler_PushEnvironment 32 da98 0,Handler_PopEnvironment 32 dabc 0,
    Handler_Abandon 32 c7f8 1,Handler_Signalled 32 cf34 2,Handler_EventHappened 32 d91d 1,Handler_ServeEvents 32 d97f 1,
    Handler_DeclareConditionHandler 32 d107 2,Handler_CallHandler 32 d172 4,Handler_DeclareEventHandler 32 d60d 4,
    Handler_RemoveEventHandler 32 d6ad 3,Handler_ControlEventVariable 32 d4bc 4,Handler_EventStatus 32 d7b3 1,
    Handler_SetEventStatus 32 d7e9 2,Handler_XDeclareEventHandler 32 d68c 4,Handler_XRemoveEventHandler 32 d764 3,
    Handler_XControlEventVariable 32 d5ea 4,Handler_XEventStatus 32 d7cf 1,Handler_XSetEventStatus 32 d8a6 2""")
NO_RESULT = {
    f'Handler_{n}'
    for n in """Initialise PopEnvironment Abandon Signalled ServeEvents XDeclareEventHandler
        XRemoveEventHandler""".split()
}
SETTINGS = ['MODULE', 'POLICY', 'CALLER', 'HAPPENED']
REPLACED = {  # address: its name here, and how many bytes of arguments it takes away
    0xBBE1: ('condition', 20),
    0xBCB1: ('set event', 8),
    0xBCF3: ('enabled', 0),
    0xBCFE: ('signalled', 0),
    0xBD09: ('forget', 4),
    0xBD15: ('next event', 16),
    0xBD2D: ('event handler', 24),
    0xBC96: ('event stack', 8),
}
HOW |= {'ended': 4, 'resumed': 5}
MODULE_HANDLER = 32, 0xC875  # what Handler calls for a module without a handler
PANOS_MODULE = MODS + 16 * 28
MODULE_AT = 0x9000  # the first of the test modules
ENVIRONMENT = 23  # words
LEAVE = 99  # what a condition handler returns if it is never to come back
PC, SP, FP, PSR, MOD, R0 = 1, 2, 3, 4, 5, 6


class HandlerRig(IORig):
    procedures = IORig.procedures | HANDLER
    no_result = IORig.no_result | NO_RESULT

    def __init__(s, p, part, parts):
        super().__init__(p, part, parts)
        for a, (_, size) in REPLACED.items():
            p.bus.write(BASE + a, bytes((0xA2, 0x32, size)))
        p.bus.write(BASE + 0xB87E, bytes((0x32, 0)))  # the start of module 29, which sets traps
        sb = lambda m: p.r.mods[m - 1]['sb'] + BASE
        s.handler, s.loader = sb(32), sb(19)
        s.default = MODS + 16 * 31 | (MODULE_HANDLER[1] - p.r.mods[31]['code']) << 16
        s.codes[s.handler + 52] = 0x0ACE0000 + 16
        s.codes[s.words(s.handler + 44, 1)[0]] = 0x0ACE0000 + 17
        s.put_words(s.loader + 16, 0x5600)  # the list of modules
        names = 'condition set_event enabled_events signalled_events forget next_event event_handler event_stack'
        p.hooks |= {name: getattr(s, f) for (name, _), f in zip(REPLACED.values(), names.split())}

    # ---- The hooks ----

    def condition(s, p):
        handler, request, reason, place, cause = s.arguments(5)
        if handler == s.default:
            return s.leave(0)
        (module,) = s.words(place + 4 * MOD, 1)
        s.note(
            b'H'
            + struct.pack(
                '<6I', handler, request, reason, cause, module, s.words(place + 4 * PC, 1)[0]
            )
        )
        result = s.policy.get((handler, request), 0)
        if result == LEAVE:  # as if the program had stopped in its handler
            return p.c.cpu.update(R0=0, PC=STUB + 6)
        if result == 1 and request == 8:
            s.put_words(place + 4 * MOD, s.callers.get(module, (PANOS_MODULE, 0))[0])
            s.put_words(place + 4 * PC, s.callers.get(module, (0, 0x1234))[1])
        if result == 1 and request in (2, 3):
            s.put_words(cause + 4 * R0, 0x600D)
        s.leave(result)

    def set_event(s, _):
        event, status = s.arguments(2)
        s.note(b'S' + bytes((event, status)))
        s.on = s.on & ~(1 << event) | (status > 0) << event
        s.signal = s.signal & ~(1 << event) | (status == 2) << event
        s.leave(0)

    def enabled_events(s, _):
        s.leave(s.on)

    def signalled_events(s, _):
        s.leave(s.signal)

    def forget(s, _):
        s.note(b'F' + struct.pack('<I', *s.arguments(1)))
        s.leave(0)

    def event_stack(s, _):
        s.note(b'Q' + struct.pack('<I', s.arguments(2)[1]))
        s.leave(0)

    def next_event(s, p):
        if (
            not s.happened
        ):  # the original waits here for ever. This goes back to where the call was made
            p.c.cpu.update(R0=0, PC=STUB + 6)
            return
        event, *data = s.happened.pop(0)
        for a, v in zip(s.arguments(3), data):
            s.put_words(a, v)
        s.leave(event)

    def event_handler(s, _):
        handler, *data, handle, _ = s.arguments(6)
        s.note(b'P' + struct.pack('<5I', handler, *data, handle))
        s.leave(0)

    # ---- Calls ----

    def begin(s):
        s.policy, s.callers, s.happened, s.modules = {}, {}, [], []
        s.on = s.signal = 0
        s.put_words(0x5600, NIL)
        for i in range(8):
            s.put_words(MODULE_AT + 16 * i, 0, 0, 0, 0)
        super().begin()
        s.p.call(32, 0xDAC9)

    def real_arguments(s, n, args):
        if n == 'Handler_DeclareConditionHandler':
            return args[::-1]
        return super().real_arguments(n, args)

    def set_module(s, i, link, code, data=0x60010):
        """The newest is first in the Loader's list."""
        number = MODULE_AT + 16 * i
        (first,) = s.words(0x5600, 1)
        s.put_words(number, data, link, code, first)
        s.put_words(0x5600, number)
        s.record('MODULE', (number, data, link, code), 0, 0, 0, b'')
        return number

    def set_policy(s, handler, request, result):
        s.policy[handler, request] = result
        s.record('POLICY', (handler, request, result & 0xFFFFFFFF), 0, 0, 0, b'')

    def set_caller(s, module, caller, pc):
        s.callers[module] = caller, pc
        s.record('CALLER', (module, caller, pc), 0, 0, 0, b'')

    def happen(s, event, *data):
        s.happened.append((event, *data))
        s.record('HAPPENED', (event, *data), 0, 0, 0, b'')


# ---- Sessions ----

LINKS, CAUSE, PLACE = BUF + 0x400, BUF + 0x700, BUF + 0x780
WORD_A, WORD_B, WORD_C = INFO + 0x40, INFO + 0x44, INFO + 0x48


def begin(g, words=100):
    io_original.begin(g)
    g('IO_SetErrorStream', g('IO_FindOutput', *string(g, 'vdu:')))
    g('Handler_Initialise', words)


def session(g, f, *arguments):
    if g.mine():
        try:
            begin(g)
            f(*arguments)
        except Over:
            pass


def environment(module, pc=0x61234, valid=0x3FFFFF, psr=0x5A5, fsr=0x12345):
    words = [
        valid,
        pc,
        0x65432,
        0x65440,
        psr,
        module,
        *(0x1111 * i for i in range(8)),
        *range(0xF0, 0xF8),
        fsr,
    ]
    return struct.pack(f'<{ENVIRONMENT}I', *words)


def make_modules(g, *kinds):
    """Each kind says what is before the links: h a handler, d a description, n with a name, s with sections."""
    numbers = []
    for i, kind in enumerate(kinds):
        block = LINKS + 0x60 * i
        link, number = block + 0x20, MODULE_AT + 16 * i
        handler = number | (0x40 + i) << 16 if 'h' in kind else 0
        described = block + 0x30 if 'd' in kind else 0
        parts = ('n' in kind) | ('s' in kind) << 1
        name = b'\x07Module' + bytes((65 + i,)) if 'e' not in kind else bytes(8)
        g.poke(block, struct.pack('<8I', 0x55555555, 0, 0, 0, 0, 7, described, handler))
        words = parts, 9, block + 0x44, 0, block + 0x4C
        g.poke(block + 0x30, struct.pack('<5I', *words) + name + struct.pack('<I', block + 0x50))
        g.poke(block + 0x50, struct.pack('<3I', 1, 2, 0x61000 + 0x100 * i))
        numbers.append(g.set_module(i, link, 0x60800 + 0x100 * i))
    return numbers


def signal(g, error, module, **details):
    g.poke(CAUSE, environment(module, **details))
    return g('Handler_Signalled', error, CAUSE)


def some_error(g, facility=3, code=5, text='name'):
    g('Error_WithText', facility, code, *string(g, text))
    return g.lines[-1][3]


def handler_of(number):
    return number | (0x40 + (number - MODULE_AT) // 16) << 16


CHAINS = (
    ('h', 'hd', 'hdn', 'hdns', '', 'd', 'dne', 'dn'),
    ('h', 'h', 'h'),
    ('hdns', '', 'h'),
    ('', 'h'),
    ('hdne', 'hdn'),
)


def signals(g, kinds, level, answers):
    """Handlers that unwind up to a level, where one answers. Each answer is for one request."""
    g('Handler_PushEnvironment')
    modules = make_modules(g, *kinds)
    for i, m in enumerate(modules):
        g.set_caller(
            m, modules[i + 1] if i + 1 < len(modules) else PANOS_MODULE, 0x61000 + 0x111 * i
        )
        g.set_policy(handler_of(m), 8, 1)
        if i == level:
            for request, answer in answers.items():
                g.set_policy(handler_of(m), request, answer)
    e = some_error(g)
    for error in (e, e & ~0x70000000, 0xF0000E06, 0x1234, 0x70001234):
        signal(g, error, modules[0])
    signal(g, 0xF0000E02, modules[-1], pc=5, psr=0, fsr=0xFFFFFFFF)
    signal(g, 0xF0000E02, modules[0], pc=0x60800)


ANSWERS = [{}, {2: 1}, {3: 1}, {4: 1}, {5: 1}, {6: 1}, {7: 1}, {8: 0}, {8: 2}, {2: -5}, {4: 0xF0303E05}, {6: 0x80000000}, {2: 1, 3: 1},
           {4: 1, 5: 1, 6: 1, 7: 1}, {2: 7}]  # fmt: skip


def broken(g):
    """Modules and environments that are wrong."""
    g('Handler_PushEnvironment')
    (m, other) = make_modules(g, 'h', 'h')
    g.set_policy(handler_of(m), 2, 1)
    for valid in (0, 1, 3, 7, 0x10, 0x17, 0x16, 0x15, 0x13):
        signal(g, 0xF0000E06, m, valid=valid)
    for module in (0, 1, 0x10, 0x100, 0x9008, 0x9040, 0xFFF0, 0xFFFF, 0x10000, 0x19000):
        signal(g, 0xF0000E03, module)
        g('Handler_DeclareConditionHandler', 0x12345678, module)
    for handler in (0, 0x40 << 16 | m, 0x40 << 16 | other, 0x40 << 16 | 0x9050, 5):
        g('Handler_DeclareConditionHandler', handler, m)
        signal(g, 0xF0000E03, m)
        g.poke(PLACE, environment(m))
        for request in (0, 2, 8, 9, 10, 0xFFFFFFFF):
            g('Handler_CallHandler', request, 77, PLACE, CAUSE)


def no_stream(g):
    g('Handler_PushEnvironment')
    (m,) = make_modules(g, 'h')
    g('IO_CloseStream', g('IO_ErrorStream'))
    g('IO_SetErrorStream', g.null())
    signal(g, some_error(g), m)


def messages(g):
    g('Handler_PushEnvironment')
    (m,) = make_modules(g, '')
    texts = b"0f03There is no file called '%' on this disc\n1001The array is too small\n"
    g.set_file(0, error_original.THERE, texts)
    g('Error_LoadTexts')
    long_name = some_error(g, 15, 3, 'x' * 125)
    signal(g, some_error(g, 15, 3), m)
    for error in (
        long_name,
        0x80000000,
        0xFFFFFFFF,
        0xF0F0FE03,
        0xF0F03E01,
        0xF0310E01,
        0,
        0x7FFFFFFF,
        0xF0000EFF,
    ):
        signal(g, error, m)


def nested(g):
    """An error in the program's own handler for errors."""
    (m,) = make_modules(g, 'h')
    for _ in range(3):
        g('Handler_PushEnvironment')
    g.set_policy(handler_of(m), 2, LEAVE)
    signal(g, 6, m)
    signal(g, some_error(g), m)
    g.set_policy(handler_of(m), 2, 0)
    signal(g, 5, m)
    for _ in range(3):
        g('Handler_PopEnvironment')
    signal(g, 5, m)  # there is no program


def waiting(g, event):
    """An event is waiting when something else happens."""
    (m,) = make_modules(g, 'h')
    g('Handler_PushEnvironment')
    g('Handler_SetEventStatus', event, 2)
    number = {128: 10, 255: 11}.get(event, event)
    g('Handler_EventHappened', number)
    g('Handler_EventHappened', number)
    signal(g, 5, m)
    g('Handler_Abandon', 0x80001111)
    g.happen(number, 1, 2, 3)
    g('Handler_ServeEvents', PLACE)


EVENTS = *range(10), 128, 255
WORDS = WORD_A, WORD_B, WORD_C, 0, WORD_A + 1, 0x1000000, 0xFFFFFC


def variables(g, x):
    g('Handler_PushEnvironment')
    call = lambda *a: g(f'Handler_{x}ControlEventVariable', *a)
    for event in (0, 6, 255, 10, 256):
        for word in WORDS:
            for action in range(6):
                call(event, action, word, 0x55)
        for word in (WORD_A, WORD_B, WORD_C):
            call(event, 0, word, 0x1000 + word % 64)
            call(event, 1, word, 0)
        for _ in range(2):
            g('Handler_EventHappened', {255: 11, 10: 0, 256: 0}.get(event, event))
        for word in (WORD_A, WORD_B, WORD_C):
            call(event, 4, word, 0)
            call(event, 4, word, 0)
        for value in (0x7FFFFFFF, 0x80000000, 0xFFFFFFFF):
            g.poke(WORD_A, struct.pack('<I', value))
            call(event, 4, WORD_A, 0)
            call(event, 4, WORD_A, 0)
        for word in (WORD_B, WORD_A):
            for action in (2, 3, 2, 3):
                call(event, action, word, 0)


def status(g, x):
    g('Handler_PushEnvironment')
    for event in (*EVENTS, 10, 11, 127, 256, 0xFFFFFFFF):
        for value in (0, 1, 2, 2, 1, 0, 3, 0xFFFFFFFF):
            g(f'Handler_{x}SetEventStatus', event, value)
            g(f'Handler_{x}EventStatus', event)


def programs(g, outer, inner, happens):
    """One program runs inside another, and an event happens in it."""
    for i, (event, value) in enumerate(outer):
        g('Handler_SetEventStatus', event, value)
        g('Handler_ControlEventVariable', event, 0, WORD_A + 4 * i, 0x77)
    g('Handler_PushEnvironment')
    for event in EVENTS:
        g('Handler_SetEventStatus', event, dict(inner).get(event, 0))
        g('Handler_EventStatus', event)
    for event in happens:
        g('Handler_EventHappened', event)
    g('Handler_PopEnvironment')
    for event in EVENTS:
        g('Handler_EventStatus', event)
    g('Handler_EventHappened', 6)
    g('Handler_PopEnvironment')


def chains(g, x, rnd):
    g('Handler_PushEnvironment')
    events = rnd.sample(EVENTS, 3)
    for e in events:
        g('Handler_SetEventStatus', e, 1)
    off = next(e for e in EVENTS if e not in events)
    g('Handler_SetEventStatus', off, 0)
    g(f'Handler_{x}DeclareEventHandler', 0x11119000, off, 0, 7)
    g.happen({128: 10, 255: 11}.get(off, off), 1, 2, 3)
    g('Handler_ServeEvents', PLACE)
    procedures = [(0x11119000 * k, h) for k in (1, 2) for h in (0, 1, 2)]
    for _ in range(40):
        k, e, (p, h) = rnd.randrange(10), rnd.choice(events), rnd.choice(procedures)
        if k < 5:
            g(f'Handler_{x}DeclareEventHandler', p, e, rnd.choice((0, 0, 0, 1, 1, 1, 2, 3)), h)
        elif k < 8:
            g(f'Handler_{x}RemoveEventHandler', p, e, h)
        else:
            number = {128: 10, 255: 11}.get(e, e)
            g('Handler_EventHappened', number)
            for _ in range(rnd.randrange(3)):
                g.happen(number, *(rnd.getrandbits(32) for _ in range(3)))
            g.happen(rnd.randrange(12), 0, 0, 0)
            g('Handler_ServeEvents', PLACE)
    for e in (300, 11):
        g(f'Handler_{x}DeclareEventHandler', 1, e, 0, 0)
        g(f'Handler_{x}RemoveEventHandler', 1, e, 0)


def full(g, left):
    """There is little room in the heap."""
    g('Store_SetHeapEnd', g.words(g.sb + calls_original.HEAP_END, 1)[0] + left)
    for _ in range(4):
        g('Handler_PushEnvironment')
        for i in range(6):
            g('Handler_DeclareEventHandler', 0x11119000, 6, 0, i)


def starting(g, words):
    if g.mine():
        try:
            begin(g, words)
            g('Handler_PushEnvironment')
        except Over:
            pass


def in_event(g):
    """An error in an event handler: the event is still being served, as far as Handler knows."""
    (m,) = make_modules(g, 'h')
    g('Handler_PushEnvironment')
    g.put_words(g.handler + 20, 1)
    g.record('IN_EVENT', (1,), 0, 0, 0, b'')
    signal(g, 5, m)
    signal(g, 5, m)


def console(g):
    """The console stops for an event."""
    g('Handler_PushEnvironment')
    h = g('IO_FindUpdate', *string(g, 'tt:'))
    g('Handler_SetEventStatus', 6, 2)
    g('IO_SBlockWrite', VAR, h, 3, *string(g, 'abc')[:1])
    g.set_keys(b'ab\r')
    g('Handler_EventHappened', 6)
    g('IO_SBlockWrite', VAR, h, 3, *string(g, 'abc')[:1])


def by_hand(g):
    for kinds in CHAINS:
        for level in range(-1, min(len(kinds), 3)):
            for answers in ANSWERS if level >= 0 else [{}]:
                session(g, signals, g, kinds, level, answers)
    for f in (broken, no_stream, messages, nested, in_event, console):
        session(g, f, g)
    for event in EVENTS:
        session(g, waiting, g, event)
    for x in ('', 'X'):
        session(g, variables, g, x)
        session(g, status, g, x)
        for i in range(12):
            session(g, chains, g, x, random.Random(1984 + i))
    for outer in ((), ((6, 1),), ((6, 2),), ((6, 2), (0, 1), (255, 2)), ((3, 0), (6, 0))):
        for inner in ((), ((6, 1),), ((6, 2),), ((6, 2), (3, 2), (128, 1))):
            for happens in ((), (6,), (3, 6)):
                session(g, programs, g, outer, inner, happens)
    for left in (0, 100, 380, 500, 800, 1600):
        session(g, full, g, left)
    for words in (0, 7, 8, 1000, 9999, 10001):
        starting(g, words)


STOPS = {a: n for a, n in io_original.STOPS.items() if a != 0xB1D4} | {
    0xB1D4: 'signal',
    0xBACB: 'ended',
    0xBAF8: 'resumed',
} | {a: name for a, (name, _) in REPLACED.items()}  # fmt: skip


def one_part(arguments, part, parts):
    with acorn(arguments[0], STOPS) as p:
        p.limit = 5
        g = HandlerRig(p, part, parts)
        start_modules(p)
        by_hand(g)
        calls_original.start(g)
    return g.lines


def main():
    started = time.time()
    path, lines = error_original.run_parts(__file__, one_part, 2)
    name = 'handler_original.py'
    error_original.write_calls(path, 'handler_calls', name, lines)
    names = [*SETTINGS, 'IN_EVENT', *HANDLER, 'HANDLER_END']
    error_original.write_names(path.with_name('handler_names.h'), name, 'P_STREAM_END', names)
    error_original.report(lines, started, HANDLER)


if __name__ == '__main__':
    main()
