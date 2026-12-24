"""Load Acorn's own programs with Acorn's Loader, in Beebium, and with ours, and compare all the memory they use.

usage: real_programs.py PanData OUTPUT_FOLDER FILE_OR_FOLDER...

It finds the relocatable images (-rif) in the folders. They are Acorn's, so they aren't kept here. Panos's own list of
modules is used, so this shows that every name a program wants is found. No program is run. build.sh must have been run
first, as this uses the objects that it makes in OUTPUT_FOLDER/host. Needs what the recorders do, and gcc.
"""

import json
import pathlib
import struct
import subprocess
import sys
import time

HERE = pathlib.Path(__file__).resolve().parent
TOP = HERE.parent.parent
sys.path.insert(0, str(HERE.parent))
MAGIC = bytes.fromhex('80143322')
PARTS = 9
MEMORY = 0x100000
MODULES, MODULES_END, HEAP, HEAP_TOP = 0xA000, 0xF000, 0x80000, 0xF8000  # real_programs.c has these
NAME, STORE, HEAP_END, ENDED = 0x60000, 0x60010, 0x60020, 0x60100
HEAP_END_VALUE, STACK, NIL = 0x12345, 0x70000, 0x80000000
DECLARE = 0x35D9
REPLACED = {  # address: its name here, and how many bytes of arguments it takes away
    0x4D4C: ('information', 16),
    0x4CA1: ('load', 16),
    0x5110: ('file address', 16),
    0xB9D3: ('run', 28),
    0xBBE1: ('condition', 20),
    0xD7E9: ('set event', 8),
}
KEEP_STACK, CODE_ADDRESS = 0x4539, 0x39AD
STOPS = {0x145: 'range error', 0x18F2D: 'range error', 0x18F26: 'stop', KEEP_STACK: 'keep stack', CODE_ADDRESS: 'code address'}  # fmt: skip
STOPS |= {a: name for a, (name, _) in REPLACED.items()}


def find_images(places):
    """Each different image once, the largest first."""
    found = {}
    for place in map(pathlib.Path, places):
        for p in sorted([place] if place.is_file() else place.rglob('*')):
            if p.is_file() and (content := p.read_bytes())[:4] == MAGIC:
                found.setdefault(content, str(p))
    return [found[c] for c in sorted(found, key=len, reverse=True)]


class Loading:
    """Acorn's Loader, with a file that Python has."""

    def __init__(s, p):
        import error_original
        from acorn import BASE

        s.p, s.base, s.g = p, BASE, error_original.ErrorRig(p, 0, 1)
        for a, (_, size) in REPLACED.items():
            p.bus.write(BASE + a, bytes((0xA2, 0x32, size)))
        error_original.start_modules(p)
        p.call(19, 0x4776)
        s.g.put_words(s.g.sb + 52, 0xFFFFF0)  # the stack pointer that Store sees
        s.variables = p.r.mods[18]['sb'] + BASE
        (s.modules,) = s.g.words(s.variables + 12, 1)
        p.hooks |= {
            'information': s.information,
            'load': s.load,
            'file address': lambda _: s.g.leave(0xF0F0FE03),
            'run': s.run,
            'condition': s.condition,
            'set event': lambda _: s.g.leave(0),
            'keep stack': s.keep_stack,
            'code address': s.code_address,
        }

    def information(s, _):
        s.g.put_words(s.g.arguments(1)[0] + 8, len(s.content))
        s.g.leave(1)

    def load(s, _):
        s.p.bus.write(s.g.arguments(4)[3], s.content)
        s.g.leave(0)

    def run(s, _):
        (s.entry,) = s.g.arguments(1)
        s.g.leave(0)

    def condition(s, _):
        s.told += 1
        s.g.leave(0)

    def keep_stack(s, p):
        s.g.put_words(s.g.words(s.variables + 16, 1)[0] + 48, STACK)
        p.c.cpu.update(PC=p.regs['PC'] + 4)

    def code_address(s, p):
        """loader_find.c says what is wrong with this instruction. Python does it as it should be."""
        g = p.regs
        p.c.cpu.update(R0=g['R0'] + s.g.words(g['R6'] + 8, 1)[0], PC=g['PC'] + 3)

    def memory(s):
        return bytes(s.p.bus.read(0, MEMORY))

    def declare(s, on):
        """Store declares a variable when it starts. This does it afterwards, with an address that the C can have."""
        s.p.bus.write(s.base + DECLARE, s.p.image[DECLARE : DECLARE + 2] if on else b'\x32\x14')

    def program(s, content):
        """Returns the memory before and after, and what the C needs to know."""
        s.content, s.entry, s.told = content, 0, 0
        write, call = s.p.bus.write, s.p.call
        s.g.put_words(s.variables + 16, NIL, NIL)
        write(HEAP, bytes(HEAP_TOP - HEAP))
        write(MODULES, bytes(MODULES_END - MODULES))
        for at, text in (NAME, b'image\0'), (STORE, b'Store\0'), (HEAP_END, b'CurrentHeapEnd\0'):
            write(at, text)
        before = s.memory()
        s.declare(False)
        call(11, 0x27FC, MODULES, MODULES_END, HEAP, HEAP_TOP)
        s.declare(True)
        call(19, DECLARE, STORE, 5, HEAP_END, 14, HEAP_END_VALUE)
        call(4, 0xB3F)
        call(19, 0x45C2)
        name = NAME, 6
        how, result = call(19, 0x44F5, ENDED, NIL, *name, 0, 0, *name, *name)
        after = s.memory()
        for at in range(s.modules & ~0xFFF, s.modules + 0x1000, 0x1000):
            write(at - 0x1000, before[at - 0x1000 : at + 0x1000])  # forget what was declared
        return before, after, [how, f'{result:x}', f'{s.entry:x}', s.told]


def one_part(image, folder, files, part):
    from acorn import acorn

    with acorn(image, STOPS) as p:
        p.limit = 20
        loading = Loading(p)
        for i, file in list(enumerate(files))[part::PARTS]:
            before, after, outcome = loading.program(pathlib.Path(file).read_bytes())
            (folder / f'{i}.before').write_bytes(before)
            (folder / f'{i}.after').write_bytes(after)
            (folder / f'{i}.json').write_text(json.dumps([hex(loading.modules), outcome]))


def make_c(output, folder):
    """The C, with two of the procedures that Loader uses replaced by those in real_programs.c."""
    renamed = ['-DHandler_SetEventStatus=real_set_event', '-DFile_StoreFileAddress=real_file_address', '-DLoader_RunFile=Real_RunFile']  # fmt: skip
    replaced = {'loader_run.c': (TOP / 'panos', renamed), 'host.c': (TOP / 'tests', ['-Dmain=tests_main'])}  # fmt: skip
    objects = []
    for name, (where, flags) in replaced.items():
        objects.append(folder / f'{name}.o')
        command = ['gcc', '-O1', *flags, '-c', where / name, '-o', objects[-1]]
        subprocess.run([*map(str, command)], check=True)
    objects += [p for p in (output / 'host').glob('*.c.o') if p.name[:-2] not in replaced]
    program = folder / 'real_programs.exe'
    command = ['gcc', '-Wall', '-Wextra', HERE / 'real_programs.c', *objects, '-o', program]  # fmt: skip
    subprocess.run([*map(str, command)], check=True)
    return program


def main():
    image, output, *places = sys.argv[1:]
    output = pathlib.Path(output)
    folder = output / 'real'
    folder.mkdir(exist_ok=True)
    if places[0] == '--part':
        files = json.loads((folder / 'files.json').read_text())
        return one_part(image, folder, files, int(places[1]))
    started = time.time()
    files = find_images(places)
    (folder / 'files.json').write_text(json.dumps(files))
    parts = [subprocess.Popen([sys.executable, __file__, image, str(output), '--part', str(i)]) for i in range(PARTS)]  # fmt: skip
    if any([p.wait() for p in parts]):
        sys.exit('a part failed')
    program, failed = make_c(output, folder), 0
    for i, file in enumerate(files):
        modules, (how, result, entry, told) = json.loads((folder / f'{i}.json').read_text())
        paths = [str(folder / f'{i}.{when}') for when in ('before', 'after')]
        r = subprocess.run([str(program), *paths, file, modules], capture_output=True, text=True)
        same = how == 'returned' and r.stdout.split() == [result, entry, str(told), '0']
        failed += not same
        path = pathlib.Path(file)
        print(f'{path.name:12} {path.stat().st_size:7} bytes, result {result}, {told} modules told,', 'the same' if same else f'DIFFERENT: {how} {r.stdout}')  # fmt: skip
        for p in paths:
            pathlib.Path(p).unlink()
    print(f'{len(files)} programs, {failed} failed, {time.time() - started:.0f} s')
    return failed > 0 or not files


if __name__ == '__main__':
    sys.exit(main())
