"""Runs small programs in 32016 code in all of Panos, as an ordinary program, and compares what they write.

usage: run_test.py RUN_TOOL FOLDER
"""

import pathlib
import re
import subprocess
import sys

import images

PLACE = r'Executing at PC: 16_[0-9A-F]{6} in module 16_1010 \(offset 16_[0-9A-F]{6}\)'
TRAP = [
    r'\*\*\* Exception: %s',
    r'\*\*\* Detecting facility: 32000',
    r'Registers \(in hexadecimal\):',
]
TRAP += [r' +(PC|R0|R4|PSR|F0|F4|FSR): .*'] * 7 + [PLACE]


def trap(name):
    return [TRAP[0] % name, *TRAP[1:]]


EXPECTED = {  # what is typed, and what comes after it. Each line is a regular expression
    'hello': ['Hello from 32016 code'],
    'result': [r'\+\+\+ Error -5'],
    'divide': trap('Divide by zero trap'),
    'handled': ['went on after the division'],
    'signals': [r'\*\*\* Exception: .*', r'\*\*\* Detecting facility: IO', PLACE],
    'floats': ['two thirds', *trap('Floating point error trap')],
}
EXPECTED['nested'] = [*EXPECTED['hello'], 'hello has ended', *trap('Divide by zero trap')]
EXPECTED['nested'] = [r.replace('1010', '1020') for r in EXPECTED['nested']]
EXPECTED['nested'] += ['divide has ended', 'result has ended']


def matches(want, got):
    return len(want) == len(got) and all(map(re.fullmatch, want, got))


def main():
    tool, folder = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2])
    folder.mkdir(parents=True, exist_ok=True)
    disc = folder / 'programs.dat'
    images.make_disc(disc)
    typed = ''.join(f'{name}\n' for name in EXPECTED)
    r = subprocess.run([tool, disc], input=typed, capture_output=True, text=True, timeout=60)
    parts = re.split(r'^-> *(.*)$', r.stdout, flags=re.M)
    bad = r.returncode != 0
    for name, got in zip(parts[1::2], parts[2::2]):
        lines = [line.rstrip() for line in got.splitlines() if line.strip()]
        if name and not matches(EXPECTED.pop(name), lines):
            print('FAILED:', name, *lines, sep='\n    ')
            bad = True
    bad |= bool(EXPECTED)
    print(len(images.PROGRAMS) - 1, 'programs in 32016 code,', 'PROBLEM' if bad else '0 failed')
    return bad


if __name__ == '__main__':
    sys.exit(main())
