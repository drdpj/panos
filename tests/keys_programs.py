"""Run programs in 32016 code from Panos's own prompt, in the x86 kernel in QEMU, and check the text on its screen.

usage: keys_programs.py KERNEL OUTPUT_FOLDER

There is one disc, a FAT one with the small programs that tests/programs/images.py makes.
"""

import pathlib
import sys

from typist import Typist

kernel, folder = sys.argv[1], pathlib.Path(sys.argv[2]).resolve()
sys.path.insert(0, str(pathlib.Path(__file__).parent / 'programs'))
import images

disc = folder / 'keys_programs.dat'
images.make_disc(disc)
TRAP = [
    r'\*\*\* Exception: .* trap',
    r'\*\*\* Detecting facility: 32000',
    'Registers .*',
    *['.*'] * 7,
    'Executing at PC: .*',
]

with Typist(kernel, [f'file={disc},format=raw'], words='') as t:
    type_, wait, last, last_matches, rows = t.type, t.wait, t.last, t.last_matches, t.rows

    def clear():
        type_('vdu 12\n')
        wait('clear', lambda: [r for r in rows() if r] == ['->'])

    wait('the prompt', last('->'), 20)
    clear()
    type_('hello\nhandled\nresult\n')
    wait(
        'programs that end',
        last(
            '-> hello',
            'Hello from 32016 code',
            '-> handled',
            'went on after the division',
            '-> result',
            '+++ Error -5',
            '->',
        ),
    )
    clear()
    type_('nested\n')
    wait('programs that programs run', last('divide has ended', 'result has ended', '->'))
    clear()
    type_('floats\n')
    wait('an exception', last_matches('-> floats', 'two thirds', *TRAP, '->'))
    clear()
    type_('forever\n')
    wait('a program that goes on', last('-> forever', 'begins'))
    t.press('esc')
    wait(
        'Escape',
        last(
            '-> forever', 'begins', '+++ Fatal event: Escape', '+++ Detected by module Event', '->'
        ),
    )
    clear()
    type_('hello\ncrash\nhello\n')
    wait('a command of the kernel', last_matches(*TRAP, '-> hello', 'Hello from 32016 code', '->'))

t.report()
