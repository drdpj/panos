"""Run Acorn's own Convert (Panos 1.40) in Beebium on every test call, and save what it does.

usage: convert_original.py PanData OUTPUT.json     see acorn.py
"""

import json, struct, sys, time
from acorn import acorn
from names import public14
from convert_calls import calls

TEXT, OUT, LEN = 0x60000, 0x61000, 0x61100
with acorn(sys.argv[1], {0x145: 'range error', 0xB1D4: 'signal'}) as p:
    where = {n: a for a, (m, n) in public14(p.r)[0].items() if m == 'Convert'}
    out = []
    t0 = time.time()
    for name, text, count, number, base in calls():
        kind = name.lstrip('X')
        x = name[0] == 'X'
        reading = kind.startswith('StringTo')
        p.bus.write(TEXT, (text.encode('latin1') + b'\0').ljust(64, b'\xee'))
        p.bus.write(OUT, b'\xee' * 64)
        p.bus.write(LEN, b'\xee' * 4)
        if reading:
            args = ([] if x else [LEN]) + [TEXT, count]
        else:
            args = (
                [OUT, count]
                + ([] if x else [LEN])
                + [number]
                + ([base] if 'Boolean' not in kind else [])
            )
        how, r0 = p.call(36, where[name], *args)
        d = dict(call=[name, text, count, number, base], how=how)
        if how == 'returned':
            d['result'] = r0
        elif how == 'signal':
            d['signal'] = list(
                struct.unpack('<2I', bytes(p.bus.read(p.regs['SP'] + 8, 8)))
            )  # after the return address and MOD
        if not x:
            d['number'] = struct.unpack('<I', bytes(p.bus.read(LEN, 4)))[0]
        if not reading:
            d['text'] = bytes(p.bus.read(OUT, 48)).hex()
        out.append(d)
    json.dump(out, open(sys.argv[2], 'w'))
    print(len(out), 'calls in', round(time.time() - t0, 1), 's')
