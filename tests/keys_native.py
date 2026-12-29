"""Compile C and Pascal programs to native code in the kernel in QEMU, with Acorn's own compilers, and run them.

usage: keys_native.py KERNEL OUTPUT_FOLDER [SHARE SHARES]     with 1 3, it only does the first third of the programs

The programs are in tests/native/c and pas. Beside each is what it writes when it is compiled to 32016 code instead. There is one
disc, a FAT one, with the programs and Acorn's disc as a file.

"""

import pathlib
import sys

from typist import Typist

here = pathlib.Path(__file__).parent
kernel, folder = sys.argv[1], pathlib.Path(sys.argv[2]).resolve()
sys.path.insert(0, str(here / 'disc'))
sys.path.insert(0, str(here / 'native'))
import blank
from record import command_for

sources = sorted([*(here / 'native/c').glob('*.c'), *(here / 'native/pas').glob('*.pas')])
if len(sys.argv) > 3:
    sources = sources[int(sys.argv[3]) - 1 :: int(sys.argv[4])]
compilers = {'.c': 'cc', '.pas': 'pascal'}
acorn = (here.parent / 'discs/panos-1.40.dat').read_bytes()
files = {s.name: s.read_bytes() for s in sources}
files['forever.c'] = b'main() { int i; printf("begins\\n"); for (i = 0; ; i++) ; }\n'
files['shelf.pas'] = b"""module shelf;
type name = packed array [1..4] of char;
static total: integer; static step: integer := 3;
import function FindOutput(n: name; size: integer): integer;
import function SWriteByte(s, b: integer): integer;
export function add(n: integer): integer; begin total := total + n * step; add := total end;
export procedure put(c: char); var s, r: integer; begin s := FindOutput('vdu:', 4); r := SWriteByte(s, ord(c)) end;
end.
"""
files['user.pas'] = b"""program user(output);
import function add(n: integer): integer; import procedure put(c: char);
begin writeln(add(2), ' ', add(5)); put('o'); put('k'); writeln end.
"""
# This needs nearly the most clusters that such a disc can have.
disc = folder / 'native.img'
disc.write_bytes(blank.fat16_with({**files, 'panos.dat': acorn}, clusters=65000, root_sectors=16))

with Typist(kernel, [f'file={disc},format=raw'], words='') as t:

    def is_ready():
        rows = [r for r in t.rows() if r]
        return bool(rows) and rows[-1] == '->'

    def obey(command, seconds=60):
        t.type(command + '\n')
        t.wait(command, lambda: command not in t.rows()[-1] and is_ready(), seconds)

    t.wait('the prompt', is_ready, 30)
    obey('.swd host:$')
    obey('pc:native')
    for source in sources:
        name = source.stem
        obey('pc:vdu 12')
        obey(f'{compilers[source.suffix]} {name}')
        obey(f'link {name} c,pas')
        obey('pc:vdu 12')
        obey(command_for(source))
        wanted = source.with_suffix('.txt').read_text().splitlines()
        found = [r for r in t.rows() if r][1:-1]
        t.wait(
            f'{name} writes the same',
            lambda: found == [w.rstrip() for w in wanted if w.strip()],
            0.1,
        )
    # A program and a module, with a procedure of Panos.
    obey('pc:vdu 12')
    obey('pascal shelf -extend')
    obey('pascal user -extend')
    obey('link user,shelf pas')
    obey('pc:vdu 12')
    obey('user')
    t.wait('a module', t.last('6 21', 'ok', '->'))
    # Escape must stop a program that asks Panos for nothing.
    obey('pc:vdu 12')
    obey('cc forever')
    obey('link forever')
    t.type('forever\n')
    t.wait('it goes on', t.last('-> forever', 'begins'))
    t.press('esc')
    t.wait('Escape', lambda: is_ready() and any('Escape' in r for r in t.rows()))
    t.report()
