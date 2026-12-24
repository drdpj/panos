"""Write random bytes to the VDU drivers in io/, and check that the screens are what a BBC Micro's would be.

usage: screen_test.py SCREEN_TOOL OUTPUT_FOLDER

SCREEN_TOOL is screen_tool.c with io/*.c. The right answers, in sums.txt, are from tests/real/screen_both.py.
"""

import pathlib
import sys
import zlib

from batches import make_batches, run_tool


def main():
    tool, folder = map(pathlib.Path, sys.argv[1:])
    folder.mkdir(parents=True, exist_ok=True)
    sums = pathlib.Path(__file__).with_name('sums.txt').read_text().split()
    results = run_tool(tool, folder, make_batches(1, len(sums), None))
    bad = [
        i
        for i, (result, right) in enumerate(zip(results, sums, strict=True))
        if right not in ('skipped', f'{zlib.crc32(b"".join(result)):08x}')
    ]
    for i in bad:
        print(f'FAILED: batch {i}, in MODE {results[i][0][0]}')
    print(f'{len(sums)} screens, {len(bad)} failed')
    return len(bad) > 0


if __name__ == '__main__':
    sys.exit(main())
