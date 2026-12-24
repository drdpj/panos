"""Make Panos 1.40 accept times up to 2099.

usage: year2000.py INPUT OUTPUT

INPUT is the program PanData, or a disc image that holds it in one piece. OUTPUT is a copy with only the changed
bytes different. year2000.s has the new code. Needs panasm on the PATH.
"""

import pathlib
import re
import subprocess
import sys
import tempfile
import zlib

SOURCE = pathlib.Path(__file__).with_name('year2000.s')
HEADER = 5448  # bytes in the program file before its code
LENGTH, CHECK = 123608, 0x51DB549A  # of the original
MAGIC = bytes.fromhex('80143322')  # how it begins
NOP = b'\xa2'


def new_code():
    """[(first address, new bytes)]"""
    text = SOURCE.read_text()
    with tempfile.TemporaryDirectory() as folder:
        out = pathlib.Path(folder) / 'code'
        command = ['panasm', 'asm', str(SOURCE), '-o', str(out), '--no-inf']
        subprocess.run(command, check=True, capture_output=True)
        code = out.read_bytes()
    parts = [[int(x, 16) for x in m] for m in re.findall(r'; REPLACES (\w+) (\w+)', text)]
    base = parts[0][0]
    ends = [first for first, _ in parts[1:]] + [base + len(code)]
    result = []
    for (first, end), following in zip(parts, ends):
        new = code[first - base : following - base].rstrip(b'\0')
        assert len(new) <= end - first, f'{first:05X} is {len(new)} bytes: too long'
        result.append((first, new.ljust(end - first, NOP)))
    return result


def patch_program(program):
    if len(program) != LENGTH or zlib.crc32(program) != CHECK:
        sys.exit('This is not the program from Panos 1.40')
    new = bytearray(program)
    for first, code in new_code():
        new[HEADER + first : HEADER + first + len(code)] = code
    return bytes(new)


def find_programs(data):
    """Every place in a file where the whole program is."""
    places = []
    at = -1
    while (at := data.find(MAGIC, at + 1)) >= 0:
        if zlib.crc32(data[at : at + LENGTH]) == CHECK:
            places.append(at)
    return places


def main():
    source, output = map(pathlib.Path, sys.argv[1:])
    if output.exists():
        sys.exit(f'{output} already exists')
    data = source.read_bytes()
    places = find_programs(data)
    if not places:
        sys.exit('Panos 1.40 is not in this file, or is not in one piece')
    for at in places:
        data = data[:at] + patch_program(data[at : at + LENGTH]) + data[at + LENGTH :]
    output.write_bytes(data)
    print(f'patched {len(places)} copy or copies of Panos 1.40, at {places}')


if __name__ == '__main__':
    main()
