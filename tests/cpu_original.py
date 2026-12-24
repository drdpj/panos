"""Record what the 32016 in Beebium does with random instructions, for tests/cpu_tests.c.

usage: cpu_original.py PanData OUTPUT.h PARTS [CASES]

Each instruction is obeyed by itself, from a state that cpu_cases.py makes from the number of the case. What is kept is
a sum of all the registers and memory afterwards. Beebium's 32016 has been checked against a real one, faults and all.
"""

import json
import pathlib
import struct
import subprocess
import sys
import time

from cpu_cases import CODE, MODULE, STRINGS, WINDOW, WINDOW_SIZE, State, case

CASES = 15000
INTERRUPT_STACK = 0x5F00
TRAPS = {3, 4, 5, 6, 7, 8, 10}


def sum_of(data):
    """The same as sum_of in cpu_state.c."""
    total = 0x811C9DC5
    for b in data:
        total = (total ^ b) * 0x01000193 & 0xFFFFFFFF
    return total


class Processor:
    def __init__(s, p):
        s.p, s.cpu, s.step = p, p.c.cpu, p.c.debugger.step
        base = s.cpu.registers['INTBASE']
        words = struct.unpack('<16I', p.bus.read(base, 64))
        code = {m: struct.unpack('<I', p.bus.read(m + 8, 4))[0] for m in {w & 0xFFFF for w in words}}  # fmt: skip
        s.traps = {code[words[n] & 0xFFFF] + (words[n] >> 16): n for n in TRAPS}

    def obey(s, state, code):
        """Returns everything that the instruction could change, in the order that cpu_state.c has."""
        before = dict(PSR=state.psr, SP0=INTERRUPT_STACK, SP1=state.sp, FP=state.fp, SB=state.sb)
        before |= dict(MOD=WINDOW + MODULE, FSR=state.fsr, PC=WINDOW + CODE)
        before |= {f'R{i}': v for i, v in enumerate(state.r)} | {f'F{i}': v for i, v in enumerate(state.f)}  # fmt: skip
        s.p.bus.write(WINDOW, bytes(state.window(code)))
        s.cpu.update(**before)
        s.step(1)
        g = s.cpu.registers
        while (
            state.kind == STRINGS and g['PC'] == before['PC']
        ):  # it stops after each element, for interrupts
            s.step(1)
            g = s.cpu.registers
        trap, pc, module, psr, sb = s.traps.get(g['PC'], 0), g['PC'], g['MOD'], g['PSR'], g['SB']
        if trap:
            pc, module, psr = struct.unpack('<IHH', s.p.bus.read(g['SP0'], 8))
            sb = state.sb
        fsr = g['FSR']
        if (
            code[0] == 0x3E and code[1] & 0x20
        ):  # ROUND, TRUNC and FLOOR: the FPU is sometimes wrong about rounding
            fsr &= ~0x47
        registers = [trap, pc, g['SP1'], g['FP'], sb, module, psr & 0xFF, fsr]
        registers += [g[f'{k}{i}'] for k in 'RF' for i in range(8)]
        return registers, bytes(s.p.bus.read(WINDOW, WINDOW_SIZE))


def one_part(image, output, part, parts, cases):
    from acorn import acorn

    results = []
    with acorn(image) as p:
        processor = Processor(p)
        for seed in range(part, cases, parts):
            kind, code = case(seed)
            registers, memory = processor.obey(State(seed, kind), code)
            results.append([seed, kind, code.hex(), registers, memory.hex()])
    pathlib.Path(f'{output}.{part}').write_text(json.dumps(results))


def write_header(output, results):
    lines = ['/* Written by cpu_original.py. */', 'static const struct cpu_case cases[] = {']
    for _, kind, code, registers, memory in results:
        total = sum_of(struct.pack('<24I', *registers) + bytes.fromhex(memory))
        data = ', '.join(f'0x{b:02X}' for b in bytes.fromhex(code))
        lines.append(f'    {{0x{total:08X}, {kind}, {len(code) // 2}, {{{data}}}}},')
    pathlib.Path(output).write_text('\n'.join([*lines, '};', '']))


def main():
    image, output, parts, *rest = sys.argv[1:]
    parts, cases = int(parts), int(rest[0]) if rest else CASES
    if len(rest) > 1 and rest[1].isdigit():
        return one_part(image, output, int(rest[1]), parts, cases)
    started = time.time()
    running = [subprocess.Popen([sys.executable, __file__, image, output, str(parts), str(cases), str(i)]) for i in range(parts)]  # fmt: skip
    if any([r.wait() for r in running]):
        sys.exit('a part failed')
    results = []
    for i in range(parts):
        path = pathlib.Path(f'{output}.{i}')
        results += json.loads(path.read_text())
        path.unlink()
    results.sort()
    write_header(output, results)
    if '--keep' in rest:
        pathlib.Path(f'{output}.json').write_text(json.dumps(results))
    print(f'{len(results)} instructions, {time.time() - started:.0f} s')


if __name__ == '__main__':
    main()
