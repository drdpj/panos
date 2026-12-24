"""Test the devices in disc/ through Panos's File, with random changes.

usage: device_test.py FILE_TOOL DISC_TOOL FOLDER

The tools are built from file_tool.c and disc_tool.c. FOLDER is for files that can be lost.

1. A list kept here says what should be on the disc after each command, and what the command should answer.
2. In the end, disc_tool must find the same files, with the names that they should have on the disc.
3. Files with names that Panos can't use must still be listed, and each name must lead to its file.
"""

import pathlib
import random
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import blank

FILE_TOOL, DISC_TOOL, FOLDER = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
NAMES = 'a b Hello Zoo src x!y'.split()
EXTENSIONS = ['', '', '-mod', '-c', '-text']
LONG_NAMES = """A long name/txt|A long name too/txt|name with spaces|under-score/and-dash|_begins|many/dots/in/this
    |exactly15chars_|sixteencharacter|/hidden|README/markdown|caf\xe9|brackets(1)/c|ALLCAPS/TXT|a+b|a,b|end/""".split(
    '|'
)
SESSIONS, LENGTH = 100, 120


class Model:
    """What should be on the disc. The keys are paths in small letters. A directory's value is None."""

    def __init__(self, device):
        self.exact = device == 'host'
        self.files, self.shown, self.current = {(): None}, {(): '$'}, ()

    def is_directory(self, path):
        return path in self.files and self.files[path] is None

    def is_busy(self, path):
        return self.current[: len(path)] == path

    def inside(self, path):
        return [p for p in self.files if len(p) == len(path) + 1 and p[: len(path)] == path]

    def can_make(self, path):
        return path and self.is_directory(path[:-1])

    def save(self, path, name, text):
        if not self.can_make(path) or self.is_directory(path):
            return False
        self.shown.setdefault(path, name.rstrip('-'))  # a file that is replaced keeps its capitals
        self.files[path] = text
        return True

    def create(self, path, name, text):
        return path not in self.files and self.save(path, name, text)

    def make_directory(self, path, name):
        if not self.can_make(path) or path in self.files:
            return False
        self.files[path], self.shown[path] = None, name
        return True

    def delete(self, path):
        if path not in self.files or self.is_busy(path) or self.inside(path):
            return False
        del self.files[path], self.shown[path]
        return True

    def rename(self, old, new, name):
        if (
            old not in self.files
            or (new in self.files and new != old)
            or not old
            or not self.can_make(new)
        ):
            return False
        directory = self.is_directory(old)
        if directory and (
            self.is_busy(old) or (new[: len(old)] == old and new != old) or '-' in name
        ):
            return False
        for p in [p for p in self.files if p[: len(old)] == old]:
            self.files[new + p[len(old) :]] = self.files.pop(p)
            self.shown[new + p[len(old) :]] = self.shown.pop(p)
        self.shown[new] = name.rstrip('-')
        return True

    def list(self, path, extension):
        if not self.is_directory(path):
            return None
        found = [p for p in self.inside(path) if p[-1].endswith(extension)]
        if self.exact:  # Acorn's code looks at capitals here, and nowhere else
            found = [p for p in found if self.shown[p].endswith(extension)]
        return sorted((p[-1], self.files[p]) for p in found)


def some_name(rnd, model, device):
    """A path that is often in the model, and one of the ways to write it."""
    directories = [p for p in model.files if model.is_directory(p)]
    path = rnd.choice(list(model.files)) if rnd.random() < 0.5 else None
    if model.current and rnd.random() < 0.15:
        path = model.current[: rnd.randrange(1, len(model.current) + 1)]
    if path is None:
        path = (*rnd.choice(directories), (rnd.choice(NAMES) + rnd.choice(EXTENSIONS)).lower())
    parts = [rnd.choice((str.upper, str.lower, str.title))(x) for x in path]
    if parts and '-' not in parts[-1] and rnd.random() < 0.15:
        parts[-1] += '-'  # an empty extension is the same as none
    ways = [
        '.'.join(('$', *parts)),
        '.'.join((':0', '$', *parts)),
        '.'.join((f'{device}::0.$', *parts)),
    ]
    here = len(model.current)
    if path[:here] == model.current and path != model.current:
        ways += ['.'.join(parts[here:])] * 3 + ['.'.join(('@', *parts[here:]))]
    if here and path[: here - 1] == model.current[:-1] and len(path) >= here:
        ways += ['.'.join(('^', *parts[here - 1 :]))]
    return path, rnd.choice(ways), parts[-1] if parts else '$'


def step(rnd, model, device):
    """A command, whether it should work, and the lines it should write (None if they aren't checked)."""
    path, name, last = some_name(rnd, model, device)
    kind = rnd.choice(
        'save save save create load load mkdir mkdir delete delete rename rename cd pwd info list list'.split()
    )
    if kind == 'save':
        text = 'x' * rnd.choice((0, 1, 200, 600)) + str(rnd.randrange(1000))
        return f'save\t{name}\t{text}', model.save(path, last, text), []
    if kind == 'create':
        return f'create\t{name}\t12c', model.create(path, last, '\0' * 300), []
    if kind == 'load':
        text = model.files.get(path)
        return f'load\t{name}', text is not None, [text] if text is not None else []
    if kind == 'mkdir':
        return f'mkdir\t{name}', '-' not in last and model.make_directory(path, last), []
    if kind == 'delete':
        return f'delete\t{name}', model.delete(path), []
    if kind == 'rename':
        new, new_name, new_last = some_name(rnd, model, device)
        return f'rename\t{name}\t{new_name}', model.rename(path, new, new_last), []
    if kind == 'cd':
        works = model.is_directory(path)
        model.current = path if works else model.current
        return f'cd\t{name}', works, []
    if kind == 'pwd':
        return 'pwd', True, ['.'.join((f'{device}::0.$', *model.current))]
    if kind == 'info':
        return f'info\t{name}', path in model.files, None
    extension = rnd.choice(EXTENSIONS)
    name = name.rstrip('-')  # File gets these wrong for a directory, as Acorn's does
    found = model.list(path, extension)
    lines = [f'{n}\t{int(t is None):x}\t{len(t or ""):x}' for n, t in found or ()]
    return f'list\t{name}\t{extension}', found is not None, lines


def obey(tool, image, commands):
    """Runs a tool. Returns the lines and the result of each command."""
    done = subprocess.run(
        [tool, str(image)], input='\n'.join(commands).encode('latin1') + b'\n', capture_output=True
    )
    answers, lines = [], []
    for line in done.stdout.decode('latin1').replace('\r', '').split('\n'):
        if line.startswith('= '):
            answers.append((line[2:], lines))
            lines = []
        else:
            lines.append(line)
    if done.returncode or len(answers) != len(commands):
        sys.exit(
            f'{tool} ended with {done.returncode} after {len(answers)} of {len(commands)}: {commands[len(answers) :][:1]}'
        )
    return answers


def on_disc(device, path):
    """The path that a file should have on the disc."""
    base, dash, extension = path[-1].partition('-')
    if not dash:
        parts = path
    elif device == 'adfs':
        parts = (*path[:-1], '_' + extension, base)
    else:
        parts = (*path[:-1], f'{base}/{extension}')
    return '.'.join(('$', *parts))


def image_of(device, name):
    image = FOLDER / f'{device}-{name}.img'
    image.write_bytes(blank.adfs(4096) if device == 'adfs' else blank.fat16())
    return image


def same_lines(got, want):
    """Names are compared in small letters, and in order. A directory's length isn't compared."""

    def plain(lines):
        rows = [x.lower().split('\t') for x in lines]
        return [r[:2] if len(r) == 3 and r[1] == '1' else r for r in rows]

    return plain(got) == plain(want)


def random_session(case):
    device, seed = case
    rnd, model, image = random.Random(seed), Model(device), image_of(device, seed)
    steps = [step(rnd, model, device) for _ in range(LENGTH)]
    problems = []
    for (command, works, lines), (result, got) in zip(
        steps, obey(FILE_TOOL, image, [s[0] for s in steps])
    ):
        failed = result.startswith(('f', 'e', 'd', 'c', 'b', 'a', '9', '8')) and len(result) == 8
        if failed == bool(works) or (works and lines is not None and not same_lines(got, lines)):
            problems.append(
                f'{device} {seed}: {command!r}: {result} {got[:3]}, not {works} {(lines or [])[:3]}'
            )
            break
    if not problems:
        tree = {x.split('\t')[0].lower() for x in obey(DISC_TOOL, image, ['tree'])[0][1] if x}
        want = {on_disc(device, p) for p in model.files if p}
        extra = {x for x in tree - want if not x.rsplit('.', 1)[1].startswith('_')}
        empty = {
            x
            for x in tree
            if x.rsplit('.', 1)[1].startswith('_') and not any(y.startswith(x + '.') for y in tree)
        }
        if want - tree or extra or empty:
            problems.append(
                f'{device} {seed}: on the disc: missing {want - tree}, extra {extra}, empty {empty}'
            )
    image.unlink()
    return problems


def long_names():
    """Files that something else put on the disc. Each has its own name as its contents."""
    image, problems = image_of('host', 'long'), []
    names = [n.strip() for n in LONG_NAMES if not n.endswith('/')]
    source = FOLDER / 'contents.txt'
    for n in names:
        source.write_bytes(n.encode('latin1'))
        if obey(DISC_TOOL, image, [f'put\t$.{n}\t{source}\t0\t0\t3'])[0][0].startswith('-'):
            problems.append(f'disc_tool could not make {n}')
    shown = [x.split('\t')[0] for x in obey(FILE_TOOL, image, ['list\t$\t'])[0][1]]
    loaded = obey(FILE_TOOL, image, [f'load\t$.{n}' for n in shown])
    found = sorted(
        lines[0] if lines else f'{n} failed: {r}' for n, (r, lines) in zip(shown, loaded)
    )
    if found != sorted(names):
        problems.append(f'long names: {shown} have {found}')
    obey(FILE_TOOL, image, [f'delete\t$.{n}' for n in shown])
    left = obey(DISC_TOOL, image, ['tree'])[0][1]
    if left:
        problems.append(f'long names: not deleted: {left}')
    print(
        'names that Panos can\'t use:',
        ', '.join(
            f'{n} is {s}'
            for n, s in zip([x[1][0] if x[1] else '?' for x in loaded], shown)
            if n != s
        ),
    )
    return problems


def main():
    FOLDER.mkdir(parents=True, exist_ok=True)
    cases = [(d, seed) for d in ('adfs', 'host') for seed in range(SESSIONS)]
    with ThreadPoolExecutor(6) as pool:
        problems = [p for found in pool.map(random_session, cases) for p in found]
    problems += long_names()
    print('\n'.join(problems[:12]))
    print(f'{len(cases) * LENGTH} commands in {len(cases)} sessions, {len(problems)} failed')
    sys.exit(bool(problems))


if __name__ == '__main__':
    main()
