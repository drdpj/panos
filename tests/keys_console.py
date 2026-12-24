"""Type at the x86 kernel in QEMU, and check the text on its screen: everything but files.

usage: keys_console.py KERNEL OUTPUT_FOLDER
"""

import pathlib
import re
import sys
import time

from typist import FAULT, PI, Typist

kernel, folder = sys.argv[1], pathlib.Path(sys.argv[2]).resolve()

with Typist(kernel) as t:
    ask, press, type_, cells, rows = t.ask, t.press, t.type, t.cells, t.rows
    wait, last, last_matches, clear, cursor = t.wait, t.last, t.last_matches, t.clear, t.cursor
    wait('the prompt', last('->'), 20)
    if PI:
        type_('clock 23 dec 26 12:34:00\n')
    type_('1986\n')
    wait('a number', last('-> 1986', '1986  16_7C2  2_11111000010', '->'))
    type_('16_7cX\b2\n')
    wait('Shift and Backspace', last('-> 16_7c2', '1986  16_7C2  2_11111000010', '->'))
    type_('999\x1542\n')
    wait('Ctrl-U', last('-> 42', '42  16_2A  2_101010', '->'))
    type_('12\x1b')
    wait('Escape', last('-> 12', 'Escape', '->'))
    type_('7\n')
    wait('after Escape', last('-> 7', '7  16_7  2_111', '->'))
    type_('\x04')
    wait('Ctrl-D ends the file', last('->', 'End of file', '->'))
    clear()
    type_('device tt:\n')
    wait('the type of a device', last('-> device tt:', '16_5E  80  24', '->'))
    type_('device fred:\n')
    wait(
        'a device that is not there',
        last_matches('-> device fred:', "IO: Bad device name 'fred'  16_[89A-D]0303E03", '->'),
    )
    type_('type null:\n12\n')
    wait('the end of null:', last('-> type null:', '-> 12', '12  16_C  2_1100', '->'))
    type_('type kb:\nab\nc\n\x04')
    wait('a stream on the keyboard', last('-> type kb:', 'ab', 'ab', 'c', 'c', '->'))
    type_('type kb:\n\x1b5\n')
    wait(
        'Escape in a stream',
        last_matches(
            r'Event: Fatal event: Escape  16_[89A-D]0808E03', '-> 5', '5  16_5  2_101', '->'
        ),
    )
    type_('type input:\nab\n\x04')
    wait("the prompt's own stream", last('-> type input:', 'ab', 'ab', '->'))
    type_('6\n')
    wait('the prompt after that', last('-> 6', '6  16_6  2_110', '->'))
    clear()
    type_('set Context$me tt:\ndevice me:\nshow CONTEXT$ME\n')
    wait(
        'a name for a device',
        last(
            '-> set Context$me tt:',
            '-> device me:',
            '16_5E  80  24',
            '-> show CONTEXT$ME',
            'tt:',
            '->',
        ),
    )
    type_('strings\n')
    wait(
        'all the strings',
        last_matches(
            '-> strings',
            r'File\$- = -',
            r'Context\$me = tt:',
            r'SYS\$Time = 12:3\d:\d\d',
            r'SYS\$Date = 23 Dec 26',
            r'SYS\$Version = 1\.4',
            '->',
        ),
    )
    clear()
    type_('clock\nclock 28 feb 88 23:59:59\nshow sys$date\n')
    wait(
        'the clock',
        last_matches(
            '-> clock',
            r'2026-12-23 12:3\d:\d\d\.\d\d',
            '-> clock 28 feb 88 23:59:59',
            '-> show sys.date',
            r'2[89] Feb 88',
            '->',
        ),
    )
    time.sleep(1)
    type_('clock\n')
    wait(
        'midnight before a leap day', last_matches('-> clock', r'1988-02-29 00:00:\d\d\.\d\d', '->')
    )
    type_('clock 30 feb 88 23:59:59\n')
    wait('a day that does not exist', last('Time: Bad time string  16_F0606E02', '->'))
    clear()
    type_('unset context$me\nshow Context$me\nset sys$time 1\n')
    wait(
        'errors with a name',
        last_matches(
            '-> unset context.me',
            '-> show Context.me',
            "GlobalString: Global string 'Context.me' not found  16_[89A-D]0909E01",
            '-> set sys.time 1',
            "GlobalString: Can't set 'sys.time' - reserved variable  16_[89A-D]0909E02",
            '->',
        ),
    )
    ask('screendump ' + str(folder / 'typed.ppm').replace('\\', '/'))
    clear()
    type_('a\tb')
    wait('Tab', last('-> a    b'))
    type_('\b\b')
    wait('Tab removed', last('-> a'))
    wait('the cursor', lambda: cursor() == (0, 4))
    type_('\b\b\b')
    wait('no Backspace past the start', lambda: cursor() == (0, 3))
    clear()
    type_('keys\n')
    # every printing key of a UK keyboard: (QEMU's name, plain, shifted). A pound sign is 96
    k = (
        [(c, c, d) for c, d in zip('1234567890', '!"`$%^&*()')]
        + [(c, c, c.upper()) for c in 'abcdefghijklmnopqrstuvwxyz']
        + [
            ('minus', '-', '_'),
            ('equal', '=', '+'),
            ('bracket_left', '[', '{'),
            ('bracket_right', ']', '}'),
            ('semicolon', ';', ':'),
            ('apostrophe', "'", '@'),
            ('grave_accent', '`', None),
            ('backslash', '#', '~'),
            ('less', '\\', '|'),
            ('comma', ',', '<'),
            ('dot', '.', '>'),
            ('slash', '/', '?'),
            ('spc', ' ', ' '),
            ('tab', '\t', '\t'),
            ('esc', '\x1b', None),
            ('backspace', '\x7f', None),
            ('delete', '\x7f', None),
        ]
    )
    want = []
    for n, a, b in k:
        press(n)
        want.append(ord(a))
        if b:
            press('shift-' + n)
            want.append(ord(b))
    for c in 'abcdefghijklnopqrstuvwxyz':
        press('ctrl-' + c)
        want.append(ord(c) - 96)
    press('caps_lock', 'a', 'shift-a', '1', 'caps_lock', 'a')
    want += [65, 97, 49, 97]
    press('shift-esc')
    want.append(27)
    press('kp_enter')
    want.append(13)
    wait(
        'every key',
        lambda: (
            [int(x) for x in ''.join(r.ljust(80) for r in rows()[1:]).split('->')[0].split()]
            == want
        ),
    )
    clear()
    type_('vdu 31 5 10 65 66 8 67 31 0 20\n')
    wait(
        'VDU 31 and 8',
        lambda: rows()[10] == '     AC' and rows()[20] == '->' and cursor() == (20, 3),
    )
    clear()
    type_('vdu 28 10 12 30 5 12\n')
    wait('a text window', lambda: rows()[5] == ' ' * 10 + '->' and cursor() == (5, 13))
    type_('window\n')
    wait('OS_BYTE 160', lambda: rows()[6] == ' ' * 10 + '12  30')
    type_('1\n2\n3\n4\n5\n')
    wait(
        'scrolling in the window',
        lambda: (
            rows()[:5][1:] == [''] * 4
            and rows()[12] == ' ' * 10 + '->'
            and rows()[11] == ' ' * 10 + '5  16_5  2_101'
            and not any(rows()[13:])
        ),
    )
    wait('outside the window is untouched', lambda: rows()[0] == '-> vdu 28 10 12 30 5 12')
    type_('abcdefghijklmnopqrstu')
    wait(
        'wrapping in the window',
        lambda: (
            rows()[11:13] == [' ' * 10 + '-> abcdefghijklmnopqr', ' ' * 10 + 'stu']
            and cursor() == (12, 13)
        ),
    )
    type_('\x15')
    wait(
        'Ctrl-U across lines',
        lambda: rows()[11:13] == [' ' * 10 + '->', ''] and cursor() == (11, 13),
    )
    type_('vdu 26 12\n')
    type_('window\n')
    wait('VDU 26', last('24  79', '->'))
    type_('vdu 22 1 17 1 82 17 130 89 20 78 13 10\n')  # MODE 1 has four colours
    wait(
        'colours',
        lambda: any(v[i : i + 3] == [0x452, 0x6459, 0x74E] for v in [cells()] for i in range(1998)),
    )
    type_('vdu 22 3\n')
    wait('MODE 3', last('->'))
    type_('vdu 21 65 66 6 67 13 10\n')
    wait('VDU 21 and 6', last('C', '->'))
    line = 'vdu 23 65 12 12 12 12 12 12 12 12 68 13 10'
    type_(line + '\n')
    wait('the bytes after VDU 23', last('-> ' + line, 'D', '->'))
    clear()
    type_('signal 16_F0303E05\ncatch 16_F0F0FE03\nsignal 5\n')
    wait(
        'signalled errors',
        last_matches(
            '-> signal 16_F0303E05',
            r'\*\*\* Exception: Illegal operation',
            r'\*\*\* Detecting facility: IO',
            r'Executing at PC: 16_[0-9A-F]{6} in module Prompt \(offset 16_[0-9A-F]{6}\)',
            '-> catch 16_F0F0FE03',
            'caught 16_F0F0FE03',
            'the command went on',
            '-> signal 5',
            'The command ended with 5',
            '->',
        ),
    )
    clear()
    type_('crash\n')
    wait(
        'an exception of the processor',
        last_matches(
            rf'\*\*\* Exception: {FAULT} trap',
            r'\*\*\* Detecting facility: 32000',
            r'Registers \(in hexadecimal\):',
            r' +PC:  [0-9A-F]{8} +MOD:     0100 +SP:  [0-9A-F]{8} +FP:  [0-9A-F]{8}',
            ' +R0:  .*' if PI else ' +R0:  00000001 .*',
            ' +R4:  .*',
            ' +PSR: P=0 .*',
            ' +F0:  00000000 .*',
            ' +F4:  .*',
            ' +FSR: TT=0 .*',
            'Executing at PC: .*',
            '->',
        ),
    )
    clear()
    type_('watch\nab\n')
    wait('events', last_matches('-> watch', 'key 97  key 98', r'\d+  frames', '->'))
    clear()
    type_('\n' * 30 + '11\n')
    wait(
        'scrolling the screen',
        lambda: rows()[-3:] == ['-> 11', '11  16_B  2_1011', '->'] and cursor() == (24, 3),
    )
    clear()
    type_('allocate 1000\n')
    wait('allocate', lambda: re.fullmatch(r'1000  16_[0-9A-F]+', rows()[1]))
    a = rows()[1].split()[1]
    type_('allocate 50\n')
    wait('allocate more', lambda: rows()[3] == '52  16_%X' % (int(a[3:], 16) + 1008))
    type_(f'free {a}\n')
    wait('free', lambda: rows()[5] == '0')
    type_(f'free {a}\n')
    wait(
        'free again is an error', lambda: rows()[7] == 'Store: Not an allocated block  16_F0202E07'
    )
    type_('allocate 100\n')
    wait('the space is used again', lambda: rows()[9] == '100  ' + a)
    clear()
    type_('join Pan\n')
    type_('join os\n')
    wait('joining strings', last('-> join Pan', 'Pan', '-> join os', 'Panos', '->'))
    clear()
    type_('store\n')

    def store_adds_up():
        free = [int(r.split()[1][7:], 16) for r in rows() if r.endswith(' Free')]
        return {
            f'Free memory within current bounds of heap: {sum(free)} bytes',
            f'Number of free fragments: {len(free)}',
        } <= set(rows())

    wait('store', store_adds_up)
    ask('screendump ' + str(folder / 'store.ppm').replace('\\', '/'))
    type_('vdu 7\n')
    wait(
        'the bell stops',
        # QEMU's Raspberry Pi has no sound, so there this only sees that the kernel goes on.
        last('->')
        if PI
        else lambda: int(re.search(r'= (0x[0-9a-f]+)', ask('i /b 0x61'))[1], 16) & 3 == 0,
    )
    clear()
    type_('set who Panos\necho <who> is "<who>"\necho <nobody>\n')
    wait(
        'a global string in a text',
        last_matches(
            '-> echo <who> is "<who>"',
            'Panos is "<who>"',
            '-> echo <nobody>',
            'Parameter: Substitution of <nobody> not possible  16_.*',
            '->',
        ),
    )
    clear()
    type_('args Word Lines/C[66] LISt/S ; hello -lis -input null:\n')
    wait(
        'the arguments of a program',
        lambda: (
            rows()[1:6] == ['Word', '  hello', 'Lines', '  66', 'LISt: on']
            and 'INput=FROM: on' in rows()
            and [r for r in rows() if r][-2:] == ['HELP', '->']
        ),
    )
    clear()
    type_('args Word/A ; -help\nargs Word/A ; -identify\nargs Word ; -zz\n')
    wait(
        'help, and a wrong argument',
        last_matches(
            '-> args Word/A ; -help',
            "Give the arguments of a program after a ';'",
            '-> args Word/A ; -identify',
            'args: a command that shows arguments',
            r"Parameter: -Identify wanted but bad arguments  16_F0E0EE20",
            '-> args Word ; -zz',
            r"Parameter: Keyword '-zz' not known  16_.*",
            '->',
        ),
    )
    ask('screendump ' + str(folder / 'screen.ppm').replace('\\', '/'))

t.report()
