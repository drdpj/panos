"""Run Acorn's own TimeAndDate (Panos 1.40) in Beebium, and save what each call does.

usage: time_original.py PanData time_vectors.h [PARTS]     it also writes time_names.h beside it
The C goes beyond 1999, as the original does only with patches/year2000.py. So give this the patched program.
See acorn.py, calls_original.py and error_original.py, which answers for the clock.
"""

import datetime
import random
import struct
import time

import calls_original
import error_original
from acorn import acorn
from calls_original import BUF, VAR
from error_original import STOPS, ErrorRig, session, start_modules, string, table

STAMP, TEXT = BUF + 0x200, BUF + 0x100

TIME = table("""TimeAndDate_IsSet 7 167e 0,TimeAndDate_BinaryTime 7 ffc 1,TimeAndDate_SetBinaryTime 7 1019 1,
    TimeAndDate_BinaryTimeOfParts 7 169b 8,TimeAndDate_BinaryTimeOfStandardTime 7 1036 3,
    TimeAndDate_BinaryTimeOfTextualTime 7 11c2 3,TimeAndDate_StandardTimeOfBinaryTime 7 1434 4,
    TimeAndDate_TextualTimeOfBinaryTime 7 1456 4,TimeAndDate_StandardTime 7 1478 3,TimeAndDate_Time 7 14ab 3,
    TimeAndDate_Date 7 14e0 3,TimeAndDate_TimeAndDate 7 1513 3,TimeAndDate_XBinaryTime 7 1546 1,
    TimeAndDate_XSetBinaryTime 7 155e 1,TimeAndDate_XBinaryTimeOfStandardTime 7 1576 3,
    TimeAndDate_XBinaryTimeOfTextualTime 7 1594 3,TimeAndDate_XStandardTimeOfBinaryTime 7 15b2 3,
    TimeAndDate_XTextualTimeOfBinaryTime 7 15d6 3,TimeAndDate_XTime 7 15fa 2,TimeAndDate_XStandardTime 7 161b 2,
    TimeAndDate_XDate 7 163c 2,TimeAndDate_XTimeAndDate 7 165d 2""")
NO_RESULT = {
    'TimeAndDate_X' + n
    for n in ('BinaryTime', 'SetBinaryTime', 'BinaryTimeOfStandardTime', 'BinaryTimeOfTextualTime')
}
NOW = ('Time', 'StandardTime', 'Date', 'TimeAndDate')


class TimeRig(ErrorRig):
    procedures = ErrorRig.procedures | TIME
    no_result = ErrorRig.no_result | NO_RESULT


def stamp_of(when):
    since = when - datetime.datetime(1900, 1, 1)
    return since.days * 8640000 + since.seconds * 100 + since.microseconds // 10000


def poke_stamp(g, stamp):
    g.poke(STAMP, struct.pack('<Q', stamp))


def show(g, stamp, x=''):
    poke_stamp(g, stamp)
    length = () if x else (VAR,)
    for n in ('Standard', 'Textual'):
        g(f'TimeAndDate_{x}{n}TimeOfBinaryTime', TEXT, 40, *length, STAMP)


def read(g, text, x='', extra=1):
    kind = 'Textual' if text[2:3] == ' ' else 'Standard'
    g(f'TimeAndDate_{x}BinaryTimeOf{kind}Time', STAMP, *string(g, text, extra=extra))


def some_time(rnd):
    return datetime.timedelta(seconds=rnd.randrange(86400), microseconds=10000 * rnd.randrange(100))


def years(g, first, rnd):
    """The days of each year where a mistake is likely, from their stamps and to them."""
    for year in range(first, first + 5):
        days = [(1, 1), (2, 28), (3, 1), (12, 31), (rnd.randrange(1, 13), rnd.randrange(1, 29))]
        for month, day in days:
            when = datetime.datetime(year, month, day) + some_time(rnd)
            show(g, stamp_of(when))
            parts = [when.year - 1900, when.month, when.day, when.hour, when.minute, when.second]
            g('TimeAndDate_BinaryTimeOfParts', STAMP, *parts, when.microsecond // 10000)
        feb29 = stamp_of(datetime.datetime(year, 2, 28)) + 8640000
        show(g, feb29)
        show(g, feb29 - 1)
        for text in (f'{year}-02-29 00:00:00.00', f'29 feb {year % 100:02} 23:59:59'):
            read(g, text)


def every_field(g):
    good = [85, 2, 17, 11, 23, 12, 14]
    limits = [(0, 9, 10, 79, 80, 99, 100, 109, 110, 199, 200, 1909, 1910, 1985, 1999, 2000, 3085), (0, 1, 2, 12, 13, 33),
              (0, 1, 28, 29, 31, 32), (0, 23, 24), (0, 59, 60), (0, 59, 60), (0, 99, 100)]  # fmt: skip
    for i, values in enumerate(limits):
        for v in (*values, 0x80000000, 0xFFFFFFFF):
            g('TimeAndDate_BinaryTimeOfParts', STAMP, *good[:i], v, *good[i + 1 :])
    for month in range(1, 13):
        for day in (30, 31, 32):
            g('TimeAndDate_BinaryTimeOfParts', STAMP, 86, month, day, 0, 0, 0, 0)
            g('TimeAndDate_BinaryTimeOfParts', STAMP, 1986, month, day, 0, 0, 0, 0)


def texts(g):
    good = '1985-02-17 11:23:12.14', '16 May 84 20:54:19'
    for text in good:
        for i in range(len(text)):
            for c in ' 0129:/aJ\xb1':
                read(g, text[:i] + c + text[i + 1 :])
            read(g, text[:i])
        read(g, text, extra=0)
        read(g, text, extra=-1)
        read(g, text + ' and more')
        read(g, text, 'X')
        read(g, text[:-1], 'X')
    for y in ('00', '09', '10', '79', '80', '99'):
        read(g, f'29 Feb {y} 01:02:03')
        read(g, f'28 Feb {y} 01:02:03')
        for century in (18, 19, 20, 21):
            read(g, f'{century}{y}-02-28 01:02:03.04')
    for m in 'Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec Mai Ja\xee'.split():
        for month in (m, m.upper(), m.lower(), m.swapcase()):
            read(g, f'09 {month} 91 01:02:03')


def clocks(g):
    limits = [datetime.datetime(y, 1, 1) for y in (1910, 2000, 2100)]
    stamps = [stamp_of(d) + n for d in limits for n in (-1, 0)]
    stamps += [0, 1, 0xFFFFFFFFFF, stamp_of(datetime.datetime(2026, 12, 23)), stamps[0] | 1 << 40]
    for stamp in stamps:
        g.set_now(stamp & 0xFFFFFFFFFF)
        g('TimeAndDate_IsSet')
        poke_stamp(g, stamp)
        for x in ('', 'X'):
            g(f'TimeAndDate_{x}SetBinaryTime', STAMP)
            g(f'TimeAndDate_{x}BinaryTime', VAR)
            for n in NOW:
                g(f'TimeAndDate_{x}{n}', TEXT, 30, *([] if x else [VAR]))


def small_arrays(g):
    g.set_now(stamp_of(datetime.datetime(1986, 7, 3, 12, 34, 56, 780000)))
    poke_stamp(g, stamp_of(datetime.datetime(1986, 7, 3)))
    for count in (0, 1, 7, 8, 9, 10, 17, 18, 19, 21, 22, 23, 24):
        for x in ('', 'X'):
            length = () if x else (VAR,)
            for n in NOW:
                g(f'TimeAndDate_{x}{n}', TEXT, count, *length)
            for n in ('Standard', 'Textual'):
                g(f'TimeAndDate_{x}{n}TimeOfBinaryTime', TEXT, count, *length, STAMP)


def by_chance(g, rnd):
    for _ in range(40):
        show(g, rnd.randrange(1 << 39), rnd.choice(('', 'X')))
        show(g, rnd.randrange(1 << rnd.choice((32, 38, 40, 48, 64))))


def one_part(arguments, part, parts):
    with acorn(arguments[0], STOPS) as p:
        p.limit = 5
        g = TimeRig(p, part, parts)
        start_modules(p)
        for f in (every_field, texts, clocks, small_arrays):
            session(g, f, g)
        for first in range(1900, 2110, 5):
            session(g, years, g, first, random.Random(first))
        for i in range(12):
            session(g, by_chance, g, random.Random(i))
        calls_original.start(g)
    return g.lines


def main():
    started = time.time()
    path, lines = error_original.run_parts(__file__, one_part, 2)
    name = 'time_original.py'
    error_original.write_calls(path, 'time_calls', name, lines)
    names = path.with_name('time_names.h')
    error_original.write_names(names, name, 'P_ERROR_END', [*TIME, 'TIME_END'])
    error_original.report(lines, started, TIME)


if __name__ == '__main__':
    main()
