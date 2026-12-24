"""Run the 6502 code that Edit has for the BBC Micro, and compare what it does with io/io_edit.c.

usage: edit_code.py Edit6502-bbc OUTPUT_FOLDER

The first is Acorn's file, so it isn't here. The 6502 is this small interpreter, which has only the instructions that
are used, and Python does the few operating system calls. Every key is tried with and without Shift and Ctrl, and so is
every character written to the screen. Needs gcc.
"""

import pathlib
import subprocess
import sys

TOP = pathlib.Path(__file__).resolve().parent.parent.parent
BASE, START, INSERT, WRITE, OSBYTE = 0x2900, 0x2A00, 0x2B69, 0x2C58, 0xFFF4
OLD_INSERT, OLD_WRITE, EVENT, END = 0xE4B3, 0xE0A4, 0xFFBF, 0x3FF0
VARIABLES, VDU_QUEUE = 0x190, 218
C, Z, N = 1, 2, 128


class Machine:
    def __init__(s, code):
        s.memory = bytearray(0x10000)
        s.memory[BASE : BASE + len(code)] = code
        for vector, address in (
            (0x20E, OLD_WRITE),
            (0x22A, OLD_INSERT),
            (0x220, EVENT),
            (0x204, 0xDC93),
        ):
            s.memory[vector : vector + 2] = address.to_bytes(2, 'little')
        s.status, s.own_key, s.written = 0x20, True, []

    def word(s, a):
        return s.memory[a] | s.memory[a + 1] << 8

    def push(s, v):
        s.memory[0x100 + s.sp] = v & 255
        s.sp -= 1

    def pop(s):
        s.sp += 1
        return s.memory[0x100 + s.sp]

    def flags(s, v):
        s.p = s.p & ~(Z | N) | (0 if v & 255 else Z) | v & N
        return v & 255

    def os_byte(s):
        number = s.a
        if number == 0x81:  # is a key down?
            s.x = s.y = 255 if s.own_key else 0
        elif number == 202 and s.x == 0 and s.y == 255:
            s.x = s.status
        else:
            old = s.memory[VARIABLES + number]
            s.memory[VARIABLES + number] = old & s.y ^ s.x
            s.x = old

    def call(s, address, a=0, x=0, y=0):
        """Returns the address in the operating system that it ends at, or None if it returns."""
        s.a, s.x, s.y, s.p, s.sp, s.pc = a, x, y, 0, 0xFF, address
        s.push(END - 1 >> 8)
        s.push(END - 1)
        while True:
            if s.pc == OSBYTE:
                s.os_byte()
                s.pc = s.pop() + (s.pop() << 8) + 1
            elif s.pc == OLD_WRITE:
                s.written.append(s.a)
                s.pc = s.pop() + (s.pop() << 8) + 1
            elif s.pc >= 0xC000:
                return s.pc
            if s.pc == END:
                return None
            if s.pc < 0xC000:
                s.step()

    def step(s):
        op, m = s.memory[s.pc], s.memory
        low, word = m[s.pc + 1], s.word(s.pc + 1)
        s.pc += 1
        branch = {0x90: not s.p & C, 0xB0: s.p & C, 0xD0: not s.p & Z, 0xF0: s.p & Z, 0x30: s.p & N}
        two = {0xA9: 'a', 0xA2: 'x', 0xA0: 'y'}
        absolute = {0xAD: 'a', 0xAE: 'x', 0xAC: 'y', 0x8D: 'a', 0x8E: 'x', 0x8C: 'y'}
        move = {0x8A: 'ax', 0x98: 'ay', 0xAA: 'xa', 0xA8: 'ya'}
        if op in branch:
            s.pc += 1 + (((low ^ 128) - 128) if branch[op] else 0)
        elif op in two:
            setattr(s, two[op], s.flags(low))
            s.pc += 1
        elif op in absolute:
            s.pc += 2
            if op & 0x20:
                setattr(s, absolute[op], s.flags(m[word]))
            else:
                m[word] = getattr(s, absolute[op])
        elif op in move:
            setattr(s, move[op][0], s.flags(getattr(s, move[op][1])))
        elif op in (0xBC, 0xBD):  # LDY and LDA, with X
            setattr(s, 'ya'[op & 1], s.flags(m[word + s.x]))
            s.pc += 2
        elif op == 0x9D:
            m[word + s.x] = s.a
            s.pc += 2
        elif op == 0x7D:  # ADC, with X
            total = s.a + m[word + s.x] + (s.p & C)
            s.p = s.p & ~C | total >> 8
            s.a = s.flags(total)
            s.pc += 2
        elif op in (0xEE, 0xCE):
            m[word] = m[word] + (1 if op == 0xEE else -1) & 255
            s.flags(m[word])
            s.pc += 2
        elif op in (0xC9, 0xE0, 0xCD):
            of, by = (s.x if op == 0xE0 else s.a), (m[word] if op == 0xCD else low)
            s.p = s.p & ~C | (of >= by)
            s.flags(of - by)
            s.pc += 2 if op == 0xCD else 1
        elif op == 0x2C:  # BIT
            s.p = s.p & ~(Z | N) | (0 if s.a & m[word] else Z) | m[word] & N
            s.pc += 2
        elif op == 0x49:
            s.a = s.flags(s.a ^ low)
            s.pc += 1
        elif op == 0x2A:  # ROL A
            s.a, s.p = s.a << 1 | s.p & C, s.p & ~C | s.a >> 7
            s.a = s.flags(s.a)
        elif op == 0xE8:
            s.x = s.flags(s.x + 1)
        elif op in (0x48, 0x08):
            s.push(s.a if op == 0x48 else s.p)
        elif op == 0x68:
            s.a = s.flags(s.pop())
        elif op == 0x28:
            s.p = s.pop()
        elif op == 0x18:
            s.p &= ~C
        elif op == 0x78:
            pass
        elif op == 0x4C:
            s.pc = word
        elif op == 0x6C:
            s.pc = s.word(word)
        elif op == 0x20:
            s.push(s.pc + 1 >> 8)
            s.push(s.pc + 1)
            s.pc = word
        elif op == 0x60:
            s.pc = s.pop() + (s.pop() << 8) + 1
        else:
            raise NotImplementedError(f'{op:02X} at {s.pc - 1:04X}')


def original(code):
    """What the original does, as edit_code.c writes it."""
    machine = Machine(code)
    machine.call(START)
    lines = [f'variable {n} {machine.memory[VARIABLES + n]}' for n in range(166, 256)]
    for status in 0x20, 0x28, 0x60, 0x68:
        for key in range(256):
            for own in False, True:
                machine.status, machine.own_key = status, own
                end = machine.call(INSERT, key)
                lines.append(str(-1 if end == EVENT else machine.a))
    for c in range(256):
        machine.written = []
        for each in ([c] if c != 127 else []) + [127, c]:
            machine.call(WRITE, each)
        lines.append('write' + ''.join(f' {w:02x}' for w in machine.written))
    return lines


def main():
    code, output = pathlib.Path(sys.argv[1]).read_bytes(), pathlib.Path(sys.argv[2])
    program = output / 'edit_code.exe'
    sources = [TOP / 'tests/real/edit_code.c', *(TOP / 'io').glob('*.c')]
    subprocess.run(['gcc', '-Wall', '-Wextra', *map(str, sources), '-o', str(program)], check=True)
    ours = subprocess.run([program], capture_output=True, text=True, check=True).stdout.splitlines()
    theirs = original(code)
    known = {n for n in range(166, 256)} - {
        219,
        *range(221, 230),
        237,
    }  # what isn't set was never known
    different = [(a, b) for a, b in zip(theirs, ours, strict=True) if a != b and not (a.startswith('variable') and int(a.split()[1]) in known)]  # fmt: skip
    for a, b in different[:20]:
        print('Acorn:', a, '  ours:', b)
    print(len(theirs), 'keys, characters and variables,', len(different), 'failed')
    return len(different) > 0


if __name__ == '__main__':
    sys.exit(main())
