"""Makes small programs in 32016 code, for testing how programs are run. Each is a relocatable image with one module.

They are ours, so the tests need nothing of Acorn's.
"""

import pathlib
import struct
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / 'disc'))
import blank

CONSTANT, OF_MODULE, PURE, READ, WRITE, PROCEDURE = 0, 1, 2, 3, 4, 6
NIL = 0x80000000


def nibbles(numbers, unit):
    numbers = [*numbers, *[0] * (-len(numbers) % unit)]
    return bytes(a | b << 4 for a, b in zip(numbers[::2], numbers[1::2]))


def words(*numbers):
    return struct.pack(f'<{len(numbers)}I', *(n & 0xFFFFFFFF for n in numbers))


def displacement(n):
    """Always of two bytes, so that the length of code doesn't depend on it."""
    return bytes([0x80 | n >> 8 & 0x3F, n & 0xFF])


class Program:
    """Code, texts after it, and links to Panos's procedures. "~" in the code stands for a displacement of two bytes that
    is filled in at the end, from the start of its instruction."""

    def __init__(s):
        s.code, s.fixes, s.labels, s.names, s.links = b'', [], {}, b'', []

    def label(s, name):
        s.labels[name] = len(s.code)

    def add(s, code, target=None, at=None):
        """An instruction. If it has a target, its displacement is the two bytes at "at"."""
        if target is not None:
            s.fixes.append((len(s.code), len(s.code) + at, target))
        s.code += bytes.fromhex(code) if isinstance(code, str) else code

    def push(s, n):
        s.add(b'\xd7\xa5' + (n & 0xFFFFFFFF).to_bytes(4, 'big'))  # MOVD n, TOS

    def push_address(s, name):
        s.add('e7dd8000', name, 2)  # ADDR name, TOS

    def call(s, module, name, *arguments):
        """The first argument is pushed last. A string is a label."""
        for a in reversed(arguments):
            s.push_address(a) if isinstance(a, str) else s.push(a)
        place = []
        for text in (module, name):
            place.append(len(s.names) // 4)
            b = bytes([len(text)]) + text.encode()
            s.names += b + bytes(-len(b) % 4)
        s.links.append(place[1] | place[0] << 16)
        s.add(b'\x22' + displacement(len(s.links) - 1))  # CXP

    def write(s, text):
        name = f'text {len(s.code)}'
        after = f'after {len(s.code)}'
        s.call('IO', 'XBlockWrite', len(text), name)
        s.add('ea8000', after, 1)  # BR
        s.label(name)
        s.code += text.encode()
        s.label(after)

    def end(s, result=0):
        s.add(b'\x17\xa0' + (result & 0xFFFFFFFF).to_bytes(4, 'big'))  # MOVD result, R0
        s.add('9200' + '3218')  # EXIT []; RXP 24

    def image(s):
        code = bytearray(s.code)
        for start, at, target in s.fixes:
            code[at : at + 2] = displacement(s.labels[target] - start)
        padded = lambda b: b + bytes(-len(b) % 16)
        read = bytes(8)  # the module has no handler or description
        links = [*s.links, 1 | s.labels.get('handler', 0) << 16]
        how = [PROCEDURE] * len(s.links) + [OF_MODULE]
        while len(links) < 4:  # the Loader refuses an image with fewer
            links.append(0)
            how.append(CONSTANT)
        sections = padded(bytes(code)) + padded(read + words(*links))
        start = nibbles((READ, READ, PURE, CONSTANT), 8) + nibbles(how, 8)
        header = [0x22331480, 1, 1, len(links), *[0] * 7, len(s.names), len(code), len(read), 0, 64]
        header += [0] * 16
        table = words(0, len(read), 0, 0)
        return words(*header) + start + s.names + table + sections


def begin():
    p = Program()
    p.add('820000')  # ENTER [], 0
    return p


def hello():
    p = begin()
    p.write('Hello from 32016 code\n')
    p.end()
    return p


def result():
    """Ends with an error of its own."""
    p = begin()
    p.end(-5)
    return p


DIVIDE = '5f00' + 'cef301'  # MOVQD 0, R0; QUOD R0, R7


def divide():
    p = begin()
    p.add(DIVIDE)
    p.write('not here\n')
    p.end()
    return p


def handled():
    """Has a handler for errors, which steps over the division."""
    p = begin()
    p.add('e7b5' + '8000' + '00')  # ADDR EXT(n), TOS: put right below
    link = len(p.code) - 3
    p.call('Handler', 'DeclareConditionHandler')
    p.add(DIVIDE)
    p.write('went on after the division\n')
    p.end()
    p.label('handler')  # (request, reason, place, cause)
    p.add('820000')  # ENTER [], 0
    p.add('5f00')  # MOVQD 0, R0
    p.add('1fc10c')  # CMPQD 2, 12(FP)
    p.add('1a800b')  # BNE to the end
    p.add('57c018')  # MOVD 24(FP), R1
    p.add('8f4904')  # ADDQD 3, 4(R1)
    p.add('df00')  # MOVQD 1, R0
    p.add('9200' + '3210')  # EXIT []; RXP 16
    code = bytearray(p.code)
    code[link : link + 2] = displacement(len(p.links))
    p.code = bytes(code)
    return p


def forever():
    p = begin()
    p.write('begins\n')
    p.add('ea00')  # BR *
    return p


def signals():
    """Closes a stream that isn't open."""
    p = begin()
    p.call('IO', 'XCloseStream', 0x20000)
    p.write('not here\n')
    p.end()
    return p


def nested():
    """Runs others. One of them ends with an error."""
    p = begin()
    for name in 'hello', 'divide', 'result':
        text = f'name {name}'
        p.call('Program', 'Run', text, len(name), text, 0)
        p.add('ea8000', f'after {name}', 1)
        p.label(text)
        p.code += name.encode()
        p.label(f'after {name}')
        p.write(f'{name} has ended\n')
    p.end()
    return p


def floats():
    """1 / 3 + 1 / 3 is 2 / 3, in double precision. Then 1 / 0, which is a trap."""
    p = begin()
    p.add('3e03a0' + '00000001')  # MOVDL 1, F0
    p.add('3e83a0' + '00000003')  # MOVDL 3, F2
    p.add('be2010')  # DIVL F2, F0
    p.add('be0000')  # ADDL F0, F0
    p.add('be08a0' + '3fe5555555555555')  # CMPL 2/3, F0
    p.add('1a8000', 'wrong', 1)  # BNE
    p.write('two thirds\n')
    p.label('wrong')
    p.add('3e83a0' + '00000000')
    p.add('be2010')
    p.end()
    return p


PROGRAMS = {
    f.__name__: f for f in (hello, result, divide, handled, forever, signals, nested, floats)
}


def make_disc(path):
    """A disc with all of them. On a disc of this kind, hello-rif is hello.rif."""
    path.write_bytes(
        blank.fat16_with({f'{name}.rif': make().image() for name, make in PROGRAMS.items()})
    )
