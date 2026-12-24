"""Types at the kernel in QEMU, as at a real keyboard, and looks at its screen. The programs called keys_*.py use it.

QEMU's monitor presses the keys. The screen's text is read from the copy that x86/video.c or pi/text.c keeps.

If PI is the name of one of QEMU's Raspberry Pis, such as raspi3b, the kernel is for that and not for x86. QEMU_PI can say
where qemu-system-aarch64 is.
"""

import os
import pathlib
import re
import socket
import subprocess
import sys
import time

PI = os.environ.get('PI')
# What the command "crash" does. A Pi doesn't mind a division by 0, so there it is something else.
FAULT = 'Illegal instruction' if PI else 'Divide by zero'
# Where the kernel keeps a copy of the text on the screen, and then the cursor's column and row.
TEXT_COPY = 0x4080000 if PI else 0x80000
NAMES = {
    ' ': 'spc',
    '\n': 'ret',
    '\b': 'backspace',
    '\t': 'tab',
    '\x1b': 'esc',
    '-': 'minus',
    '_': 'shift-minus',
    '$': 'shift-4',
    '.': 'dot',
    '/': 'slash',
    '\x15': 'ctrl-u',
    '\x04': 'ctrl-d',
    ':': 'shift-semicolon',
    '*': 'shift-8',
    '!': 'shift-1',
    '?': 'shift-slash',
    '^': 'shift-6',
    '"': 'shift-2',
    "'": 'apostrophe',
    '@': 'shift-apostrophe',
    ';': 'semicolon',
    ',': 'comma',
    '<': 'shift-comma',
    '>': 'shift-dot',
    '[': 'bracket_left',
    ']': 'bracket_right',
    '=': 'equal',
    '~': 'shift-backslash',
    '(': 'shift-9',
    ')': 'shift-0',
    '\\': 'less',
    '+': 'shift-equal',
}


def pad(drive):
    """Make a Pi's memory card as large as QEMU wants: a power of 2."""
    path = pathlib.Path(re.search('file=([^,]*)', drive)[1])
    size = path.stat().st_size
    if size & (size - 1):
        with path.open('r+b') as f:
            f.truncate(1 << size.bit_length())


class Typist:
    """Use it with "with". Its procedures can be called by themselves, as they keep nothing of their own."""

    def __init__(self, kernel, drives=(), words='prompt', options=()):
        with socket.socket() as s:
            s.bind(('127.0.0.1', 0))
            self.port = s.getsockname()[1]
        self.bad = self.checks = 0
        if PI:
            command = [os.environ.get('QEMU_PI', 'qemu-system-aarch64'), '-M', PI]
            command += ['-accel', 'tcg,thread=single']  # only one of its processors does anything
            command += [] if 'usb-hub,port=1' in options else ['-device', 'usb-kbd']
        else:
            command = [os.environ.get('QEMU', 'qemu-system-i386')]
            command += ['-rtc', 'base=2026-12-23T12:34:56']
        command += ['-kernel', kernel, '-display', 'none', '-serial', 'null', '-no-reboot']
        command += ['-append', words]
        command += options
        for d in drives:
            if PI:
                pad(d)
            command += ['-drive', d.replace('\\', '/') + (',if=sd' if PI else ',if=ide')]
        self.qemu = subprocess.Popen(
            [*command, '-monitor', f'tcp:127.0.0.1:{self.port},server,nowait']
        )

    def __enter__(self):
        for _ in range(100):
            try:
                self.monitor = socket.create_connection(('127.0.0.1', self.port))
                break
            except OSError:
                time.sleep(0.1)
        self.monitor.settimeout(10)
        self.reply()
        return self

    def __exit__(self, *_):
        self.qemu.kill()
        self.qemu.wait()

    def reply(self):
        t = b''
        while not t.endswith(b'(qemu) '):
            t += self.monitor.recv(65536)
        return t.decode('latin1')

    def ask(self, command):
        self.monitor.sendall(command.encode() + b'\n')
        return self.reply()

    # ---- Keys ----

    def press(self, *keys):
        for k in keys:
            self.ask(f'sendkey {k} 15')
            time.sleep(0.04)

    def type(self, text):
        unknown = [c for c in text if c not in NAMES and not (c.isascii() and c.isalnum())]
        assert not unknown, f'typist.py has no keys for {unknown}'
        self.press(*(NAMES.get(c) or ('shift-' + c.lower() if c.isupper() else c) for c in text))

    # ---- The screen ----

    def cells(self, rows=25):
        return [
            int(x, 16)
            for line in self.ask(f'xp /{rows * 80}hx {TEXT_COPY}').splitlines()
            if re.match(r'[0-9a-f]+: 0x', line)
            for x in line.split(':')[1].split()
        ]

    def rows(self, count=25):
        """Some modes have 32."""
        v = self.cells(count)
        return [
            bytes(x & 255 for x in v[i : i + 80]).decode('cp437').rstrip()
            for i in range(0, count * 80, 80)
        ]

    def cursor(self):
        """The row and column."""
        line = self.ask(f'xp /2wx {TEXT_COPY + 32 * 80 * 2}').splitlines()[1]
        column, row = (int(x, 16) for x in line.split(':')[1].split())
        return row, column

    # ---- Checks ----

    def wait(self, what, f, timeout=5):
        self.checks += 1
        end = time.time() + timeout
        while time.time() < end:
            if f():
                return
            time.sleep(0.05)
        self.bad += 1
        print('FAILED:', what)
        print('\n'.join('    |' + r for r in self.rows() if r))

    def last(self, *want):
        """Are these the last rows on the screen?"""
        return lambda: [r for r in self.rows() if r][-len(want) :] == list(want)

    def last_matches(self, *want):
        """As last, but each row is a regular expression."""

        def f():
            found = [r for r in self.rows() if r][-len(want) :]
            return len(found) == len(want) and all(map(re.fullmatch, want, found))

        return f

    def clear(self):
        self.type('vdu 12\n')
        self.wait('clear', lambda: [r for r in self.rows() if r] == ['->'])

    def report(self):
        """Ends the program, with a result that says whether every check was good."""
        print(self.checks, 'checks,', self.bad, 'failed')
        sys.exit(self.bad != 0)
