"""Test calls for Convert, shared by every runner. Each: (procedure, text, count, number, base)"""

import random

SI, SC, IS, CS, BS, SB = (
    'StringToInteger StringToCardinal IntegerToString CardinalToString BooleanToString StringToBoolean'.split()
)


def calls():
    v = []
    rnd = random.Random(1986)
    texts = [
        '0',
        '7',
        '+7',
        '-7',
        '',
        '+',
        '-',
        '_',
        '2_101',
        '16_FF',
        '16_ff',
        '-16_8000',
        '36_Zz',
        '37_1',
        '1_0',
        '0_0',
        '2_2',
        '10_16_FF',
        '2__1',
        '2_',
        '_1',
        '2147483647',
        '2147483648',
        '-2147483648',
        '-2147483649',
        '4294967295',
        '4294967296',
        '99999999999',
        '16_FFFFFFFF',
        '16_100000000',
        '-16_80000000',
        '2_' + '1' * 32,
        '2_' + '1' * 33,
        '12a',
        '9A',
        'A',
        ' 1',
        '1 ',
        '1.5',
        '--1',
        '+-1',
        '-+1',
        '007',
        '8_777',
        '1/2',
        '1:2',
        '1@2',
        '1[2',
        '1`2',
        '1{2',
        '\xff',
        '1\xb1',
        '10_10_10_10',
        '36_1Z141Z3',
        '36_1Z141Z4',
    ]
    for t in texts:
        for p in (SI, SC):
            v += [(p, t, len(t) + 1, 0, 0)] + ([(p, t, len(t), 0, 0)] if t else [])
    for t in ('12\x0034', '55'):
        v += [(p, t, 2, 0, 0) for p in (SI, SC)] + [(p, t, 1, 0, 0) for p in (SI, SC)]
    for _ in range(60):
        b = rnd.choice((2, 3, 7, 8, 10, 10, 16, 36))
        t = ''.join(
            rnd.choice('0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ'[:b])
            for _ in range(rnd.randint(1, 8 if b > 9 else 14))
        )
        v += [
            (p, rnd.choice(('', '-', '+')) + (f'{b}_' if b != 10 else '') + t, 40, 0, 0)
            for p in (SI, SC)
        ]
    for n in (0, 1, 9, 10, 35, 36, 255, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFFF):
        for b in (0, 1, 2, 3, 10, 16, 35, 36, 37, 0xFFFFFFFF):
            v += [(p, '', 40, n, b) for p in (IS, CS)]
    for c in range(1, 8):
        v += [(p, '', c, n, b) for p in (IS, CS) for n, b in ((12345, 10), (255, 16))] + [
            (BS, '', c, n, 0) for n in (0, 1, 2)
        ]
    v += [
        (p, '', 40, rnd.getrandbits(32), rnd.randint(2, 36)) for p in (IS, CS) for _ in range(40)
    ] + [(BS, '', 40, n, 0) for n in (0, 1, 256, 0xFFFFFFFF)]
    for t in (
        'True',
        'true',
        'TRUE',
        'tRuE',
        'False',
        'FALSE',
        'false',
        'Tru',
        'Truex',
        'Fals',
        'Falsey',
        '',
        'yes',
        'T',
        '1',
        'True ',
        'True\0x',
        '[rue',
    ):
        v += [(SB, t, len(t) + 1, 0, 0)] + ([(SB, t, len(t), 0, 0)] if t else [])
    seen = {}
    [seen.setdefault(c) for c in v]
    v = list(seen)
    return v + [('X' + c[0], *c[1:]) for c in v]


if __name__ == '__main__':
    print(len(calls()))
