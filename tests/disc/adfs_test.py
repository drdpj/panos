"""Compare the ADFS code in disc/ with AcornDiskWrangler, on random changes to discs.

usage: adfs_test.py DISC_TOOL ACORNDW FOLDER [IMAGE]

DISC_TOOL is built from disc_tool.c. ACORNDW is AcornDiskWrangler's command line program. FOLDER is for files that can
be lost. IMAGE is a hard disc to read all the files of, in both ways.

1. Each program makes the same new files and directories, deletes, and changes. The discs must be the same in every byte
   that isn't free.
2. The C makes changes of every kind, also ones that must fail. A list kept here says what should be on the disc, and
   AcornDiskWrangler must find nothing wrong with it.
3. The same, but the machine stops in the middle of a change. The disc must still make sense, and no other file may be hurt.
"""

import pathlib
import random
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

from disc_model import REFUSED, Model, checksum, random_change, run

TOOL, WRANGLER, FOLDER = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
NAMES = 'a B Cc dDd Hello-mod Library ELITE x1 x2 x3 zebra long-name1 _ (q) ~tilde'.split()


def wrangler(*arguments, input=None):
    done = subprocess.run(
        [WRANGLER, *map(str, arguments)], input=input, capture_output=True, text=True
    )
    return done.returncode, done.stdout + done.stderr


class Files:
    """Files on the host to copy from. AcornDiskWrangler takes the addresses and attributes from an .inf file."""

    def __init__(self, folder):
        self.folder, self.count = folder, 0
        folder.mkdir(parents=True, exist_ok=True)

    def make(self, rnd, name, sizes):
        size = rnd.choice(sizes)
        data = rnd.randbytes(size)
        load, execute = rnd.getrandbits(32), rnd.getrandbits(32)
        attributes = rnd.choice((3, 3, 3, 1, 7))
        folder = self.folder / str(self.count)
        folder.mkdir()
        self.count += 1
        path = folder / name
        path.write_bytes(data)
        access = attributes & 3 | (8 if attributes & 4 else 0)
        path.with_name(name + '.inf').write_text(
            f'{name} {load:08X} {execute:08X} {size:08X} {access:02X}\n'
        )
        return path, data, load, execute, attributes


def new_disc(path, sectors=1280):
    path.unlink(missing_ok=True)
    kind = {640: 'adfs-s', 1280: 'adfs-m'}[sectors]  # an image of an L disc interleaves its sides
    code, text = wrangler('new', path, f'--format={kind}')
    assert code == 0, text


# ---- 1. The same bytes ----


def normal(disc):
    """Clears what may be different:
    the free sectors, as AcornDiskWrangler never writes a file that is deleted before it saves the disc
    the attributes in a directory's own copy of its name. AcornDiskWrangler sets them, but Acorn's ADFS doesn't
    """
    disc = bytearray(disc)
    for i in range(0, disc[0x1FE], 3):
        start, length = (
            int.from_bytes(disc[at + i : at + i + 3], 'little') * 256 for at in (0, 256)
        )
        disc[start : start + length] = bytes(length)
    for sector in range(2, len(disc) // 256 - 4):
        at = sector * 256
        if disc[at + 1 : at + 5] == b'Hugo' == disc[at + 0x4FB : at + 0x4FF]:
            for i in range(at + 0x4CC, at + 0x4D6):
                disc[i] &= 0x7F
    return bytes(disc)


def same_bytes(seed):
    rnd = random.Random(seed)
    files = Files(FOLDER / f'same{seed}')
    ours, theirs = FOLDER / f'ours{seed}.adm', FOLDER / f'theirs{seed}.adm'
    new_disc(theirs)
    ours.write_bytes(theirs.read_bytes())
    here, script, commands = {'$': 'D'}, [], []
    for _ in range(60):
        folders = [p for p, v in here.items() if v == 'D' and p.count('.') < 5]
        path = rnd.choice(folders) + '.' + rnd.choice(NAMES)
        others = [p for p in here if p != '$' and not any(q.startswith(p + '.') for q in here)]
        k = rnd.randrange(10)
        taken = any(p.lower() == path.lower() for p in here)
        if k < 5 and not taken:
            host, data, load, execute, attributes = files.make(
                rnd, path.rsplit('.', 1)[1], (0, 1, 255, 256, 257, 5000, 30000)
            )
            script.append(f'put "{host.as_posix()}" {path.rsplit(".", 1)[0]}')
            commands.append(('put', path, host, f'{load:x}', f'{execute:x}', attributes))
            here[path] = 'L' if attributes & 4 else 'F'
        elif k < 7 and not taken:
            script.append(f'mkdir {path}')
            commands.append(('mkdir', path))
            here[path] = 'D'
        elif k < 9 and others:
            p = rnd.choice(others)
            if here[p] == 'L':
                continue
            script.append(f'rm {p} -r')
            commands.append(('rm', p))
            del here[p]
        elif others:
            p = rnd.choice(others)
            to = p.rsplit('.', 1)[0] + '.' + rnd.choice(NAMES)
            if here[p] == 'L' or any(q.lower() == to.lower() for q in here):
                continue
            script.append(f'mv {p} {to}')
            commands.append(('mv', p, to))
            here[to] = here.pop(p)
    code, text = wrangler('script', theirs, '-', input='\n'.join(script) + '\n')
    assert code == 0, (seed, text)
    for command, (result, _) in zip(commands, run(TOOL, ours, commands)):
        assert result == '0', (seed, command, result)
    a, b = normal(ours.read_bytes()), normal(theirs.read_bytes())
    if a != b:
        first = next(i for i in range(len(a)) if a[i] != b[i])
        sys.exit(f'same_bytes {seed}: different at sector {first >> 8:x}, byte {first & 255:x}')
    return len(commands)


# ---- 2 and 3. A model of what should happen ----


def number(disc, at, size):
    return int.from_bytes(disc[at : at + size], 'little')


def used_pieces(disc, sector):
    """Where each file and directory inside this directory is: (first sector, how many)"""
    for at in range(sector * 256 + 5, sector * 256 + 5 + 47 * 26, 26):
        if disc[at] == 0:
            return
        length, start = number(disc, at + 18, 4), number(disc, at + 22, 3)
        yield start, (length + 255) // 256
        if disc[at + 3] & 0x80:
            yield from used_pieces(disc, start)


def check_space(disc, seed, lost_space):
    """Every sector must be free, or in one file. AcornDiskWrangler doesn't check this."""
    pieces = [(number(disc, i, 3), number(disc, 256 + i, 3)) for i in range(0, disc[0x1FE], 3)]
    pieces += [p for p in used_pieces(disc, 2) if p[1]]
    after = 7
    for start, count in sorted(pieces):
        assert start >= after, (seed, f'sector {start:x} is used twice')
        assert lost_space or start == after, (seed, f'sector {after:x} is lost')
        after = start + count
    size = number(disc, 0xFC, 3)
    assert after <= size and (lost_space or after == size), (seed, f'{after:x} of {size:x}')


def check_disc(image, seed, lost_space=False):
    code, text = wrangler('check', image)
    assert code == 0, (seed, text)
    check_space(image.read_bytes(), seed, lost_space)


def by_model(seed):
    rnd = random.Random(1000 + seed)
    files = Files(FOLDER / f'model{seed}')
    image = FOLDER / f'model{seed}.img'
    new_disc(image, rnd.choice((640, 1280)))
    model = Model()
    sizes = rnd.choice(((0, 1, 256, 600), (100, 3000, 20000), (256, 40000, 90000)))
    commands, expected = [], []
    for _ in range(150):
        # The model doesn't know when a disc is full, so what really happened is asked each time.
        command, change = random_change(rnd, model, files, NAMES, sizes)
        (result, _), (_, tree) = run(TOOL, image, [command, ('tree',)])
        if result not in REFUSED:
            want = change(model)
            assert result == want, (seed, command, result, want)
        assert set(tree) == model.tree(), (seed, command, result, set(tree) ^ model.tree())
        commands.append(result)
    check_disc(image, seed)
    return commands


def stopped(seed):
    """The writes stop somewhere in a change. Afterwards the disc has the file as it was before, or after."""
    rnd = random.Random(2000 + seed)
    files = Files(FOLDER / f'stop{seed}')
    image, copy = FOLDER / f'stop{seed}.img', FOLDER / f'stopped{seed}.img'
    new_disc(image)
    model = Model()
    count = 0
    for i in range(60):
        command, change = random_change(rnd, model, files, NAMES, (0, 256, 3000, 9000))
        before = model.tree()
        old = dict(model.files)
        if i > 15:
            result = run(TOOL, image, [('tree',)])
            after_model = Model()
            after_model.files = dict(model.files)
            change(after_model)
            for writes in range(6):
                copy.write_bytes(image.read_bytes())
                run(TOOL, copy, [('fail', writes), command])
                (result, tree) = run(TOOL, copy, [('tree',)])[0]
                assert result == '0', (seed, command, writes, result)
                hurt = (before & after_model.tree()) - set(tree)
                assert not hurt, (seed, command, writes, hurt)
                if command[0] not in (
                    'mv',
                    'write',
                ):  # a file may be in both places, or partly written
                    assert set(tree) in (before, after_model.tree()), (seed, command, writes)
                    check_disc(copy, seed, lost_space=True)
                count += 1
        model.files = old
        ((result, _),) = run(TOOL, image, [command])
        if result not in REFUSED:
            change(model)
    return count


def full_disc():
    """With nothing free, half of the map is all zeros, and its check byte is the only one that is FF."""
    image, host = FOLDER / 'full.adm', FOLDER / 'full'
    new_disc(image, 640)
    host.write_bytes(bytes(range(256)) * 633)
    commands = [('put', '$.All', host, '0', '0', '3'), ('mkdir', '$.No'), ('tree',)]
    results = [r for r, _ in run(TOOL, image, commands)]
    assert results == ['0', '-c6', '0'], results
    assert (
        image.read_bytes()[0x1FF] == 0xFF
    )  # AcornDiskWrangler allows 0 here, but Acorn's ADFS doesn't
    check_disc(image, 'full')


# ---- A real disc ----


def read_real(image):
    """Every file of a hard disc, compared with what AcornDiskWrangler extracts."""
    out = FOLDER / 'real'
    out.mkdir()
    tree = run(TOOL, image, [('tree',)])[0][1]
    code, text = wrangler('get', image, '$', out)
    assert code == 0, text
    sums = sorted(line.split('\t')[6] for line in tree if '\tF\t' in line)
    theirs = sorted(
        f'{checksum(p.read_bytes()):x}'
        for p in out.rglob('*')
        if p.is_file() and p.suffix != '.inf'
    )
    assert sums == theirs, (len(sums), len(theirs))
    return len(sums)


def main():
    FOLDER.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(8) as pool:
        real = pool.submit(read_real, pathlib.Path(sys.argv[4])) if len(sys.argv) > 4 else None
        same = list(pool.map(same_bytes, range(24)))
        models = [r for part in pool.map(by_model, range(12)) for r in part]
        stops = list(pool.map(stopped, range(6)))
        full_disc()
        print(f'the same bytes as AcornDiskWrangler: {sum(same)} changes to {len(same)} discs')
        kinds = {r: models.count(r) for r in sorted(set(models))}
        print(f'as the model says: {len(models)} changes, with these results: {kinds}')
        print(f'stopped in the middle: {sum(stops)} times')
        if real:
            print(f'a hard disc: {real.result()} files the same')


if __name__ == '__main__':
    main()
