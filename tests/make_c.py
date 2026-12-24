"""Turn the recorded behaviour of the original into C test data.  make_c.py RESULTS.json OUTPUT.h"""

import json, sys

NAMES = 'StringToInteger StringToCardinal IntegerToString CardinalToString BooleanToString StringToBoolean'.split()


def s(b):
    return '"' + ''.join(f'\\{c:03o}' for c in b) + '"'


def main():
    HOW = {'returned': 0, 'range error': 1, 'signal': 2}
    L = []
    for d in json.load(open(sys.argv[1])):
        n, text, count, number, base = d['call']
        sig = d.get('signal', [0, 0])
        t = bytes.fromhex(d.get('text', ''))
        L.append(
            f'{{P_{n}, {s(text.encode("latin1"))}, {len(text)}, {count}u, {number}u, {base}u, {HOW[d["how"]]}, {d.get("result", 0)}u, {d.get("number", 0)}u, {sig[0]}u, {sig[1]}u, {s(t) if t else 0}}},'
        )
    open(sys.argv[2], 'w', newline='\n').write(
        '/* Written by make_c.py from what Acorn\'s own code did */\nenum {\n'
        + ''.join(f'    P_{x}{n},\n' for x in ('', 'X') for n in NAMES)
        + '};\nstatic const struct convert_test convert_calls[] = {\n'
        + '\n'.join(L)
        + '\n};\n'
    )


if __name__ == '__main__':
    main()
