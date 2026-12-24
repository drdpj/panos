"""Run Acorn's own devices for the printer and the serial port (Panos 1.40) in Beebium, and save what each call does.

usage: port_original.py PanData port_vectors.h [PARTS]     it also writes port_names.h beside it
See io_original.py and file_original.py. The devices make operating system calls, and Python answers those. The serial port has
nothing at every third call, and then the next letter: calls_stand_ins.c does the same. No name has a '#' for the printer, as
that needs a network. Where the serial device writes to the Tube itself, Python takes the character.
"""

import random
import time

import calls_original
import error_original
import file_original
import store_device_original
from acorn import BASE, MODS, acorn
from calls_original import BUF, INFO, VAR, Over
from error_original import start_modules, string
from file_original import FileRig
from io_original import look

PRINTER, SERIAL = 43, 44
PRINTER_START, SERIAL_START, ADD = 0x13FE4, 0x14552, (34, 0xDF20)
DRIVERS = {'lp': (PRINTER, 0x13BFF), 'rawlp': (PRINTER, 0x13BFF), 'printer': (PRINTER, 0x13BFF), 'rs423': (SERIAL, 0x142DC)}  # fmt: skip
STREAMS = {'printer': (PRINTER, 0x1422C), 'serial': (SERIAL, 0x1439D)}
FLUSHES = (0x13FF7, 0x14003)  # io_original.py has replaced these
TUBE_LOOP, TUBE_NEXT = 0x144F4, 0x14505
NAME_AT = 0x5700  # this isn't in the memory that is compared
BLOCK = BUF + 0x400


class PortRig(FileRig):
    procedures = FileRig.procedures | {'Ports_Start': (*ADD, 0)}
    no_result = FileRig.no_result | {'Ports_Start'}

    def __init__(s, p, part, parts):
        super().__init__(p, part, parts)
        code = lambda m, a: MODS + 16 * (m - 1) | (a - p.r.mods[m - 1]['code']) << 16
        s.drivers = {name: code(*at) for name, at in DRIVERS.items()}
        found = [s.drivers['lp'], code(*STREAMS['printer']), s.drivers['rs423'], code(*STREAMS['serial'])]  # fmt: skip
        s.codes |= {address: 0x0ACE0000 + 20 + i for i, address in enumerate(found)}
        p.hooks |= {'call': s.call, 'tube': s.tube}

    def begin(s):
        s.reads = 0
        for a in FLUSHES:
            s.p.bus.write(BASE + a, bytes.fromhex('3200'))
        super().begin()

    def call(s, p):
        """An operating system call: write a character, or OS_BYTE."""
        g = p.regs
        if g['R0'] == 1:
            s.note(bytes([g['R1'] & 255]))
            return p.c.cpu.update(PC=g['PC'] + 2, PSR=g['PSR'] & ~0x20)
        if g['R1'] & 255 != 145:
            return s.osbyte(p)
        s.note(bytes((ord('B'), 145, g['R2'] & 255)))
        s.reads += 1
        empty = s.reads % 3 == 0
        p.c.cpu.update(R3=ord('A') + s.reads % 26, PC=g['PC'] + 2, PSR=g['PSR'] & ~0x21 | empty)

    def tube(s, p):
        g = p.regs
        (text,) = s.words(g['FP'] - 16, 1)
        s.note(s.read(text + g['R6'], 1))
        p.c.cpu.update(R6=g['R6'] + 1, PC=BASE + TUBE_NEXT)

    def real_arguments(s, n, args):
        if n != 'Ports_Start':
            return super().real_arguments(n, args)
        # The original does this before IO starts, and prints the empty buffer then. The C can't, so wait until now.
        for a in FLUSHES:
            s.p.bus.write(BASE + a, bytes(s.p.image[a : a + 2]))
        s.p.call(PRINTER, PRINTER_START)
        s.p.call(SERIAL, SERIAL_START)
        for name, driver in s.drivers.items():
            s.p.bus.write(NAME_AT, name.encode() + b'\0')
            if name != 'rs423':
                s.p.call(*ADD, NAME_AT, len(name), driver)
        return NAME_AT, len('rs423'), s.drivers['rs423']

    def clear_unset(s, n, args, text):
        super(FileRig, s).clear_unset(n, args, text)


# ---- Sessions ----

FINDS = 'Input', 'Output', 'Update'
NAMES = 'lp:', 'rawlp:', 'printer:', 'RawLp:abc', 'rs423:', 'RS423:x', 'rs423#1:', 'null:'
TEXTS = [
    b'', b'\n', b'one line\n', b'a\tb\tc\n', b'\t\t', b'no end', b'\r\n\x01\x7f\xff', b'x' * 99, b'x' * 100, b'x' * 101,
    b'x' * 99 + b'\n' + b'y' * 30, b'ab\n' * 60, b'\ta\t' * 50, b'x' * 19 + b'\tz\n', b'x' * 18 + b'\tz\n' + b'y' * 60,
]  # fmt: skip


def begin(g):
    error_original.start(g, size=256)
    g.set_now(store_device_original.NOW)
    g('IO_Initialise')
    g('Ports_Start')
    g('IO_AddDevice', *string(g, ''))  # Panos needs it to find the default device
    g('IO_SetTabs', *string(g, '*       ' * 6))


def session(g, f, *arguments):
    if g.mine():
        try:
            begin(g)
            f(g, *arguments)
        except Over:
            pass


def find(g, kind, name):
    return g(f'IO_Find{kind}', *string(g, name))


def write_text(g, stream, text):
    g.poke(BLOCK, text or b'?')
    g('IO_SBlockWrite', VAR, stream, len(text), BLOCK)


def every_function(g, name, kind):
    g('IO_DeviceType', INFO, *string(g, name))
    g('IO_FullDeviceType', INFO, *string(g, name))
    stream = find(g, kind, name)
    if not stream:
        return
    look(g, stream)
    find(g, kind, name)
    for c in b'q\tr\nab':
        g('IO_SWriteByte', stream, c)
    write_text(g, stream, b'one\ttwo\nthree')
    g('IO_SFlushOutput', stream)
    for n in ('SCurrentByte', 'SReadByte', 'EndOfFile', 'SReadByte', 'SReadByte'):
        g(f'IO_{n}', stream)
    for length in (0, 1, 7):
        g('IO_SBlockRead', VAR, stream, length, BLOCK)
    g('IO_BytesOutstanding', VAR, stream)
    g('IO_GetFileOffset', VAR, stream)
    g('IO_SetFileOffset', stream, 5)
    g('IO_SelectUpdate', stream)
    g('IO_WriteByte', 65)
    g('IO_CloseStream', stream)
    stream = find(g, kind, name)
    g('IO_PushEnvironment')
    find(g, 'Output', 'lp:')
    g('IO_PopEnvironment')


def print_text(g, name, text):
    stream = find(g, 'Output', name)
    write_text(g, stream, text)
    write_text(g, stream, text[::-1])
    for c in text[-5:]:
        g('IO_SWriteByte', stream, c)
    g('IO_CloseStream', stream)
    save(g, name, text)


def save(g, name, text):
    g.poke(BLOCK, text or b'?')
    g('File_SaveFile', *string(g, name), len(text), BLOCK)


def files(g, name):
    save(g, name, b'saved\n')
    g('File_LoadFile', *string(g, name), 100, BLOCK)
    g('File_CreateFile', *string(g, name), 9)
    g('File_DeleteFile', *string(g, name))
    stream = find(g, 'Output', name)
    save(g, name, b'while it is open')
    if stream:
        g('IO_CloseStream', stream)


def by_chance(g, rnd):
    streams = []
    for _ in range(40):
        what = rnd.randrange(9)
        if what < 2 or not streams:
            streams.append(find(g, rnd.choice(FINDS), rnd.choice(NAMES[:6])) or 0)
        elif what == 2:
            g('IO_CloseStream', streams.pop(rnd.randrange(len(streams))))
        elif what < 5:
            text = bytes(rnd.choice(b'abc\t\n') for _ in range(rnd.choice((3, 20, 70))))
            write_text(g, rnd.choice(streams), text)
        elif what == 5:
            g('IO_SWriteByte', rnd.choice(streams), rnd.choice(b'ab\t\n'))
        elif what == 6:
            g('IO_SReadByte', rnd.choice(streams))
        elif what == 7:
            g('IO_SBlockRead', VAR, rnd.choice(streams), rnd.randrange(12), BLOCK)
        else:
            save(g, rnd.choice(NAMES[:4]), rnd.choice(TEXTS))


def every_session(g):
    for name in NAMES:
        for kind in FINDS:
            session(g, every_function, name, kind)
        session(g, files, name)
    for text in TEXTS:
        for name in 'lp:', 'rawlp:', 'rs423:':
            session(g, print_text, name, text)
    for i in range(40):
        session(g, by_chance, random.Random(423 + i))


CALLS = [
    0x1407D, 0x1409E, 0x140CB, 0x14109, 0x1411C, 0x1412D, 0x1414E, 0x1416F, 0x14182, 0x14193, 0x1443C, 0x14475, 0x144A0, 0x144B5,
    0x144D0,
]  # fmt: skip


def one_part(arguments, part, parts):
    stops = file_original.STOPS | dict.fromkeys(CALLS, 'call') | {TUBE_LOOP: 'tube'}
    with acorn(arguments[0], stops) as p:
        p.limit = 5
        p.writable = {f'R{i}' for i in range(8)} | {'FP', 'SP', 'SB', 'MOD', 'PC', 'PSR'}
        g = PortRig(p, part, parts)
        start_modules(p)
        p.call(21, 0x6D8A)
        every_session(g)
        calls_original.start(g)
    return g.lines


def main():
    started = time.time()
    path, lines = error_original.run_parts(__file__, one_part, 2)
    name = 'port_original.py'
    error_original.write_calls(path, 'port_calls', name, lines)
    error_original.write_names(path.with_name('port_names.h'), name, 'P_LOADER_END', ['Ports_Start', 'PORT_END'])  # fmt: skip
    error_original.report(lines, started, ['Ports_Start'])


if __name__ == '__main__':
    main()
