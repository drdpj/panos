"""Test streams on files, through the devices in disc/, with random changes.

usage: stream_test.py FILE_TOOL DISC_TOOL FOLDER

The tools are built from file_tool.c and disc_tool.c. FOLDER is for files that can be lost. Some streams are open at
once, for reading, writing or both. A list kept here says what each step should give, and what is in every file.
"""

import pathlib
import random
import sys
from concurrent.futures import ThreadPoolExecutor

from device_test import image_of, obey

FILE_TOOL, DISC_TOOL, FOLDER = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
SESSIONS, STEPS, FILES = 200, 160, 5
SIZES = 0, 1, 7, 100, 511, 512, 513, 1000, 2500
LETTERS = 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789'
WRONG, AT_END = 'f0303e05', 'f0303e09'
ALREADY_OPEN, NOT_FOUND, LOCKED = '0f0fe16', '0f0fe03', '0f0fe18'


class Stream:
    """What a stream should do. "text" is all of its file, as the stream has it."""

    def __init__(self, name, mode, text):
        self.name, self.mode, self.text, self.at = name, mode, text, 0


class Streams:
    def __init__(self, rnd):
        self.rnd, self.files, self.open = rnd, {}, [None] * 4

    def some_text(self):
        size = self.rnd.choice(SIZES)
        start = self.rnd.randrange(50)
        return ((LETTERS * 60)[start : start + size]) if size else ''

    def steps_to_open(self, number):
        name, mode = f'f{self.rnd.randrange(FILES)}-txt', self.rnd.choice('rwuu')
        command = f'open\t$.{name}\t{mode}\t{number}'
        # A file of up to 2 KB that is only read is held whole, and isn't open. An empty one can't be held.
        others = [
            s
            for s in self.open
            if s and s.name == name and not (s.mode == 'r' and 0 < len(s.text) <= 2048)
        ]
        if mode != 'w' and name not in self.files:
            return command, NOT_FOUND, []
        if any(mode != 'r' or s.mode != 'r' for s in others):
            return command, ALREADY_OPEN, []
        if mode == 'w':
            self.files[name] = ''
        self.open[number] = Stream(name, mode, self.files[name])
        return command, '0', []

    def read(self, s, number):
        """Not for a stream that has just written at the end, which a program must move first."""
        size = self.rnd.choice(SIZES)
        command = f'read\t{number}\t{size:x}'
        if s.mode == 'w':
            return command, WRONG, ['']
        got = s.text[s.at : s.at + size]
        s.at += len(got)
        return command, AT_END if len(got) < size else '0', [got]

    def write(self, s, number):
        text = self.some_text()
        command = f'write\t{number}\t{text}'
        if s.mode == 'r':
            return command, WRONG, []
        if text:
            s.text = s.text.ljust(s.at, '\0')  # after moving past the end
        s.text = s.text[: s.at] + text + s.text[s.at + len(text) :]
        s.at += len(text)
        self.files[s.name] = s.text
        return command, '0', []

    def seek(self, s, number):
        s.at = self.rnd.choice((0, len(s.text), self.rnd.randrange(len(s.text) + 1)))
        if s.mode == 'w' and self.rnd.random() < 0.2:
            s.at = len(s.text) + self.rnd.randrange(1, 1500)
        # For a stream that reads and writes, moving to the end may give an error, as Acorn's does.
        return (
            f'seek\t{number}\t{s.at:x}',
            None if s.mode == 'u' and s.at == len(s.text) else '0',
            [],
        )

    def where(self, s, number):
        return f'where\t{number}\t', '0', [f'{s.at:x}']

    def end(self, s, number):
        at_end = s.at >= len(s.text)
        return f'end\t{number}\t', WRONG if s.mode == 'w' else str(int(at_end)), []

    def close(self, s, number):
        self.open[number] = None
        return f'close\t{number}\t', '0', []

    def step(self):
        number = self.rnd.randrange(4)
        s = self.open[number]
        if not s:
            return self.steps_to_open(number)
        kinds = (
            [self.read] * 3
            + [self.write] * 4
            + [self.seek] * 3
            + [self.where, self.end, self.close]
        )
        return self.rnd.choice(kinds)(s, number)


def session(case):
    device, seed = case
    rnd, image = random.Random(seed), image_of(device, f'stream{seed}')
    streams = Streams(rnd)
    steps = [streams.step() for _ in range(STEPS)]
    steps += [streams.close(s, i) for i, s in enumerate(streams.open) if s]
    steps += [(f'load\t$.{n}', '0', [t]) for n, t in streams.files.items()]
    commands = [f'cd\t{device}:$'] + [s[0] for s in steps]
    for i, ((command, want, lines), (result, got)) in enumerate(
        zip(steps, obey(FILE_TOOL, image, commands)[1:])
    ):
        right = want is None or result == want or (len(want) == 7 and result.endswith(want))
        if not right or got != lines:
            shown = [x[:40] for x in got], [x[:40] for x in lines]
            return [
                f'{device} {seed}, step {i}: {command[:50]!r}: {result} {shown[0]}, not {want} {shown[1]}'
            ]
    image.unlink()
    return []


def locked():
    """A locked file can be read, but not opened in the other ways."""
    problems = []
    for device in ('adfs', 'host'):
        image = image_of(device, 'locked')
        commands = [
            'save\t$.a\ttext',
            'lock\t$.a',
            'open\t$.a\tu\t0',
            'open\t$.a\tw\t0',
            'open\t$.a\tr\t0',
            'load\t$.a',
        ]
        results = [r for r, _ in obey(FILE_TOOL, image, commands)]
        if [r[-7:] for r in results] != ['0', '0', LOCKED, LOCKED, '0', '0']:
            problems.append(f'{device}, a locked file: {results}')
        image.unlink()
    return problems


def main():
    FOLDER.mkdir(parents=True, exist_ok=True)
    cases = [(d, seed) for d in ('adfs', 'host') for seed in range(SESSIONS)]
    with ThreadPoolExecutor(6) as pool:
        problems = [p for found in pool.map(session, cases) for p in found]
    problems += locked()
    print('\n'.join(problems[:12]))
    print(
        f'{len(cases) * STEPS} steps with streams in {len(cases)} sessions, {len(problems)} failed'
    )
    sys.exit(bool(problems))


if __name__ == '__main__':
    main()
