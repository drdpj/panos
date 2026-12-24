"""Give the same commands to Acorn's Panos, in Beebium, and to ours, and compare what they write and the files they make.

usage: run_both.py RUN_TOOL DISC FOLDER COMMANDS...

RUN_TOOL is what build.sh makes. DISC is an image of a hard disc with Panos 1.40, for ADFS, with its .dsc beside it. It
is copied first. COMMANDS are files with a command on each line. Acorn's takes some minutes for each file, and they are
done at the same time. BEEBIUM_CONSOLE says where beebium-console is, and BEEBIUM_SRC where Beebium's source is.

The two have different clocks, so lines with a time in them can differ, and so can the dates inside files.
"""

import concurrent.futures
import difflib
import os
import pathlib
import re
import shutil
import subprocess
import sys

CONSOLE = os.environ.get('BEEBIUM_CONSOLE', 'beebium-console')
ROMS = pathlib.Path(os.environ['BEEBIUM_SRC']) / 'roms'
TIME = re.compile(r'\d\d:\d\d:\d\d|\d\d \w\w\w \d\d')


def console(name, *arguments, timeout=1000):
    command = [CONSOLE, '--name', name, *map(str, arguments)]
    r = subprocess.run(command, capture_output=True, text=True, errors='replace', timeout=timeout)
    return r.stdout + r.stderr


def acorn(name, disc, commands):
    """Returns what Acorn's Panos writes for each command."""
    slots = [f'slot={n}:type=rom:image={ROMS / rom}' for n, rom in ((11, 'acorn-adfs_1_40.rom'), (9, 'acorn-dfs_2_26.rom'))]  # fmt: skip
    sideways = [x for slot in slots for x in ('--sideways', slot)]
    machine = [
        '--speed',
        '20',
        '--acorn-scsi',
        '--scsi-hdd',
        f'0:{disc}',
        *sideways,
        '--tube-32016',
    ]
    console(name, 'launch', '--model', 'model-b-plus', '--', *machine)
    try:
        console(name, 'run', '*Panos', '--prompt', '->', '--timeout', '300')
        return [console(name, 'run', c, '--timeout', '900') for c in commands]
    finally:
        console(name, 'stop')


def ours(tool, disc, commands):
    typed = ''.join(c + '\n' for c in commands)
    r = subprocess.run([tool, disc], input=typed, capture_output=True, text=True, errors='replace', timeout=300)  # fmt: skip
    parts, at = [], 0
    for c in commands:  # each command is on a line of its own, after the prompt
        begin = r.stdout.find(f'-> {c}\n', at)
        if begin < 0:
            parts.append('(it stopped before this)')
            continue
        if parts:
            parts[-1] = r.stdout[at:begin]
        at = begin + len(c) + 4
        parts.append(r.stdout[at:])
    return parts


def tidy(text, command):
    """Takes out what needn't be the same. If the screen was cleared, only what came after that is on it."""
    text = text.rpartition('\f')[2]
    lines = [TIME.sub('(time)', line.rstrip()) for line in text.splitlines()]
    return [line for line in lines if line and line not in ('->', command, '-> ' + command)]


def one_file(tool, disc, folder, commands_file):
    name = commands_file.stem
    commands = [c for c in commands_file.read_text().splitlines() if c]
    discs = [folder / f'{name}_{who}.dat' for who in ('acorn', 'ours')]
    for d in discs:
        shutil.copyfile(disc, d)
        shutil.copyfile(disc.with_suffix('.dsc'), d.with_suffix('.dsc'))
    theirs, mine = acorn(name, discs[0], commands), ours(tool, discs[1], commands)
    report, same = [], 0
    for c, a, b in zip(commands, theirs, mine):
        a, b = tidy(a, c), tidy(b, c)
        same += a == b
        if a != b:
            report += [f'### {c}', *difflib.unified_diff(a, b, 'Acorn', 'ours', lineterm='', n=0)]
    return [*report, f'{name}: {same} of {len(commands)} commands wrote the same']


def main():
    sys.stdout.reconfigure(errors='replace')
    tool, disc, folder, *files = map(pathlib.Path, sys.argv[1:])
    folder.mkdir(parents=True, exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor() as pool:
        for report in pool.map(
            lambda f: one_file(tool.resolve(), disc, folder.resolve(), f), files
        ):
            print(*report, sep='\n')


if __name__ == '__main__':
    main()
