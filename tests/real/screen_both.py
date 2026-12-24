"""Write the same random bytes to the VDU drivers of MOS 1.20, in Beebium, and to those in io/, and compare the screens.

usage: screen_both.py SCREEN_TOOL OUTPUT_FOLDER [SEED [BATCHES [FIRST]]]

SCREEN_TOOL is tests/screen/screen_tool.c with io/*.c. It needs what the recorders do. Text, colours,
windows, every kind of PLOT and text at the graphics cursor are all tried, in all the modes. After each batch the dots in
the screen's memory are compared, and the variables that programs can read. So is the picture that the
BBC Micro makes from them, with its colours.

After VDU 5 and then a new text window, the text cursor can be above the window. If it goes up from the first row, the
BBC Micro then writes in other parts of its memory. From there to the next mode, batches are skipped. If it has gone down
again at the end of the batch this can't be seen, and the batch fails. MOS 1.20 also has a fault, in MODEs 3, 6 and 7:
see screen_up in io/io_screen.c.

sums.txt in OUTPUT_FOLDER then has a sum of what is right for each batch. tests/screen/sums.txt is that for the usual
seed, and tests/screen/screen_test.py uses it without a BBC Micro.

With FIRST, only the batches from there on are run, and in small steps, to find what a difference comes from. It must be
one that begins with a mode, which is every fifth.
"""

import os
import pathlib
import sys
import zlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / 'screen'))
from batches import (
    GRAPHICS_MODES,
    LIMIT,
    MODES,
    TELETEXT,
    VARIABLES,
    make_batches,
    run_tool,
    words,
)

SOURCE = pathlib.Path(os.environ['BEEBIUM_SRC'])
sys.path[:0] = [str(SOURCE / 'clients/beebium-python-client/tests' / d) for d in ('ns32016', '')]
import ns32016_host as host

CODE, BUFFER = 0x900, 0x2000
FLAG, POINTER, COUNT, CHARACTER, BLOCK = 0x70, 0x72, 0x74, 0x76, 0x80
OSWRCH, OSBYTE, OSWORD = 0xFFEE, 0xFFF4, 0xFFF1

CURSOR_ROW = 25  # a variable
ROW = 640 * 3  # bytes in a row of a picture

# Waits for the flag, writes the bytes in the buffer, makes two calls, and clears the flag.
PROGRAM = bytes([
    0xA5, FLAG, 0xF0, 0xFC, 0xA9, BUFFER & 255, 0x85, POINTER, 0xA9, BUFFER >> 8, 0x85, POINTER + 1,
    0xA5, COUNT, 0x05, COUNT + 1, 0xF0, 24, 0xA0, 0, 0xB1, POINTER, 0x20, OSWRCH & 255, OSWRCH >> 8,
    0xE6, POINTER, 0xD0, 2, 0xE6, POINTER + 1, 0xA5, COUNT, 0xD0, 2, 0xC6, COUNT + 1, 0xC6, COUNT, 0x4C, 0x0C, 0x09,
    0xA9, 135, 0x20, OSBYTE & 255, OSBYTE >> 8, 0x86, CHARACTER, 0xA2, BLOCK, 0xA0, 0, 0xA9, 9, 0x20, OSWORD & 255, OSWORD >> 8,
    0xA9, 0, 0x85, FLAG, 0xF0, 0xC0,
])  # fmt: skip
DONE = CODE + len(PROGRAM) - 2


# ---- The BBC Micro ----


def dots(memory, mode):
    """The screen's memory as the number of a colour for each dot. "memory" starts at the top left character."""
    columns, rows, colours, width, _ = MODES[mode]
    bits = {2: 1, 4: 2, 16: 4}[colours]
    in_byte = 8 // bits
    height = 10 if rows == 25 else 8
    table = [
        [sum((b >> (in_byte * i + in_byte - 1 - dot) & 1) << i for i in range(bits)) for dot in range(in_byte)]
        for b in range(256)
    ]  # fmt: skip
    across = width // in_byte
    out = bytearray(256 * width)
    for row in range(rows):
        for line in range(8):
            at = (row * height + line) * width
            for x in range(across):
                byte = memory[(row * across + x) * 8 + line]
                out[at + x * in_byte : at + (x + 1) * in_byte] = bytes(table[byte])
    return bytes(out)


def enlarge(frame):
    """A frame as 640 dots across and at least 500 down, with 3 bytes for each: blue, green and red."""
    across, down = 640 // frame.width, 1 if frame.height == 500 else 2
    row, pixels = frame.width * 4, frame.pixels
    rows = [pixels[i : i + row] for i in range(0, len(pixels), row)]
    wide = {r: b''.join(r[i : i + 3] * across for i in range(0, row, 4)) for r in set(rows)}
    return b''.join(wide[r] * down for r in rows)


class Acorn:
    def __init__(s, bbc):
        s.bbc = bbc
        bbc.run_until_or_timeout(lambda: False, emulated_seconds=2)
        s.memory = bbc.memory.region('main_ram')
        s.write(CODE, PROGRAM)
        s.write(FLAG, b'\0')
        bbc.keyboard.type(f'CALL &{CODE:X}\n')
        bbc.run_until_or_timeout(lambda: False, emulated_seconds=1)
        bbc.debugger.ensure_stopped()

    def write(s, address, data):
        s.bbc.debugger.ensure_stopped()
        s.memory.bus.write(address, data)

    def read(s, address, size):
        return bytes(s.memory.peek.read(address, size))

    def run(s, out, point):
        s.write(BUFFER, out)
        s.write(COUNT, words(len(out)))
        s.write(BLOCK, point + b'\0')
        s.write(FLAG, b'\1')
        s.bbc.debugger.run_to(CODE + 4)  # where it has seen the flag
        s.bbc.debugger.run_to(DONE, timeout=120)

    def results(s, mode):
        """As screen_tool.c gives them."""
        v = s.read(0x300, 0x60)
        start = v[0x50] | v[0x51] << 8
        if mode == TELETEXT:
            size, low = 1000, 0x7C00
        else:
            columns, rows, colours, width, low = MODES[mode]
            size = width * {2: 1, 4: 2, 16: 4}[colours] * rows
        whole = s.read(low, 0x8000 - low)
        screen = (whole[start - low :] + whole)[:size]
        if mode == TELETEXT:
            screen = screen.translate(bytes.maketrans(b'_`#', b'#_`'))
        else:
            screen = dots(screen, mode)
        head = bytes([v[0x55], s.read(BLOCK + 4, 1)[0], s.read(CHARACTER, 1)[0]])
        return head, v[:VARIABLES], screen

    def pictures(s):
        """Every picture that the video makes in the next few seconds. Flashing gives two."""
        found = {}
        s.bbc.run_fields(8)  # the first may have some of the old picture
        for _ in range(12):
            s.bbc.run_fields(8)
            frame = s.bbc.video.capture_frame()
            found[enlarge(frame)] = 1
        return list(found)


# ---- Comparing ----


def differences(theirs, ours, mode):
    """The names of the parts that differ."""
    bad = []
    names = ('mode', 'colour of a dot', 'character')
    for i, name in enumerate(names):
        if theirs[0][i] != ours[0][i] and not (i == 1 and mode not in GRAPHICS_MODES):
            bad.append(f'{name}: {theirs[0][i]}, and ours is {ours[0][i]}')
    checked = [*range(8, 12), 24, 25]
    if mode in GRAPHICS_MODES:
        checked += [*range(8), *range(12, 24), *range(36, 40)]
    for i in checked:
        if theirs[1][i] != ours[1][i]:
            bad.append(f'variable {i}: {theirs[1][i]}, and ours is {ours[1][i]}')
    width = 40 if mode == TELETEXT else MODES[mode][3]
    wrong = [i for i in range(len(theirs[2])) if theirs[2][i] != ours[2][i]]
    if wrong:
        y, x = divmod(wrong[0], width)
        bad.append(f'{len(wrong)} dots, the first at {x},{y}: {theirs[2][wrong[0]]}, and ours is {ours[2][wrong[0]]}')  # fmt: skip
    return bad


def our_pictures(file, size):
    """The two that screen_tool.c has written, without the lines at the bottom that Beebium doesn't have."""
    data = file.read_bytes()
    file.unlink()
    whole = len(data) // 2
    return [data[i * whole :][:size] for i in range(2)]


def are_pictures(theirs, ours):
    """Are both of ours there? Another may be there too, with some lines from each, as flashing changes in the middle."""
    rows = [{(i, p[i : i + ROW]) for i in range(0, len(p), ROW)} for p in (*ours, *theirs)]
    return set(ours) <= set(theirs) and all(r <= rows[0] | rows[1] for r in rows[2:])


def main():
    tool, folder = map(pathlib.Path, sys.argv[1:3])
    seed, count, first = ([int(x) for x in sys.argv[3:]] + [1, 200, None][len(sys.argv) - 3 :])[:3]
    folder.mkdir(parents=True, exist_ok=True)
    batches = make_batches(seed, count, first)
    ours = run_tool(tool, folder, batches, folder)
    sums = []
    host.configure(os.environ['BEEBIUM_SERVER'], SOURCE / 'roms')
    failed = skipped = 0
    lost = False
    with host.launch([], 'model-b') as bbc:
        acorn = Acorn(bbc)
        for i, ((out, point), our) in enumerate(zip(batches, ours)):
            mode = our[0][0]
            acorn.run(out, point)
            theirs = acorn.results(mode)
            lost = (lost and bytes([22]) not in out[:1]) or theirs[1][CURSOR_ROW] >= MODES[mode][1]
            skipped += lost
            sums.append('skipped' if lost else f'{zlib.crc32(b"".join(our)):08x}')
            if lost:
                continue
            bad = differences(theirs, our, mode)
            pictures = acorn.pictures()
            if not are_pictures(
                pictures, our_pictures(folder / f'picture_{i}.bin', len(pictures[0]))
            ):
                bad.append('the picture')
            if bad:
                failed += 1
                print(
                    f'batch {i}, MODE {mode}, {"" if first is None else [*out]}: '
                    + '; '.join(bad[:4]),
                    flush=True,
                )
    print(f'{len(batches)} batches, {failed} failed, {skipped} skipped')
    (folder / 'sums.txt').write_text('\n'.join(sums) + '\n')
    return failed > 0


if __name__ == '__main__':
    sys.exit(main())
