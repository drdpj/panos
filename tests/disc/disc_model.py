"""A model of a disc in Python, that says what each change to a real one should do. adfs_test.py and fat_test.py use it."""

import functools
import subprocess

# What disc_tool writes for errors, which have the BBC Micro's numbers.
BAD_RENAME, DIRECTORY_FULL, NOT_EMPTY, OUTSIDE, LOCKED, EXISTS, NOT_FOUND = (
    '-b0',
    '-b3',
    '-b4',
    '-b7',
    '-c3',
    '-c4',
    '-d6',
)
# The model doesn't know when a disc is full. If one of these is the result, nothing should have changed.
REFUSED = ('-c6', '-99')


@functools.lru_cache(20000)
def checksum(data):
    total = 0
    for b in data:
        total = (total * 31 + b) & 0xFFFFFFFF
    return total


def run(tool, image, commands):
    """Runs disc_tool with commands. Returns [(result, what it wrote)]"""
    text = ''.join('\t'.join(map(str, c)) + '\n' for c in commands)
    done = subprocess.run([tool, str(image)], input=text.encode('latin1'), capture_output=True)
    results, lines = [], []
    for line in done.stdout.decode('latin1').splitlines():
        if line.startswith('= '):
            results.append((line[2:], lines))
            lines = []
        else:
            lines.append(line)
    assert done.returncode == 0 and len(results) == len(commands), (done, commands[-1])
    return results


class Model:
    """What should be on the disc: {path in small letters: (path, 'D' or data, load, execute, attributes)}"""

    most_files = 47  # in a directory
    directory_size = 0x500
    new_directory = 0, 0, 3
    keeps_name = False  # does a file that is replaced keep the capitals of its old name?

    def __init__(self):
        self.files = {'$': ('$', 'D', 0, 0, 3)}

    def kept(self, *details):
        """The addresses and attributes that a file has after these are given to it."""
        return details

    def inside(self, key):
        return [k for k in self.files if k.startswith(key + '.')]

    def parent_result(self, path):
        """What is wrong with the directory that this path is in?"""
        parent = self.files.get(path.rsplit('.', 1)[0].lower())
        return None if parent and parent[1] == 'D' else NOT_FOUND

    def full(self, path):
        folder = path.rsplit('.', 1)[0].lower()
        return sum(k.rsplit('.', 1)[0] == folder for k in self.files if k != '$') >= self.most_files

    def proper(self, path):
        """The path as the disc has it: capitals are kept from when each directory was made."""
        parent, name = path.rsplit('.', 1)
        return self.files[parent.lower()][0] + '.' + name

    def put(self, path, data, *details):
        old = self.files.get(path.lower())
        wrong = self.parent_result(path)
        if wrong or (old and old[1] == 'D'):
            return wrong or EXISTS
        if old and old[4] & 4:
            return LOCKED
        if not old and self.full(path):
            return DIRECTORY_FULL
        name = old[0] if old and self.keeps_name else self.proper(path)
        self.files[path.lower()] = (name, data, *self.kept(*details))
        return '0'

    def mkdir(self, path):
        wrong = self.parent_result(path)
        if wrong or path.lower() in self.files:
            return wrong or EXISTS
        if self.full(path):
            return DIRECTORY_FULL
        self.files[path.lower()] = (self.proper(path), 'D', *self.new_directory)
        return '0'

    def rm(self, path):
        file = self.files.get(path.lower())
        if not file:
            return NOT_FOUND
        if file[4] & 4:
            return LOCKED
        if self.inside(path.lower()):
            return NOT_EMPTY
        del self.files[path.lower()]
        return '0'

    def write(self, path, start, data):
        file = self.files.get(path.lower())
        if not file or file[1] == 'D':
            return NOT_FOUND
        if file[4] & 4:
            return LOCKED
        if start > len(file[1]):
            return OUTSIDE
        self.files[path.lower()] = (
            file[0],
            file[1][:start] + data + file[1][start + len(data) :],
            *file[2:],
        )
        return '0'

    def set(self, path, *details):
        file = self.files.get(path.lower())
        if not file:
            return NOT_FOUND
        self.files[path.lower()] = (*file[:2], *self.kept(*details))
        return '0'

    def mv(self, path, to):
        old, new = path.lower(), to.lower()
        if old not in self.files:
            return NOT_FOUND
        if self.files[old][4] & 4:
            return LOCKED
        if self.parent_result(to):
            return NOT_FOUND
        if new in self.files and new != old:
            return EXISTS
        if self.files[old][1] == 'D' and new.startswith(old + '.'):
            return BAD_RENAME
        if new.rsplit('.', 1)[0] != old.rsplit('.', 1)[0] and self.full(to):
            return DIRECTORY_FULL
        to = self.proper(to)
        for key in [old, *self.inside(old)]:
            file = self.files.pop(key)
            self.files[new + key[len(old) :]] = (to + file[0][len(path) :], *file[1:])
        return '0'

    def tree(self):
        lines = set()
        for path, data, load, execute, attributes in self.files.values():
            if path == '$':
                continue
            size, total, kind = (
                (self.directory_size, 0, 'D') if data == 'D' else (len(data), checksum(data), 'F')
            )
            lines.add(f'{path}\t{kind}\t{load:x}\t{execute:x}\t{size:x}\t{attributes:x}\t{total:x}')
        return lines


def random_change(rnd, model, files, names, sizes):
    """Returns the command, and a function that does the same to a model."""
    everything = [v[0] for k, v in model.files.items() if k != '$']
    folders = [v[0] for v in model.files.values() if v[1] == 'D' and v[0].count('.') < 5]
    new = rnd.choice(folders) + '.' + rnd.choice([*names] + [f'f{rnd.randrange(60)}'] * 8)
    path = rnd.choice(everything) if everything and rnd.random() < 0.9 else new
    if rnd.random() < 0.3:
        path = path.swapcase()
    k = rnd.randrange(16)
    if k < 5:
        target = path if rnd.random() < 0.3 else new
        host, data, *details = files.make(rnd, 'f', sizes)
        command = ('put', target, host, *(f'{d:x}' for d in details))
        return command, lambda m: m.put(target, data, *details)
    if k < 6:
        return ('mkdir', new), lambda m: m.mkdir(new)
    if k < 8:
        return ('rm', path), lambda m: m.rm(path)
    if k < 10:
        return ('mv', path, new), lambda m: m.mv(path, new)
    if k < 14:
        host, data, *_ = files.make(rnd, 'f', sizes)
        old = model.files.get(path.lower(), ('', 'D'))[1]
        size = 0 if old == 'D' else len(old)
        start = rnd.choice((0, size, size, size, size // 2, rnd.randrange(size + 1), size + 1))
        return ('write', path, f'{start:x}', host), lambda m: m.write(path, start, data)
    details = rnd.getrandbits(32), rnd.getrandbits(32), rnd.choice((3, 1, 2, 7, 9))
    return ('set', path, *(f'{d:x}' for d in details)), lambda m: m.set(path, *details)
