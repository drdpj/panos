"""Compiles C files, several at once, for build.sh.   usage: compile.py FOLDER FLAGS FILES...

FLAGS is one argument. A file isn't compiled again unless it, a header that it uses, the flags or this script has
changed. CC says which compiler, if it isn't gcc. The compiler lists the headers in a file beside the object, and the flags are kept in another.
"""

import concurrent.futures
import os
import pathlib
import subprocess
import sys

AT_ONCE = 5
# tests/stand_ins.c has procedures with these names. This gives the real ones others: Real_, and the part after the
# module's name, or what is here.
RENAMED = {
    'panos/file.c': ('File_GetFileInformation', 'File_LoadFile'),
    'panos/file_name.c': ('File_CheckName',),
    'panos/command_file.c': ('Command_ObeyFile',),
    'panos/handler.c': ('Handler_SystemSignal',),
    'panos/loader_run.c': ('Loader_RunFile',),
    'panos/loader.c': ('Loader_ForEachModule', 'Loader_PushEnvironment', 'Loader_PopEnvironment'),
}
OTHER_NAMES = {'Loader_PushEnvironment': 'PushLoader', 'Loader_PopEnvironment': 'PopLoader'}


def renaming(source):
    names = RENAMED.get('/'.join(source.parts[-2:]), ())
    return [f'-D{n}=Real_{OTHER_NAMES.get(n) or n.partition("_")[2]}' for n in names]


def is_current(command, thing):
    """Is an object newer than all that it was made from, with the same command?"""
    uses, made_by = pathlib.Path(f'{thing}.d'), pathlib.Path(f'{thing}.command')
    if not (thing.exists() and uses.exists() and made_by.exists()):
        return False
    if made_by.read_text() != ' '.join(command):
        return False
    files = uses.read_text().replace('\\\n', ' ').partition(': ')[2].split()
    made = thing.stat().st_mtime
    try:
        return all(pathlib.Path(f).stat().st_mtime < made for f in [*files, __file__])
    except OSError:  # a header has gone
        return False


def compile_one(folder, flags, source, compiler=None):
    """Returns whether it worked. The compiler writes its own messages."""
    thing = folder / f'{source.name}.o'
    command = [
        compiler or os.environ.get('CC', 'gcc'),
        *flags,
        *renaming(source),
        '-MMD',
        '-MF',
        f'{thing}.d',
        '-c',
        str(source),
    ]
    command += ['-o', str(thing)]
    if is_current(command, thing):
        return True
    if subprocess.run(command).returncode:
        return False
    pathlib.Path(f'{thing}.command').write_text(' '.join(command))
    return True


def main():
    folder, flags = pathlib.Path(sys.argv[1]), sys.argv[2].split()
    folder.mkdir(parents=True, exist_ok=True)
    sources = [pathlib.Path(a) for a in sys.argv[3:]]
    with concurrent.futures.ThreadPoolExecutor(AT_ONCE) as pool:
        worked = list(pool.map(lambda s: compile_one(folder, flags, s), sources))
    sys.exit(not all(worked))


if __name__ == '__main__':
    main()
