"""Run Acorn's own console driver (Panos 1.40, module 47) in Beebium with scripted keys, and save every byte it writes.

usage: console_original.py PanData OUTPUT.h     see acorn.py. Needs panasm on the PATH
The BBC side is still waiting at Pandora's prompt, so its one call to OS_BYTE (3, for the output) is answered here.
Two procedures are replaced: 14AA7, which waits for a key, and 14B10, which writes a byte to the Tube.
A session is a tab string, keys, and operations: G take a character, g look at one, R and r the same but raw, P put a byte.
"""

import pathlib, random, struct, subprocess, sys, tempfile, time
from acorn import BASE, acorn
from make_c import s as c_string

KEYS, OUT, KEY_AT, OUT_AT, TABS = 0x60000, 0x62000, 0x5000, 0x5004, 0x61000
ESC, EOF = 0xF0303E17, 0xF0303E09
GET, PUT = 0x14AA7, 0x14B10
STUBS = f"""        .org H'5100
get:    MOVD @H'{KEY_AT:X}, R1
        MOVD 0(R1), R0
        ADDQD 4, R1
        MOVD R1, @H'{KEY_AT:X}
        RXP 0
put:    MOVD @H'{OUT_AT:X}, R1
        MOVB 8(SP), 0(R1)
        ADDQD 1, R1
        MOVD R1, @H'{OUT_AT:X}
        RXP 4
"""


def sessions():
    T8 = ('*' + ' ' * 7) * 10
    T0 = ''
    odd = '   *  *     *'
    v = []

    def k(t):
        return [ord(c) for c in t]

    for t in (T8, T0, odd):
        for text in (
            'hello\r',
            '\r',
            'ab\x7f\x7f\x7f\x7fc\r',
            'abc\x15xyz\r',
            '\x15\r',
            'a\tb\r',
            'a\tb\x7f\x7f\x7fz\r',
            '\t\t\x7f\x7fq\r',
            '\t\x15\t\r',
            'ab\x04',
            '\x04',
            'ab\n',
            '\x01\x02\x07\x0c\x1f\x1b\x00ok\r',
            'caf\xe9\x80\xff\r',
            'one\rtwo\r',
            'abcdefgh\ti\x7f\x7f\x7f\r',
        ):
            v.append((t, k(text) + [ESC], 'G' * (len(text) + 3)))
            v.append((t, k(text) + [ESC], 'P>P G' + 'gG' * 3 + 'R'))
        v += [
            (t, k('abc') + [ESC] + k('x\r') + [ESC], 'GGGG'),
            (t, [ESC, ESC] + k('q'), 'RGrrRR'),
            (t, k('xyz\r'), 'rrRRgG'),
            (t, k('xy') + [0x80000123] + k('z\r'), 'rRRRRR'),
            (t, k('ab\rc'), 'GRR'),
            (t, [0x80000123] + k('a\r'), 'GGG'),
        ]
        v.append((t, k('x' * 254 + 'yz\t\x7fw\r') + [ESC], 'G' * 258))
        v.append((t, k('x' * 255 + '\x04') + [ESC], 'G' * 257))
        v.append((t, k('\t' * 40 + '\x15') + [ESC], 'G'))
        v.append((t, [ESC], ''.join('P' + chr(c) for c in range(256)) + 'G'))
        v.append((t, [ESC], 'PaP\tPbP\rP\tP\nPcP\x0cPdP\tG'))
    rnd = random.Random(47)
    for _ in range(120):
        t = rnd.choice((T8, odd, ''.join(rnd.choice('  *') for _ in range(rnd.randint(1, 60)))))
        keys = k(
            ''.join(
                rnd.choice('abcXYZ  \t\t\x7f\x7f\x7f\r\x15\x07\x04')
                for _ in range(rnd.randint(5, 60))
            )
        )
        v.append(
            (
                t,
                keys + [ESC] * 30,
                ''.join(
                    rnd.choice(('G', 'G', 'G', 'g', 'R', 'r', 'P' + rnd.choice('a\t\n\r\x0c\x7f')))
                    for _ in range(rnd.randint(3, 25))
                ),
            )
        )
    return v


def assemble():
    """The code of the two replacements."""
    with tempfile.TemporaryDirectory() as d:
        a = pathlib.Path(d) / 's.s'
        a.write_text(STUBS)
        subprocess.run(
            ['panasm', 'asm', str(a), '-o', str(a.with_suffix('.bin')), '--no-inf'],
            check=True,
            capture_output=True,
        )
        code = a.with_suffix('.bin').read_bytes()
    n = code.index(bytes.fromhex('3200')) + 2
    return code[:n], code[n:]


def main():
    get, put = assemble()
    L = []
    t0 = time.time()
    stream = [0]
    used3 = []

    def osbyte(p):
        g = p.regs
        assert g['R0'] == 6 and g['R1'] == 3, g
        old, stream[0] = stream[0], g['R2']
        used3.append(g['R2'])
        p.c.cpu.update(R2=old, PC=g['PC'] + 2, PSR=g['PSR'] & ~0x20)  # F clear: no error

    with acorn(sys.argv[1], {0x14B78: 'osbyte', 0x14C44: 'osbyte'}) as p:
        p.hooks['osbyte'] = osbyte
        p.bus.write(BASE + GET, get)
        p.bus.write(BASE + PUT, put)
        sb = p.r.mods[46]['sb'] + BASE
        p.call(6, 0xBBB)  # its start, which fills in the hex digits
        for tabs, keys, ops in sessions():
            stream[0] = 0
            used3.clear()
            p.bus.write(sb + 12, bytes(8))
            p.call(47, 0x14A7A)
            p.call(47, 0x14F8A)  # as at the start
            p.bus.write(TABS, tabs.encode() + b'\0')
            assert p.call(23, 0x6F14, TABS, len(tabs) + 1)[1] == 0
            p.bus.write(KEYS, struct.pack(f'<{len(keys) + 40}I', *keys, *[ESC] * 40))
            p.bus.write(OUT, bytes(16))
            p.bus.write(KEY_AT, struct.pack('<2I', KEYS, OUT))
            res = []
            i = 0
            while i < len(ops):
                o = ops[i]
                i += 1
                if o == 'P':
                    r = p.call(47, 0x14CB6, ord(ops[i]))
                    i += 1
                else:
                    r = p.call(47, 0x14C62 if o in 'Gg' else 0x14D5E, int(o in 'GR'))
                assert r[0] == 'returned', r
                res.append(r[1])
            used, end = struct.unpack('<2I', bytes(p.bus.read(KEY_AT, 8)))
            wrote = bytes(p.bus.read(OUT, end - OUT)) if end > OUT else b''
            length, at, _, raw, column = struct.unpack('<5I', bytes(p.bus.read(sb + 12, 20)))
            i32 = lambda x: ','.join(f'0x{y:x}u' for y in x)
            L.append(
                f'{{{c_string(tabs.encode())}, {len(tabs) + 1}, (const uint32_t[]){{{i32(keys)}}}, {len(keys)}, {c_string(ops.encode("latin1"))}, {len(ops)}, (const uint32_t[]){{{i32(res)}}}, {(used - KEYS) // 4}, {c_string(wrote)}, {len(wrote)}, {stream[0]}, {len(used3)}, {column}}},'
            )
    open(sys.argv[2], 'w', newline='\n').write(
        "/* Written by console_original.py from what Acorn's own code did */\nstatic const struct session sessions[] = {\n"
        + '\n'.join(L)
        + '\n};\n'
    )
    print(len(L), 'sessions in', round(time.time() - t0, 1), 's')


if __name__ == '__main__':
    main()
