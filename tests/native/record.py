"""Compile each program in c/ and pas/ with Acorn's own back end, run it, and keep what it writes, for keys_native.py.

usage: record.py RUN_TOOL FOLDER

RUN_TOOL is what build.sh makes. The compiler, the back end, the linker and the programs are all 32016 code here.
"""

import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).parent
sys.path.insert(0, str(HERE.parent / 'disc'))
import blank


COMPILERS = {'.c': 'cc', '.pas': 'pascal'}


def command_for(source):
    """What to type to run a program: its name, unless it begins with a comment that says otherwise."""
    line = source.read_text().partition('\n')[0]
    return line.removeprefix('/* run: ').removesuffix(' */') if '/* run: ' in line else source.stem


def main():
    tool, folder = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2])
    folder.mkdir(parents=True, exist_ok=True)
    acorn = (HERE.parents[1] / 'discs/panos-1.40.dat').read_bytes()
    disc = folder / 'record.img'
    for source in sorted([*(HERE / 'c').glob('*.c'), *(HERE / 'pas').glob('*.pas')]):
        files = {source.name: source.read_bytes(), 'panos.dat': acorn}
        disc.write_bytes(blank.fat16_with(files, clusters=65000))
        name, command = source.stem, command_for(source)
        commands = f'.swd host:$\n{COMPILERS[source.suffix]} {name}\nlink {name} c,pas\n{command}\n'
        run = subprocess.run(
            [tool, disc], input=commands, capture_output=True, text=True, timeout=60
        )
        text = run.stdout.partition(f'-> {command}\n')[2].rpartition('-> ')[0]
        source.with_suffix('.txt').write_text(text, newline='\n')
        print(f'{name}: {len(text.splitlines())} lines')


if __name__ == '__main__':
    main()
