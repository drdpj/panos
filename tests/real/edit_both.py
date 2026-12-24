"""Press the same keys in Acorn's Edit, on Acorn's Panos in Beebium, and in the same Edit in our kernel in QEMU, and
compare the screens after each step. Then compare the file that each has saved.

usage: edit_both.py KERNEL DISC FOLDER

DISC is an image of a hard disc with Panos 1.40, for ADFS, with its .dsc beside it. It is copied first. Needs what the
recorders do, and QEMU. The screens are compared cell by cell. In Beebium a cell is 8 bytes of a picture, so what is
checked is that each character in QEMU always has the same picture, and each picture the same character.
"""

import os
import pathlib
import shutil
import sys
import time

TESTS = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(TESTS))
from typist import Typist

SOURCE = pathlib.Path(os.environ['BEEBIUM_SRC'])
sys.path[:0] = [str(SOURCE / 'clients/beebium-python-client/tests' / d) for d in ('ns32016', '')]
import ns32016_host as host
from beebium.client.screen import read_mode7_screen

ROWS, COLUMNS, SCREEN = 32, 80, 0x3000
FILE = 'Hello-mod'
# Each key's name in QEMU, and its place on the BBC Micro's keyboard.
KEYS = {'f1': 0x71, 'f2': 0x72, 'f3': 0x73, 'f4': 0x14, 'f5': 0x74, 'f6': 0x75, 'f7': 0x16, 'f8': 0x76, 'f9': 0x77, 'f10': 0x20,
        'left': 0x19, 'down': 0x29, 'up': 0x39, 'right': 0x79, 'end': 0x69, 'ret': 0x49, 'esc': 0x70, 'tab': 0x60, 'spc': 0x62,
        'backspace': 0x59, '0': 0x27, 'a': 0x41}  # fmt: skip
HELD = {'shift': 0x00, 'ctrl': 0x01}
# What is typed, or a list of keys.
STEPS = [
    'hello world\n', ['up'], ['right'] * 3, 'x', ['ctrl-right'], 'y', ['ctrl-left'], 'z', ['down'], ['shift-down'], ['shift-up'],
    ['backspace'], ['f10'], ['down', 'down'], ['f10'], ['down'], ['f1'], ['shift-f1'], ['f2'], ['tab'], ['shift-tab'], ['end'],
    ['ctrl-end'], ['shift-tab'], ['ctrl-up'], ['ctrl-down'], ['ctrl-up'], ['shift-esc'], ['right'], ['right'], ['esc'], ['f7'],
    'WriteF\n', ['esc'], ['f8'], ['esc'], ['f6'], ['esc'], ['ctrl-0'], ['shift-spc'], ['ctrl-spc'], ['shift-ret'], ['esc'],
    ['shift-f10'], '3\n', ['f3'], '.pwd\n', 'catalogue\n', ['esc'], ['ctrl-up'], ['f5'], ['end'], ['ret'],
]  # fmt: skip

# These read the disc, which takes Acorn's some time.
SLOW = ('.pwd\n', 'catalogue\n', ['ret'], ['f3'], ['shift-esc'])


class Acorn:
    """Panos in Beebium."""

    def __init__(s, bbc):
        s.bbc = bbc
        s.wait(lambda: any('Pandora' in line for line in read_mode7_screen(bbc)))
        s.run(1)
        s.type('*Panos\n')
        s.run(60)  # Panos changes the screen's mode, so this can't read its prompt

    def run(s, seconds):
        s.bbc.run_until_or_timeout(lambda: False, emulated_seconds=seconds)

    def wait(s, what, seconds=30):
        assert s.bbc.run_until_or_timeout(what, emulated_seconds=seconds), read_mode7_screen(s.bbc)

    def type(s, text):
        s.bbc.keyboard.type(text)

    def command(s, text):
        s.type(text + '\n')
        s.run(8)

    def press(s, key):
        *held, key = key.split('-')
        for place in [HELD[h] for h in held]:
            s.bbc.keyboard.matrix_down(place >> 4, place & 15)
        s.run(0.05)
        s.bbc.keyboard.matrix_down(KEYS[key] >> 4, KEYS[key] & 15)
        s.run(0.1)
        s.bbc.keyboard.matrix_up(KEYS[key] >> 4, KEYS[key] & 15)
        s.run(0.05)
        for place in [HELD[h] for h in held]:
            s.bbc.keyboard.matrix_up(place >> 4, place & 15)
        s.run(0.1)

    def cells(s):
        memory = bytes(s.bbc.memory.region('main_ram').peek.read(SCREEN, ROWS * COLUMNS * 8))
        return [memory[i : i + 8] for i in range(0, len(memory), 8)]


def compare(theirs, ours, pictures, characters):
    """Returns the rows that differ. The clock, at the end of the first row and in the help, isn't compared."""
    bad = set()
    clocks = [0, *(row for row in range(ROWS) if 'Time now' in show(ours, row))]
    for i, (picture, cell) in enumerate(zip(theirs, ours)):
        if i // COLUMNS in clocks and i % COLUMNS >= (58 if i < COLUMNS else 0):
            continue
        cell &= 0x70FF  # its character, and what is behind it
        cell |= 0 if cell & 0xFF else 0x20
        if (
            pictures.setdefault(cell, picture) != picture
            or characters.setdefault(picture, cell) != cell
        ):
            bad.add(i // COLUMNS)
    return sorted(bad)


def show(cells, row):
    return bytes(c & 0xFF for c in cells[row * COLUMNS : (row + 1) * COLUMNS]).decode('cp437')


def do_steps(acorn, ours):
    pictures, characters, failed = {}, {}, 0
    for step in [[], *STEPS]:
        for x in (acorn, ours):
            if isinstance(step, str):
                x.type(step)
            else:
                for key in step:
                    x.press(key)
        acorn.run(30 if step in SLOW else 4)
        time.sleep(1)
        cells = ours.cells(ROWS)
        for row in compare(acorn.cells(), cells, pictures, characters):
            print(f'{step!r}: row {row} differs. Ours is |{show(cells, row).rstrip()}')
            failed += 1
    return failed


def saved_file(disc):
    """The text of the file that was edited, wherever that is on the disc. A zero ends it."""
    content = disc.read_bytes()
    middle = content.index(b'helxlo worldy')
    start = content.rindex(b'FROM', 0, middle)
    return content[start : content.index(b'\0', middle)]


def main():
    kernel, disc, folder = map(pathlib.Path, sys.argv[1:])
    folder.mkdir(parents=True, exist_ok=True)
    discs = [folder / f'edit_{who}.dat' for who in ('acorn', 'ours')]
    for d in discs:
        shutil.copyfile(disc, d)
        shutil.copyfile(disc.with_suffix('.dsc'), d.with_suffix('.dsc'))
    host.configure(os.environ['BEEBIUM_SERVER'], SOURCE / 'roms')
    roms = [f'slot={n}:type=rom:image={SOURCE / "roms" / rom}' for n, rom in ((11, 'acorn-adfs_1_40.rom'), (9, 'acorn-dfs_2_26.rom'))]  # fmt: skip
    machine = ['--acorn-scsi', '--scsi-hdd', f'0:{discs[0].resolve()}']
    machine += [x for rom in roms for x in ('--sideways', rom)] + host.tube_args()
    with host.launch(machine) as bbc, Typist(kernel, [f'file={discs[1]},format=raw'], '') as ours:
        acorn = Acorn(bbc)
        ours.wait('the prompt', ours.last('->'), 20)
        for command in 'set date 23-Dec-86 12:00', '.swd adfs::0.$.Work':
            acorn.command(command)
            ours.type(command + '\n')
        for x in (acorn, ours):
            x.type(f'edit {FILE}\n')
        acorn.run(30)
        time.sleep(3)
        failed = do_steps(acorn, ours)
        for x in (acorn, ours):
            x.press('shift-f3')
            x.type('y\n')
        acorn.run(20)
        time.sleep(2)
    print(f'{len(STEPS) + 1} screens, {failed} rows failed')
    same = saved_file(discs[0]) == saved_file(discs[1])
    print('the files that they saved are', 'the same' if same else 'DIFFERENT')
    return failed > 0 or not same


if __name__ == '__main__':
    sys.exit(main())
