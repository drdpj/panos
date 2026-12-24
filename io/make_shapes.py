"""Write io/io_shapes.h: the shapes of the BBC Micro's characters.

usage: make_shapes.py MOS_ROM VDUTTX

The first is the ROM of MOS 1.20, whose first 768 bytes are the shapes for MODEs 0 to 6. The second is s/vdu/vduttx from
the source of the RISC OS kernel, https://gitlab.riscosopen.org/RiscOS/Sources/Kernel, for MODE 7. It is Copyright 1996
Acorn Computers Ltd, under the Apache License 2.0. RISC OS changed : and M, so they are put back as the SAA5050 has them.
"""

import pathlib
import re
import sys

# The two characters that RISC OS has in another shape.
CHANGES = {
    ':': [0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00],
    'M': [0x00, 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11, 0x00, 0x00],
}

rom = pathlib.Path(sys.argv[1]).read_bytes()
text = pathlib.Path(sys.argv[2]).read_text(encoding='latin1')
found = re.findall(r'(?m)^\s+=\s+((?:&\w\w,?\s*){10})', text[text.index('\nTTXHardFont') :])
# RISC OS has these one dot further to the left.
teletext = [[int(byte, 16) >> 1 for byte in re.findall(r'&(\w\w)', line)] for line in found]
for character, shape in CHANGES.items():
    teletext[ord(character) - 32] = shape
assert len(teletext) == 96, len(teletext)


def table(name, comment, rows, width):
    lines = [f'/* {comment} */', f'static const uint8_t {name}[{len(rows)}][{width}] = {{']
    return [
        *lines,
        *('    {' + ', '.join(f'0x{b:02X}' for b in row) + '},' for row in rows),
        '};',
        '',
    ]


lines = [
    "/* The BBC Micro's own characters, written by make_shapes.py. The first are from MOS 1.20, Copyright Acorn",
    '   Computers Ltd. Those for MODE 7 are from RISC OS, Copyright 1996 Acorn Computers Ltd, under the Apache License',
    '   2.0 (licences/Apache-2.0.txt), with : and M changed back to be as in the SAA5050. */',
    '#include <stdint.h>',
    '',
]
lines += table('ordinary_shapes', 'Characters 32 to 127, from the top. The highest bit is on the left', [rom[i : i + 8] for i in range(0, 768, 8)], 8)  # fmt: skip
lines += table('teletext_shapes', 'The same for MODE 7. Bit 5 is on the left', teletext, 10)  # fmt: skip
pathlib.Path(__file__).with_name('io_shapes.h').write_text('\n'.join(lines), encoding='utf8')
