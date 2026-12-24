"""Random instructions for testing the interpreter, and what the processor's state is before each one.

A case is a seed, a kind of state, and the bytes of an instruction. State makes everything else from the seed, in the
same way as tests/cpu_state.c does. The instruction is made to fit: its operands are all in one small window of memory.
"""

import random
import struct

WINDOW, WINDOW_SIZE = 0x6000, 0x400
CODE, MODULE, LINKS, DATA_END, POINTERS = (
    0x200,
    0x280,
    0x2A0,
    0x1C0,
    0x1C0,
)  # from the start of the window
INTEGERS, SINGLES, DOUBLES, STRINGS, RETURNS = range(5)
MASK = 0xFFFFFFFF
INTERESTING = (0, 1, MASK, 0x7FFFFFFF, 0x80000000, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF, 0x12345678, 0x99999999, 100, 0xFFFFFF9C, 0x80808080)  # fmt: skip


class State:
    """The registers and the window before an instruction."""

    def __init__(s, seed, kind):
        s.kind, s.random = kind, (seed * 0x9E3779B1 + 0x1234567) & MASK
        s.words = [s.word() for _ in range(WINDOW_SIZE // 4)]
        for i in range(16):
            s.put(POINTERS + 4 * i, WINDOW + 0x40 + s.below(32) * 8)
        s.put(MODULE, WINDOW + 0x100)
        s.put(MODULE + 4, WINDOW + LINKS)
        s.put(MODULE + 8, WINDOW + CODE)
        for i in range(8):
            pointer = WINDOW + 0x40 + s.below(32) * 8
            s.put(LINKS + 4 * i, pointer if i < 4 else (WINDOW + MODULE) | s.below(0x10000) << 16)
        s.r = [s.integer() for _ in range(5)]
        s.r += [(s.below(8) - 4) & MASK] + [s.pointer(), s.pointer()]
        s.sp, s.fp, s.sb = s.pointer(), s.pointer(), s.pointer()
        s.f = [s.word() for _ in range(8)]
        s.psr = 0x300 | s.next() & 0xE5
        s.fsr = s.below(4) << 7 if s.below(4) == 0 else 0
        if kind == STRINGS:
            s.r[0] = s.below(12)
            s.r[1], s.r[2] = s.pointer() & ~3, s.pointer() & ~3
            s.r[3] = WINDOW + 0x300
            s.r[4] = s.words[0x100 // 4 + s.below(16)]
            if s.below(2):  # the two strings begin the same
                at, to = s.r[1] - WINDOW, s.r[2] - WINDOW
                for i in range(1 + s.below(8)):
                    s.put(to + 4 * i, s.words[at // 4 + i])
        if kind == RETURNS:
            s.sp &= ~3
            s.put(s.sp - WINDOW + 4, WINDOW + MODULE)

    def next(s):
        x = s.random
        x ^= x << 13 & MASK
        x ^= x >> 17
        x ^= x << 5 & MASK
        s.random = x
        return x

    def below(s, n):
        return (s.next() >> 8) % n

    def put(s, at, value):
        s.words[at // 4] = value

    def pointer(s):
        at = WINDOW + 0xC0 + s.below(64)
        return at & ~7 if s.kind in (SINGLES, DOUBLES) else at

    def integer(s):
        choice = s.below(4)
        if choice == 0:
            return (s.below(17) - 8) & MASK
        if choice == 1:
            return INTERESTING[s.below(16)]
        return s.next()

    def float_top(s, fraction_bits, bias):
        """The highest 32 bits of a floating point number. Most are near 1, and a few are strange."""
        choice, sign = s.below(32), s.below(2) << 31
        fraction = s.next() & (1 << fraction_bits) - 1
        if s.below(3) == 0:
            fraction &= (1 << fraction_bits) - (1 << fraction_bits - 3)
        if choice == 0:
            return sign
        if choice == 1:
            return sign | fraction
        if choice == 2:
            return sign | (2 * bias + 1) << fraction_bits | (fraction if s.below(2) else 0)
        if choice < 6:
            return sign | (1 + s.below(2 * bias)) << fraction_bits | fraction
        if choice < 12:
            return sign | (bias + s.below(34)) << fraction_bits | fraction
        return sign | (bias + s.below(6) - 2) << fraction_bits | fraction

    def word(s):
        """A word for memory, or for a floating point register. Doubles are in pairs, with the low half first."""
        if s.kind == SINGLES:
            return s.float_top(23, 127)
        if s.kind == DOUBLES:
            s.half = not getattr(s, 'half', False)
            if s.half:
                return s.next() if s.below(2) else 0
            return s.float_top(20, 1023)
        return s.integer()

    def window(s, code):
        memory = bytearray(struct.pack(f'<{len(s.words)}I', *s.words))
        memory[CODE : CODE + len(code)] = code
        return memory


SIZES = {'B': (0, 1), 'W': (1, 2), 'D': (3, 4)}


def displacement(value, rng):
    longer = rng.random() < 0.1
    if -64 <= value < 64 and not longer:
        return bytes([value & 0x7F])
    if -8192 <= value < 8192 and not (longer and rng.random() < 0.5):
        return bytes([0x80 | value >> 8 & 0x3F, value & 0xFF])
    return ((value & 0x3FFFFFFF) | 0xC0000000).to_bytes(4, 'big')


class Maker:
    """Makes one instruction for a state."""

    def __init__(s, state, rng):
        s.state, s.rng, s.aligned = state, rng, state.kind in (SINGLES, DOUBLES)
        s.bases = {8 + 6: state.r[6], 8 + 7: state.r[7], 24: state.fp, 25: state.sp, 26: state.sb}
        s.bases[27] = WINDOW + CODE

    def target(s):
        at = s.rng.randrange(0x20, 0x190)
        return WINDOW + (at & ~7 if s.aligned else at)

    def beyond(s, target):
        """A mode that isn't indexed, for an address: the mode and its displacements."""
        mode = s.rng.choice([14, 15, 24, 25, 26, 27, 21, 16, 17, 18, 22])
        if mode == 21:
            return mode, displacement(target, s.rng)
        if mode == 22:
            i = s.rng.randrange(4)
            pointer = s.state.words[LINKS // 4 + i]
            return mode, displacement(i, s.rng) + displacement(target - pointer, s.rng)
        if mode in (16, 17, 18):
            at = POINTERS + 4 * s.rng.randrange(16)
            base = s.bases[mode + 8]
            pointer = s.state.words[at // 4]
            return mode, displacement(WINDOW + at - base, s.rng) + displacement(target - pointer, s.rng)  # fmt: skip
        return mode, displacement(target - s.bases[mode], s.rng)

    def memory(s, target=None):
        """An operand in memory: the mode, the index byte and the rest."""
        target = target or s.target()
        if s.rng.random() < 0.25:
            scale = s.rng.randrange(4)
            index = s.state.r[5] - (1 << 32 if s.state.r[5] >> 31 else 0)
            if s.rng.random() < 0.2:
                return 28 + scale, bytes([s.rng.choice((6, 7)) << 3 | 5]), b''
            mode, rest = s.beyond(target - (index << scale))
            return 28 + scale, bytes([mode << 3 | 5]), rest
        mode, rest = s.beyond(target)
        return mode, b'', rest

    def operand(s, use, size, floating=False):
        """use: r read, w write, c change, a address, m memory only (for bits)."""
        choice = s.rng.random()
        if use == 'a':
            return (s.rng.choice((6, 7, 23)), b'', b'') if choice < 0.2 else s.memory()
        if use != 'm' and choice < 0.45:
            number = s.rng.randrange(8 if floating else 5)
            return number & ~1 if floating and size == 8 and choice < 0.44 else number, b'', b''
        if use != 'm' and choice < 0.55:
            if use == 'r':
                s.bases[25] += size  # it is popped before the next operand is found
            return 23, b'', b''
        if use == 'r' and choice < 0.7:
            return 20, b'', s.constant(size, floating)
        return s.memory()

    def constant(s, size, floating):
        words = s.state.words
        at = s.rng.randrange(0, 40) * 2
        if size == 8:
            return words[at + 1].to_bytes(4, 'big') + words[at].to_bytes(4, 'big')
        return (words[at] & (1 << 8 * size) - 1).to_bytes(size, 'big')

    def two(s, code, length, first, second, after=b''):
        """The code of an instruction with two operands, which are put in its highest ten bits."""
        code |= first[0] << 8 * length - 5 | second[0] << 8 * length - 10
        return code.to_bytes(length, 'little') + first[1] + second[1] + first[2] + second[2] + after

    def one(s, code, operand, after=b''):
        code |= operand[0] << 11
        return code.to_bytes(2, 'little') + operand[1] + operand[2] + after


# ---- The instructions: each function returns the bytes of one ----


def pick_size(rng):
    return SIZES[rng.choice('BWD')]


def format_4(m):
    i, size = pick_size(m.rng)
    operation = m.rng.choice((0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 14))
    use = 'w' if operation in (5, 9) else 'r' if operation == 1 else 'c'
    first = m.operand('a' if operation == 9 else 'r', size)
    return m.two(operation << 2 | i, 2, first, m.operand(use, size))


def format_2(m):
    i, size = pick_size(m.rng)
    operation = m.rng.choice((0, 1, 2, 3, 4, 5, 6))
    use = 'crwwcwr'[operation]
    number = m.rng.randrange(16)
    if operation in (2, 6):
        number = m.rng.choice((0, 8, 9, 10, 15))
    after = displacement(m.rng.randrange(-200, 200), m.rng) if operation == 4 else b''
    return m.one(number << 7 | operation << 4 | 3 << 2 | i, m.operand(use, size), after)


def format_3(m):
    operation = m.rng.choice((0, 2, 4, 6, 10, 12, 14))
    i, size = pick_size(m.rng)
    if operation in (2, 6):
        i, size = SIZES['B']
    if operation in (0, 4, 12):
        i = 3
        where = m.memory(WINDOW + LINKS + 4 * m.rng.randrange(4, 8)) if operation == 0 else m.operand('a', 4)  # fmt: skip
        while (
            operation == 0 and where[0] >= 28 and where[1][0] >> 3 < 8
        ):  # a register isn't where the links are
            where = m.memory(WINDOW + LINKS + 4 * m.rng.randrange(4, 8))
        return m.one(operation << 7 | 0x7C | i, where)
    return m.one(operation << 7 | 0x7C | i, m.operand('r', size))


def branch(m):
    return bytes([m.rng.randrange(16) << 4 | 0xA]) + displacement(m.rng.randrange(-3000, 3000), m.rng)  # fmt: skip


def format_1(m):
    choice = m.rng.choice((0, 2, 6, 7, 8, 9, 10, 13, 14, 15))
    code = bytes([choice << 4 | 2])
    if choice == 0:
        return code + displacement(m.rng.randrange(-3000, 3000), m.rng)
    if choice == 2:
        return code + displacement(m.rng.randrange(4, 8), m.rng)
    if choice in (6, 7, 9):
        return code + bytes([m.rng.randrange(256)])
    if choice == 8:
        return code + bytes([m.rng.randrange(256)]) + displacement(m.rng.randrange(0, 60), m.rng)
    return code


def returns(m):
    return bytes([m.rng.choice((0x12, 0x32))]) + displacement(m.rng.randrange(0, 40), m.rng)


def strings(m):
    i, _ = pick_size(m.rng)
    translate = m.rng.random() < 0.25
    code = m.rng.choice((0, 1, 3)) << 2 | (0 if translate else i) | translate << 7
    code |= m.rng.randrange(2) << 8 | m.rng.choice((0, 1, 3)) << 9
    return bytes([0x0E]) + code.to_bytes(2, 'little')


def small_offset(m, size):
    """An operand that says which bit, when the bit is in memory."""
    if m.rng.random() < 0.3:
        return 5, b'', b''
    return 20, b'', (m.rng.randrange(-120, 120) & (1 << 8 * size) - 1).to_bytes(size, 'big')


def bits(m):
    i, size = pick_size(m.rng)
    in_memory = m.rng.random() < 0.6
    offset = small_offset(m, size) if in_memory else m.operand('r', size)
    base = m.operand('m', size) if in_memory else (m.rng.randrange(5), b'', b'')
    if in_memory and m.rng.random() < 0.1:
        base = 23, b'', b''
    operation = m.rng.choice((2, 3, 6, 7, 14, 0x40 | 13))
    if operation & 0x40:
        return m.two(13 << 2 | i, 2, offset, base)
    return b'\x4e' + m.two(operation << 2 | i, 2, offset, base)


def format_6(m):
    i, size = pick_size(m.rng)
    operation = m.rng.choice((0, 1, 5, 8, 9, 11, 12, 13, 15))
    count = operation in (0, 1, 5)
    first = m.operand('r', 1 if count else size)
    second = m.operand('c' if count or operation in (11, 15) else 'w', size)
    return b'\x4e' + m.two(operation << 2 | i, 2, first, second)


def format_7(m):
    i, size = pick_size(m.rng)
    operation = m.rng.choice((0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 9, 11, 11, 12, 13, 14, 15))
    uses = {0: 'aa', 1: 'aa', 2: 'rm', 3: 'mw'}.get(operation, 'rw' if operation < 8 else 'rc')
    after = b''
    if operation in (4, 5):
        i, first, second = 0, 1, 2
    elif operation in (6, 7):
        i = min(i, 1)
        first, second = i + 1, 4
    else:
        first = second = size
    if operation in (0, 1):
        after = displacement(m.rng.randrange(16 // size) * size, m.rng)
    if operation in (2, 3):
        offset = m.rng.randrange(8)
        after = bytes([offset << 5 | m.rng.randrange(25)])
    operands = [m.operand(uses[0], first), m.operand(uses[1], second)]
    if operation in (2, 3) and m.rng.random() < 0.4:
        operands[operation == 2] = (m.rng.randrange(5), b'', b'')
    return b'\xce' + m.two(operation << 2 | i, 2, *operands, after)


def format_8(m):
    i, size = pick_size(m.rng)
    operation = m.rng.randrange(6)
    register, after = m.rng.randrange(5), b''
    if operation in (0, 2):
        after = displacement(1 + m.rng.randrange(25), m.rng)
        register = 5
        base, other = m.operand('m', size), m.operand('w' if operation == 0 else 'r', size)
        if m.rng.random() < 0.4:
            base = m.rng.randrange(5), b'', b''
            register = m.rng.randrange(6)
        operands = (base, other) if operation == 0 else (other, base)
    elif operation == 1:
        i, operands = 3, (m.operand('a', 4), m.operand('w', 4))
    elif operation == 3:
        operands = m.operand('a', size), m.operand('r', size)
    elif operation == 4:
        operands = m.operand('r', size), m.operand('r', size)
    else:
        register, place = 0, m.operand('c', 1)
        if m.rng.random() < 0.5:
            place = 5, b'', b''
        operands = m.operand('r', size), place
    code = 0x2E | (operation & 3) << 6 | i << 8 | (operation >> 2) << 10 | register << 11
    return m.two(code, 3, *operands, after)


def format_11(m):
    single = m.state.kind == SINGLES
    size = 4 if single else 8
    operation = m.rng.choice((0, 0, 1, 2, 4, 4, 5, 8, 8, 12, 12, 13))
    use = 'w' if operation in (1, 5, 13) else 'r' if operation == 2 else 'c'
    return b'\xbe' + m.two(operation << 2 | single, 2, m.operand('r', size, True), m.operand(use, size, True))  # fmt: skip


def format_9(m):
    single = m.state.kind == SINGLES
    i, size = pick_size(m.rng)
    operation = m.rng.choice((0, 0, 1, 2, 4, 5, 6, 7))
    length = 4 if single else 8
    if operation == 0:
        operands = m.operand('r', size), m.operand('w', length, True)
    elif operation == 1:
        i, single = 3, 1
        operands = m.operand('r', 4), (0, b'', b'')
    elif operation == 6:
        i, single = 3, 1
        operands = (0, b'', b''), m.operand('w', 4)
    elif operation == 2:  # MOVLF, or MOVFL
        operation, i = (3, 3) if single else (2, 2)
        operands = m.operand('r', length, True), m.operand('w', 12 - length, True)
        single = not single
    else:
        operands = m.operand('r', length, True), m.operand('w', size)
    return b'\x3e' + m.two(operation << 3 | single << 2 | i, 2, *operands)


TRAPS = '''42 00/52/0E 0B 00/7D A3 01 00/7D A1 01 00/ED 06/EF A6 01 00 00 00/2C 07/1E 03 00/1E 8B 04/AE 8F 01/AE CF 01/FE 00 00/7E 00 00/9E 00 00/DE 00 00/5E 00 00/
7F 04/7C 04/0E 10 00/4E 10 00/4E 28 00/CE 28 00/BE 0C 00/BE 24 00/BE 18 00/BE 02 00/EE 07 00'''.replace(
    '\n', ''
)


def traps(m):
    """Instructions that need supervisor mode, or don't exist."""
    return bytes.fromhex(m.rng.choice(TRAPS.split('/')))


# Which kinds of state each needs, and how often it comes.
MAKERS = [
    (format_4, (INTEGERS,), 14),
    (format_2, (INTEGERS,), 9),
    (format_3, (INTEGERS,), 5),
    (format_1, (INTEGERS,), 5),
    (branch, (INTEGERS,), 3),
    (traps, (INTEGERS,), 2),
    (returns, (RETURNS,), 2),
    (strings, (STRINGS,), 9),
    (bits, (INTEGERS,), 7),
    (format_6, (INTEGERS,), 9),
    (format_7, (INTEGERS,), 16),
    (format_8, (INTEGERS,), 10),
    (format_11, (SINGLES, DOUBLES), 16),
    (format_9, (SINGLES, DOUBLES), 12),
]


def case(seed):
    """Returns the kind of state for a seed, and the instruction."""
    rng = random.Random(seed)
    maker, kinds, _ = rng.choices(MAKERS, [weight for *_, weight in MAKERS])[0]
    kind = rng.choice(kinds)
    return kind, maker(Maker(State(seed, kind), rng))
