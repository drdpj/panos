"""Use a Raspberry Pi's memory card from the small prompt, in QEMU.

usage: keys_card.py KERNEL OUTPUT_FOLDER

The card has a table of partitions, as real ones do, and one FAT partition. On that is a file panos.dat, which is an ADFS
disc. So one card gives two discs. QEMU's keyboard is plugged into a hub here, as on most Pis.
"""

import pathlib
import sys

from typist import Typist

kernel, folder = sys.argv[1], pathlib.Path(sys.argv[2]).resolve()
sys.path.insert(0, str(pathlib.Path(__file__).parent / 'disc'))
import blank

FIRST = 64  # where the partition begins
card = folder / 'card.img'
files = {'other.txt': b'on the card\n', 'panos.dat': blank.adfs(4096), 'last.txt': b'the last\n'}
partition = blank.fat16_with(files)
table = bytearray(FIRST * 512)
table[446:462] = bytes([0x80, 0, 0, 0, 6, 0, 0, 0]) + b''.join(
    n.to_bytes(4, 'little') for n in (FIRST, len(partition) // 512)
)
table[510:512] = b'\x55\xaa'
card.write_bytes(table + partition)

HUB = ['-device', 'usb-hub,port=1', '-device', 'usb-kbd,port=1.2']


def start():
    return Typist(kernel, [f'file={card},format=raw'], options=HUB)


with start() as t:
    t.wait('the prompt', t.last('->'), 20)
    t.type('discs\ncat host:$.other-txt\n')
    t.wait(
        'two discs',
        t.last('-> discs', 'FAT16', 'ADFS', '-> cat host:$.other-txt', 'on the card', '->'),
    )
    t.type('cd adfs:$\nsave new-txt kept\nsave host:$.outside-txt too\n')
    t.type('cat new-txt\n')
    t.wait('a file in the file', t.last('-> cat new-txt', 'kept->'))
    t.type('delete host:$.panos-dat\n')
    t.wait(
        'the disc that is in use', t.last_matches('.*-> delete host:.*', r'File: .*locked.*', '->')
    )
    checks, bad = t.checks, t.bad

# Everything must be on the card, and nothing else changed.
with start() as t:
    t.checks, t.bad = checks, bad
    t.wait('the prompt again', t.last('->'), 20)
    t.type('cat adfs:$.new-txt\n')
    t.wait('it is still there', t.last('-> cat adfs:$.new-txt', 'kept->'))
    t.type('vdu 12\ncat host:$.outside-txt\n')
    t.wait('and the other', t.last('-> cat host:$.outside-txt', 'too->'))
    t.type('vdu 12\ncat host:$.last-txt\n')
    t.wait('a file after it', t.last('-> cat host:$.last-txt', 'the last', '->'))
    t.report()
