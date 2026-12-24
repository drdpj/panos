"""Test the FAT code in disc/, on discs that Linux made, with random changes. Linux's fsck.fat checks the results.

usage: fat_test.py DISC_TOOL FOLDER

DISC_TOOL is built from disc_tool.c. FOLDER is for files that can be lost. mkfs.fat and fsck.fat must be on the PATH, or
on Windows in WSL. Set FAT_SHELL to the command that runs them, such as "wsl -d Ubuntu --".

1. A list kept here says what should be on the disc after each change, and fsck.fat must find nothing wrong.
2. The same, but the machine stops in the middle of a change. No other file may be hurt.
3. pyfatfs, a FAT reader by other people, must find the same files.
"""

import datetime
import os
import pathlib
import random
import shlex
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import pyfatfs.PyFatFS
from disc_model import DIRECTORY_FULL, REFUSED, Model, checksum, random_change, run

TOOL, FOLDER = sys.argv[1], pathlib.Path(sys.argv[2])
SHELL = shlex.split(os.environ.get('FAT_SHELL', ''))
KB = 1024
# name: size in KB, options for mkfs.fat, where a partition begins (in 512 byte sectors)
DISCS = {
    'floppy': (1440, '-F 12', 0),
    'small-root': (720, '-F 12 -r 32', 0),
    'big-sectors': (800, '-F 12 -S 1024 -s 1', 0),
    'fat16': (8 * KB, '-F 16 -s 2', 0),
    'fat16-partition': (20 * KB, '-F 16 -s 4', 63),
    'fat32': (34 * KB, '-F 32 -s 1', 0),
    'fat32-partition': (70 * KB, '-F 32 -s 2', 2048),
    'fat32-one-table': (34 * KB, '-F 32 -s 1 -f 1', 0),
}
NAMES = """README/TXT readme/md a B Cc dDd Hello-mod NOEXT lower/txt MIXED/Txt A/B/C two/dots/here long,name;x plus+sign
    Exactly13char Exactly26charactersinthis1 ALongNameThatNeedsMoreThanOnePart/Text dup1longer dup1longish dup1longest""".split()
NAMES += [
    'with some spaces',
    ' leading',
    'caf\xe9',
    '\xc5ngstr\xf6m unit/dat',
    '\xe5start',
    'z' * 200,
    'y' * 255,
]
EPOCH = datetime.datetime(1900, 1, 1)


def host_path(path):
    """A path as the shell sees it. For WSL, C:/x is /mnt/c/x."""
    path = path.resolve().as_posix()
    return f'/mnt/{path[0].lower()}{path[2:]}' if SHELL and path[1] == ':' else path


def shell(command, *paths):
    line = [*SHELL, *shlex.split(command), *map(host_path, paths)]
    done = subprocess.run(line, capture_output=True)
    return done.returncode, (done.stdout + done.stderr).decode('utf8', 'replace')


class FatModel(Model):
    most_files = 1 << 30
    keeps_name = True
    directory_size = 0
    new_directory = 0xFFFFFF3A, 0xC8F20000, 3  # replaced below

    def kept(self, load, execute, attributes):
        """FAT keeps the date, in pairs of seconds from 1980, and whether a file is locked."""
        when = None
        if load >> 20 == 0xFFF:
            when = EPOCH + datetime.timedelta(milliseconds=10 * ((load & 0xFF) << 32 | execute))
        if not when or not 1980 <= when.year <= 2099:
            when = datetime.datetime(1980, 1, 1)
        when = when.replace(second=when.second & ~1, microsecond=0)
        stamp = int((when - EPOCH).total_seconds()) * 100
        return 0xFFFFFF00 | stamp >> 32, stamp & 0xFFFFFFFF, 5 if attributes & 4 else 3


FatModel.new_directory = FatModel().kept(0, 0, 3)


class Files:
    def __init__(self, folder):
        self.folder, self.count = folder, 0
        folder.mkdir(parents=True, exist_ok=True)

    def make(self, rnd, name, sizes):
        data = rnd.randbytes(rnd.choice(sizes))
        path = self.folder / str(self.count)
        self.count += 1
        path.write_bytes(data)
        load = rnd.choice((0xFFFFFF00 | rnd.randrange(0x3A, 0x96), 0xFFFFFF5D, rnd.getrandbits(31)))
        return path, data, load, rnd.getrandbits(32), rnd.choice((3, 3, 3, 3, 7))


def new_disc(path, kind):
    """Makes an empty disc, with mkfs.fat."""
    kb, options, start = DISCS[kind]
    bare = path.with_suffix('.bare')
    bare.write_bytes(b'')
    os.truncate(bare, kb * KB)
    code, text = shell(f'mkfs.fat {options} -n TEST', bare)
    assert code == 0, text
    if start == 0:
        bare.replace(path)
        return
    table = bytearray(512)
    entry = (
        bytes((0, 0, 0, 0, 0x0E, 0, 0, 0))
        + start.to_bytes(4, 'little')
        + (kb * 2).to_bytes(4, 'little')
    )
    table[446:462], table[510:] = entry, b'\x55\xaa'
    path.write_bytes(bytes(table).ljust(start * 512, b'\0') + bare.read_bytes())
    bare.unlink()


def bare_disc(image, kind):
    """The disc without what comes before its partition, for programs that don't know about them."""
    start = DISCS[kind][2]
    if start == 0:
        return image
    bare = image.with_suffix('.check')
    bare.write_bytes(image.read_bytes()[start * 512 :])
    return bare


def check_disc(image, kind, what):
    code, text = shell('fsck.fat -n -v', bare_disc(image, kind))
    assert code == 0 and 'Leaving filesystem unchanged' not in text, (kind, what, text[-1500:])


def pyfatfs_tree(image, kind):
    """The lines that disc_tool should write for the files, without the dates and attributes."""
    disc = pyfatfs.PyFatFS.PyFatFS(
        str(image), encoding='latin1', offset=DISCS[kind][2] * 512, read_only=True
    )
    lines = set()
    for path, folders, files in disc.walk.walk('/'):
        for f in [*folders, *files]:
            full = path.rstrip('/') + '/' + f.name
            shown = '$.' + '.'.join(
                part.replace('.', '\0') for part in full[1:].split('/')
            ).replace('\0', '/')
            total = 0 if f.is_dir else checksum(disc.readbytes(full))
            lines.add((shown, 'D' if f.is_dir else 'F', f'{total:x}'))
    disc.close()
    return lines


def by_model(kind, seed):
    rnd = random.Random(f'{kind}{seed}')
    name = f'{kind}{seed}'
    files, image, model = Files(FOLDER / name), FOLDER / f'{name}.img', FatModel()
    new_disc(image, kind)
    sizes = rnd.choice(((0, 1, 511, 512, 513, 3000), (100, 4096, 40000), (512, 100000, 250000)))
    results = []
    for i in range(110):
        command, change = random_change(rnd, model, files, NAMES, sizes)
        (result, _), (_, tree) = run(TOOL, image, [command, ('tree',)])
        if result not in REFUSED and not (result == DIRECTORY_FULL and '32' not in kind):
            want = change(model)
            assert result == want, (kind, seed, i, command, result, want)
        assert set(tree) == model.tree(), (kind, seed, i, command, result, set(tree) ^ model.tree())
        results.append(result)
        if i % 37 == 35:
            check_disc(image, kind, (seed, i, command))
    ours = {tuple(line.split('\t')[k] for k in (0, 1, 6)) for line in tree}
    theirs = pyfatfs_tree(image, kind)
    assert ours == theirs, (kind, seed, ours ^ theirs)
    return results


def clashing_names():
    """Many files whose short names would be the same."""
    image, host = FOLDER / 'clash.img', FOLDER / 'clash'
    new_disc(image, 'fat16')
    host.write_bytes(b'x' * 700)
    names = [f'$.A long name number {i}/text' for i in range(25)]
    results = run(TOOL, image, [('put', n, host, '0', '0', '3') for n in names])
    assert all(r == '0' for r, _ in results), results
    check_disc(image, 'fat16', 'clashing names')
    assert {n for n, _, _ in pyfatfs_tree(image, 'fat16')} == set(names)


def rubbish_after_end():
    """What comes after the end of a directory can be anything. It must not appear when the end moves."""
    image, host = FOLDER / 'rubbish.img', FOLDER / 'rubbish'
    new_disc(image, 'fat16')
    host.write_bytes(b'x' * 700)
    disc = bytearray(image.read_bytes())
    ghost = b'GHOST   TXT\x20'.ljust(32, b'\0')
    label = disc.index(b'TEST       \x08', 1024)  # the name of the disc, which is first in the root
    disc[label + 64 : label + 256] = ghost * 6
    image.write_bytes(disc)
    for name in ('$.ONE', '$.TWO', '$.A longer name'):
        assert run(TOOL, image, [('put', name, host, '0', '0', '3')])[0][0] == '0'
        found = {n for n, _, _ in pyfatfs_tree(image, 'fat16')}
        assert not any('GHOST' in n for n in found) and name in found, found


def stopped(kind):
    rnd = random.Random(f'stop{kind}')
    files, image = Files(FOLDER / f'stop{kind}'), FOLDER / f'stop{kind}.img'
    copy, model = FOLDER / f'stopped{kind}.img', FatModel()
    new_disc(image, kind)
    count = 0
    for i in range(45):
        command, change = random_change(rnd, model, files, NAMES, (0, 512, 5000, 20000))
        before, after = model.tree(), FatModel()
        after.files = dict(model.files)
        change(after)
        for writes in range(0, 14 if i > 12 else 0):
            copy.write_bytes(image.read_bytes())
            run(TOOL, copy, [('fail', f'{writes:x}'), command])
            ((result, tree),) = run(TOOL, copy, [('tree',)])
            assert result == '0', (kind, command, writes, result)
            hurt = (before & after.tree()) - set(tree)
            assert not hurt, (kind, command, writes, hurt)
            if command[0] not in (
                'mv',
                'write',
            ):  # a file may have both names, or be partly written
                assert set(tree) in (before, after.tree()), (
                    kind,
                    command,
                    writes,
                    set(tree) ^ before,
                )
            count += 1
        ((result, _),) = run(TOOL, image, [command])
        if result not in (*REFUSED, DIRECTORY_FULL):
            change(model)
    return count


def main():
    clashing_names()
    rubbish_after_end()
    with ThreadPoolExecutor(8) as pool:
        jobs = [pool.submit(by_model, kind, seed) for kind in DISCS for seed in range(2)]
        stops = [pool.submit(stopped, kind) for kind in ('floppy', 'big-sectors', 'fat16')]
        results = [r for job in jobs for r in job.result()]
        kinds = {r: results.count(r) for r in sorted(set(results))}
        print(
            f'as the model, fsck.fat and pyfatfs say: {len(results)} changes to {len(jobs)} discs: {kinds}'
        )
        print(f'stopped in the middle: {sum(s.result() for s in stops)} times')


if __name__ == '__main__':
    main()
