"""Random bytes for the VDU drivers, and what our own make of them. screen_test.py and tests/real/screen_both.py share this."""

import random
import subprocess

# Each mode: columns, rows, colours, width of the picture, and where its memory starts.
MODES = [
    (80, 32, 2, 640, 0x3000), (40, 32, 4, 320, 0x3000), (20, 32, 16, 160, 0x3000), (80, 25, 2, 640, 0x4000), (40, 32, 2, 320, 0x5800),
    (20, 32, 4, 160, 0x5800), (40, 25, 2, 320, 0x6000), (40, 25, 2, 320, 0x7C00),
]  # fmt: skip
TELETEXT, VARIABLES, HEADER = 7, 40, 47
LIMIT = 0xF00  # of the bytes in a batch
NO_CURSOR = bytes([23, 1, 0, 0, 0, 0, 0, 0, 0, 0])
GRAPHICS_MODES = (0, 1, 2, 4, 5)


# ---- What to write ----


def words(*numbers):
    return b''.join((n & 0xFFFF).to_bytes(2, 'little') for n in numbers)


def place(r):
    """Most are on the screen, some are near it and a few are far away. Some are on one row, for triangles with no height."""
    if r.random() < 0.25:
        return r.randint(0, 1279), 512
    far = r.choice([0, 0, 0, 0, 0, 300, 300, 9000])
    return r.randint(-far, 1279 + far), r.randint(-far, 1023 + far)


def text(r, mode):
    if mode == TELETEXT:
        return bytes(
            r.choice([r.randint(32, 126), r.randint(128, 159), r.randint(160, 255)])
            for _ in range(r.randint(1, 60))
        )
    return bytes(
        r.choice([r.randint(32, 126), r.randint(128, 255)]) for _ in range(r.randint(1, 40))
    )


def plot(r):
    code = r.choice([
        4, 5, 5, 6, 7, 1, 2, 3, 69, 70, 71, 65, 85, 85, 86, 87, 81, 77, 77, 73, 79, 76, 95, 91, 93, 92, 21, 29, 13, 14, 53, 101, 130,
        r.randint(0, 31), r.randint(64, 95),
    ])  # fmt: skip
    if code & 4 == 0 and r.random() < 0.8:
        return bytes([25, code]) + words(r.randint(-300, 300), r.randint(-300, 300))
    return bytes([25, code]) + words(*place(r))


def window(r, columns, rows):
    left, right = sorted(r.randrange(columns + 1) for _ in range(2))
    top, bottom = sorted(r.randrange(rows + 1) for _ in range(2))
    return bytes([28, left, bottom, right, top])


def move_start(r, mode):
    """Has the video chip start from another part of the screen's memory."""
    start = r.randrange(MODES[mode][4] // 8, 0x8000 // 8)
    return bytes([23, 0, 12, start >> 8, *[0] * 6, 23, 0, 13, start & 255, *[0] * 6])


def step(r, mode):
    columns, rows = MODES[mode][:2]
    kind = r.randrange(26 if mode in GRAPHICS_MODES else 14)
    simple = {
        3: [r.choice([8, 9, 10, 11, 13])] * r.randint(1, 9), 4: [10] * r.randint(1, 30), 5: [11] * r.randint(1, 9), 6: [127] * r.randint(1, 5),
        7: [31, r.randrange(columns + 3), r.randrange(rows + 3)], 8: [17, r.randrange(256)], 9: [r.choice([12, 30, 26, 20, 30, 13])],
        12: [19, r.randrange(16), r.randrange(16), 0, 0, 0], 13: [21, 65, 17, 1, 10, 6], 22: [16], 23: [r.choice([4, 5, 5])],
        24: [18, r.choice([0, 0, 1, 2, 3, 4, 5]), r.randrange(256)],
    }  # fmt: skip
    if kind in simple:
        return bytes(simple[kind])
    if kind <= 2:
        return text(r, mode)
    if kind == 10:
        return window(r, columns, rows)
    if kind == 14:
        return move_start(r, mode)
    if kind == 11:
        return bytes([23, r.randint(128, 255), *(r.randrange(256) for _ in range(8))])
    if kind == 21:
        corners = [*place(r), *place(r)]
        if r.random() < 0.8:
            corners = [min(corners[::2]), min(corners[1::2]), max(corners[::2]), max(corners[1::2])]
        return bytes([24]) + words(*corners)
    if kind == 25:
        return bytes([29]) + words(*(r.choice([0, r.randint(-500, 900)]) for _ in range(2)))
    return b''.join(plot(r) for _ in range(r.randint(1, 4)))


def make_batch(r, number):
    """The bytes, in steps, and the place for OS_WORD 9. A mode lasts for a few batches."""
    steps = []
    if number == 0:
        steps.append(bytes([22, TELETEXT]) + NO_CURSOR)  # as the BBC Micro starts
        steps += [bytes([23, c, *(r.randrange(256) for _ in range(8))]) for c in range(128, 160)]
    if number % 5 == 0:
        make_batch.mode = r.randrange(8)
        steps.append(bytes([22, make_batch.mode]))
    steps += [step(r, make_batch.mode) for _ in range(r.randint(1, 25))]
    steps.append(NO_CURSOR)
    return steps, words(*place(r))


def make_batches(seed, count, first):
    r = random.Random(seed)
    batches = [make_batch(r, i) for i in range(count)]
    if first is None:
        return [(b''.join(steps), point) for steps, point in batches]
    small = [(x, point) for steps, point in batches[first:] for x in steps]
    return [(b''.join(batches[0][0][:33]), batches[0][1]), *small]


def our_results(data):
    at = 0
    while at < len(data):
        mode = data[at]
        size = 1000 if mode == TELETEXT else 256 * MODES[mode][3]
        yield data[at : at + 3], data[at + 3 : at + HEADER], data[at + HEADER : at + HEADER + size]
        at += HEADER + size


def run_tool(tool, folder, batches, *more):
    """Has screen_tool.c write each batch, and returns its results: a few calls, the variables with the
    sum of the pictures after them, and the dots."""
    assert max(len(out) for out, _ in batches) <= LIMIT
    (folder / 'batches.bin').write_bytes(b''.join(p + words(len(out)) + out for out, p in batches))
    subprocess.run([tool, folder / 'batches.bin', folder / 'results.bin', *more], check=True)
    return list(our_results((folder / 'results.bin').read_bytes()))
