"""Run Acorn's own Command (Panos 1.40) in Beebium, and save what each call does.

usage: command_original.py PanData command_vectors.h [PARTS]     it also writes command_names.h beside it
See program_original.py. What it writes and reads goes through IO to the screen and keyboard, so that is compared too.

Here files have names and contents, and a name that isn't there can't be opened. Obeying a command file is Acorn's own
again, and so is ending a program. In some places the original uses something that it never set. Python sets them, as
the C does: those that decode_original.py has, and
  what a command file ended with: 0
  the arguments of a command file, and of an alias, if they were wrong: NIL
"""

import random
import struct
import time

import calls_original
import decode_original
import error_original
import file_original
import program_original
from acorn import BASE, acorn
from calls_original import BUF, VAR, Over
from decode_original import DecodeRig
from error_original import NIL, start_modules, string, table
from program_original import ProgramRig

COMMAND = table("""Command_Initialise 39 13183 0,Command_Main 39 1308a 0,Command_InterpretString 39 12d3c 2,
    Command_InterpretCommands 39 11c99 0,Command_XInterpretString 39 12f93 2,Command_XInterpretCommands 39 12faf 0""")
NO_RESULT = {'Command_Initialise'}
SETTINGS = ['FILE_TEXT', 'INTERACTIVE']
NOT_FOUND = file_original.NOT_FOUND
OBEY = 0x11B3A
# Instructions of 3 bytes that push or load something
OBEYED, FILE_ARGUMENTS, ALIAS_ARGUMENTS = OBEY + 3, 0x119AF, 0x12C5D


class CommandRig(ProgramRig, DecodeRig):
    procedures = ProgramRig.procedures | DecodeRig.procedures | COMMAND
    no_result = ProgramRig.no_result | DecodeRig.no_result | NO_RESULT

    def __init__(s, p, part, parts):
        super().__init__(p, part, parts)
        for a in (OBEY, decode_original.CALL_HELP):
            p.bus.write(BASE + a, p.image[a : a + 3])
        s.command = p.r.mods[38]['sb'] + BASE
        p.hooks |= {
            'obeyed': s.obeyed,
            'file arguments': s.file_arguments,
            'alias arguments': s.alias_arguments,
        }

    # ---- The hooks. They do the instruction that they stop at ----

    def obeyed(s, _):
        s.put_words(s.frame(12), 0)
        s.push(s.frame(48), 3)

    def file_arguments(s, p):
        s.put_words(p.regs['FP'] - 12, NIL)
        p.c.cpu.update(R6=s.words(s.command + 24, 1)[0], PC=p.regs['PC'] + 3)

    def alias_arguments(s, p):
        s.put_words(p.regs['FP'] - 28, NIL)
        s.push(s.frame(24), 3)

    # ---- Files ----

    def driver_function(s, function, name, path, flat, parameter):
        if function == 2 and s.texts:
            if path.lower() not in s.texts:
                return NOT_FOUND
            s.content = bytearray(s.texts[path.lower()])
        return super().driver_function(function, name, path, flat, parameter)

    def begin(s):
        s.texts = {}
        s.p.call(13, 0x30DB)  # Debug writes to the screen again
        s.put_words(s.command + 12, 0, 0, 0)
        s.put_words(
            s.p.r.mods[20]['sb'] + BASE + 12, 0, 1
        )  # what .Compatible and .NonPanosFS change
        super().begin()

    def set_text(s, path, text):
        """Makes a file with this text. The path is as in "$.work.x-cmd"."""
        disc = file_original.whole_path('test', path, False)
        s.new_file(disc)
        s.texts[disc.lower()] = text.encode('latin1')
        s.record('FILE_TEXT', (), 0, 0, 0, disc.encode() + b'\0' + text.encode('latin1'))

    def set_interactive(s, on):
        s.put_words(s.command + 12, on)
        s.record('INTERACTIVE', (on,), 0, 0, 0, b'')


# ---- Sessions ----

FILES = {
    'plain-cmd': '$ .echo one\n$ .echo two\n',
    'keys-cmd': '$ .key Source/A/E-mod Number/C[7] List/S\n$ .echo <source> and <number> <list>\n$ .set last <Source>\n',
    'named-cmd': '$ .Identify My title\n$ .key Word\n$ .Help This is the help\n$ .echo <word>\n$ .help  and more\n',
    'any-cmd': '$ .echo first\n$ .echo [<arguments>]\n',
    'nodollar-cmd': '$ .echo a\n.echo b\n$ .echo c\n',
    'badfirst-cmd': '.echo a\n$ .echo c\n',
    'badkeys-cmd': '$ .key a//\n$ .echo c\n',
    'error-cmd': '$ .nothing\n$ .echo after\n$ nosuch\n$ .echo after that\n',
    'quits-cmd': '$ .echo a\n$ .quit\n$ .echo b\n',
    'inner-cmd': '$ .key X\n$ .echo inner <x>\n$ .obey plain\n$ .echo back <x>\n',
    'outer-cmd': '$ .key Y\n$ inner <y>\n$ .echo outer <y>\n$ inner "a b" -noverbose\n',
    'joined-cmd': '$ .echo a~\nb ~\n  c\n$ .echo ~~\n$ .echo x~y\n',
    'empty-cmd': '',
    'blank-cmd': '\n$\n$ \n\n$ .echo x\n',
    'noend-cmd': '$ .echo a\n$ .echo b',
    'waits-cmd': '$ .wait\n$ .echo done\n',
    'remarks-cmd': '$ . <nosuch> is fine\n$ . a remark\n$ .echo <nosuch>\n$ .echo b\\<c\n',
    'runs-cmd': '$ prog a b\n$ .echo <CLI$ResultCode>\n',
    'loops-cmd': '$ .echo <Alias$z>\n$ z a\n',
    'title-cmd': '$ .Identify ' + 't' * 140 + '\n$ .key X\n$ .echo <x>\n',
    'verbose-cmd': '$ .key Q\n$ .echo x\n$ .nothing\n$ .echo y\n',
}  # fmt: skip
GLOBALS = {'who': 'Panos', 'empty': '', 'CLI$Path': 'test:$.work'}


def begin(g, quiet=True):
    file_original.begin(g, 1600)
    g('IO_AddDevice', *string(g, 'store'))
    g('Handler_Initialise', 100)
    g('Handler_PushEnvironment')
    g('Program_Initialise')
    g('Command_Initialise')
    for name, text in FILES.items():
        g.set_text('$.work.' + name, text)
    g.new_file('$.work._rif.prog')
    for name, value in GLOBALS.items():
        error_original.set_global(g, name, value)
    if quiet:
        error_original.set_global(g, 'CLI$Echo', 'false')
    g('Program_SetKnownCommandsPath', *string(g, 'test:$.work'))
    g('IO_SelectInput', g('IO_FindUpdate', *string(g, 'tt:')))
    g('IO_SetControlStream', g('IO_FindUpdate', *string(g, 'tt:')))
    g('IO_SelectOutput', g('IO_FindOutput', *string(g, 'vdu:')))
    g('IO_SetErrorStream', g('IO_FindOutput', *string(g, 'vdu:')))
    g.set_interactive(1)


def session(g, f, *arguments, quiet=True):
    if g.mine():
        try:
            begin(g, quiet)
            f(*arguments)
        except Over:
            pass


def set_global(g, name, value):
    error_original.set_global(g, name, value)


def line(g, text, x=''):
    return g(f'Command_{x}InterpretString', *string(g, text))


def lines(g, texts, x=''):
    for t in texts:
        line(g, t, x)


SIMPLE = [
    ['', ' ', '\t', '.', '. a remark', '. <nosuch>', '.nothing', '.nothing at all', 'nosuch', 'nosuch a b', '$ .echo a', ',', ',,.echo a', '<', '\\', '.echo \\<who>'],
    ['.set a b', '.SET a  some more text ', '.set', '.set a', '.set "a b" c', '.set Arguments x', '.echo <a>', '.delete a', '.delete a', '.delete', '.delete a b', '.echo <a>', '.set a <who>', '.echo <a>'],
    ['.set ' + 'n' * 63 + ' v', '.set ' + 'n' * 64 + ' v', '.delete ' + 'n' * 70, '.set v ' + 'x' * 230, '.echo <v>', '.echo <v><v>', '.set'],
    ['.pwd', '.swd $', '.pwd', '.swd test:$.work.sub', '.pwd', '.swd', '.swd nosuch:', '.swd $.x!g', '.pwd extra'],
    ['.path $.lib', '.echo <CLI$Path>', '.path', '.path test:$.work, test:$.lib', '.newcommand', '.delete CLI$Path', '.newcommand', '.path ' + 'p' * 240],
    ['.help', '.Help me', '.debug', '.debug vdu:', '.debug nosuch:', '.debug null:', '.debug', '.procdebug', '.procdebug 3', '.procdebug x', '.procdebug 1 2'],
    ['.compatible', '.nonpanosfs', '$ a', '_x-y-z', '.swd a..b', '.cache $.work.* -as z', '.quit', '.quit now', '.quits'],
    ['.echo', '.echo a', '.echo "a b" c', '.echo a -cr', '.echo a -nolf', '.echo a -noterminate', '.echo -chars 65,66,7', '.echo -chars 65 b -nl c -nl d', '.echo x -to null:',
     '.echo x -to nosuch:', '.echo -zz', '.echo -chars x', '.echo -chars 16_141,16_100', '.echo a -output error:', '.echo a -cr -nolf -noterm -nl b', '.echo a -to', '.echo -nl', '.echo -5',
     '.echo a,b', '.echo "a", b', '.echo a -to vdu:', '.echo -line a b -line c'],
    ['.cache $.work.a', '.cache $.work.a -as x', '.cache $.work.a,$.work.b joined', '.cache nosuch', '.cache', '.cache $.work.a -force', '.cache $.work.a -as x!f -force', '.cache $.work.a -as y!f',
     '.cache $.work.a -as y!k', '.cache $.work.a -as y!p', '.cache $.work.a!d'],
    ['.cache $.work.* -as z', '.cache a,b,Zoo,apple all -force', '.cache a,b,Zoo,apple,Zoo all', '.cache $.work.a ' + 'q' * 60, '.cache a -as ' + 'q' * 58, '.cache $.work', '.cache a -as x!e', '.cache a -as x!g -force'],
    ['c' * 50, 'c' * 51, '.' + 'c' * 49, '.' + 'c' * 50, '"a b" c', "'x", 'a,b', 'a,b c', '\\.echo a', 'x<who>y', '<who> a', '<nosuch> b', '.echo <who> <nosuch>', '<who', '.echo a\\', '<empty>', '<empty><empty>', '.echo <empty>'],
    ['.echo "a', '.echo -cr,x', '.echo -chars', '.echo -chars 1 -chars', '.echo -to', '.cache $.work.a -as Hello -force', '.cache $.work.a -as Hello', '.cache $.work.a -as tenletters -force'],
    [*(f'.set v{i} ' + 'x' * 230 for i in range(6)), '.path ' + 'p' * 200, '.echo <CLI$Path>', 'plain', '.set v1 a', 'plain'],
]  # fmt: skip


RUNS = ['.run prog', '.run prog a b', '.run prog -name x y', '.run -name "a b" -filename prog c', '.run', '.run -zz', '.obey plain', '.obey plain-cmd', '.obey nosuch', '.obey',
        '.obey plain x y', '.obey any q "r s"', '.obey keys a', '.obey keys a 9 -list', '.obey keys', '.obey keys nosuch', '.obey keys a x', 'keys a -number 5', 'keys', '.obey named w', 'named',
        'named -help', '.obey named -help', 'keys -help', 'plain -help', 'named -identify', 'plain -identify', 'keys -zz -help', 'nodollar', 'badfirst', 'badkeys', 'error', '.obey error', 'quits',
        'inner q', 'outer q', 'joined', 'empty', 'blank', 'noend', 'remarks', 'runs', 'prog', 'prog a b', 'prog-rif', 'plain-cmd z', '.obey plain-', 'plain-rif', 'verbose -verbose',
        'verbose -verbose 1', 'verbose -verbose 5', 'verbose -noverbose', 'verbose -abandon', 'verbose -noabandon', 'verbose -abandon -verbose', 'plain -output null:', 'plain -error null:',
        'plain -error nosuch:', 'plain -output nosuch:', 'plain -control null:', 'plain -zz', 'title a', 'title -identify']  # fmt: skip


def runs(g, texts, setting, outcome):
    for name, value in setting.items():
        set_global(g, name, value)
    g.set_action(*outcome)
    for t in texts:
        line(g, t)
    line(g, '.echo <CLI$ResultCode>')


RUN_SETTINGS = [
    ({}, (0, 0)),
    ({'CLI$Echo': 'true'}, (0, 5)),
    ({'CLI$Stop': '0'}, (0, 0xF0303E05)),
    ({'CLI$Stop': '-1', 'CLI$Echo': 'x'}, (0, -20 & 0xFFFFFFFF)),
    ({'CLI$Stop': '16_FF', 'Program$Verbosity': '11'}, (0xF0404E04, 0)),
    ({'CLI$Stop': 'x', 'CLI$Echo': 'TRUE'}, (0, -511 & 0xFFFFFFFF)),
]


def stopping(g, stop, ended):
    """Which results stop a command file."""
    set_global(g, 'CLI$Stop', stop)
    for e in ended:
        g.set_action(0, e & 0xFFFFFFFF)
        line(g, 'runs')


ENDED = 5, -257, -300, -320, -1024, -1, -2, -3, -63, -64, -65, -200, -511, -512, -513, -1000, -0x7FFFFFFF, 0x80000E05 - (1 << 32), 0xF0303E05 - (1 << 32)  # fmt: skip


ALIASES = {
    'e': '.echo', 'hi': '.echo hello', 'p': 'plain', 'a1': 'a2 x', 'a2': 'a3 y', 'a3': '.echo', 'self': 'self z', 'loop1': 'loop2', 'loop2': 'loop1', 'prog': 'prog -extra',
    'k': '.Key From/A To[there] ~ .echo from <from> to <to>', 'k2': '.key X ~k <x>', 'nokey': '.key X .echo', 'nothing': '', 'blank': '  ', 'short': '.key X ~', 'bad': '.key X// ~.echo <x>',
    'badline': '.key X ~.echo <y>', 'dot': '.', 'quitter': '.quit', 'z': '.echo zed', 'who': '<who>', 'esc': '.key X ~.echo \\<x\\>', 'comma': '.echo,a', 'keyonly': '.key', 'long': '.echo ' + 'l' * 200,
} | {f'c{i}': f'c{i + 1}' for i in range(14)}  # fmt: skip
ALIASED = """e|e a b|hi|hi there|p|a1|a1 q|self|loop1|prog|prog b|k|k one|k one two|k2 a|k2|nokey|nokey a|nothing|nothing plain|nothing .echo a|blank .echo b|short|short a|bad a|badline a|dot|quitter|z|loops
    |who|esc a|comma|keyonly|keyonly a|c0|c4|c3|c5 a|K one|long|long a""".replace('\n    ', '').split('|')  # fmt: skip


def aliased(g, texts, verbosity):
    for name, value in ALIASES.items():
        set_global(g, 'Alias$' + name, value)
    if verbosity:
        set_global(g, 'Program$Verbosity', verbosity)
    g.set_action(0, 0)
    lines(g, texts)


def typed(g, keys, prompt, x=''):
    """The user types, until ".quit"."""
    if prompt is not None:
        set_global(g, 'CLI$Prompt', prompt)
    g.set_keys(keys + b'\r.quit\r.quit\r')  # a line can take the first
    g(f'Command_{x}InterpretCommands')
    g('IO_InputStream')


TYPED = [(b'.echo a\r.echo b', '-> '), (b'.echo a\r\r\r.nothing\rnosuch', '<who>: '), (b'.echo a~\rb\r.echo ~', 'x\\<y '), (b'.echo a\x04.echo b', None), (b'ab\x1b.echo c', '> '), (b'.wait\r\r.echo d', '<nosuch> '),
         (b'plain\rkeys a', '-> '), (b'waits\rx\r.echo e', '-> '), (b'.obey named -help\r.echo f', '-> '), (b'.wait -control null:\r.wait -control nosuch:\r.wait -control', '<CLI$ResultCode>'), (b'x' * 260, ''), (b'.wait -control control:\r\r.wait -control input:\r\r.echo g', '-> '),
         (b'.set CLI$Prompt new:\r.echo', '-> '), (b'quits\r.echo still here\r.obey quits\r.echo here', '-> ')]  # fmt: skip


def main_prompt(g, files, keys):
    """Panos's own start, with some of the files that it looks for."""
    for name, text in files.items():
        g.set_text(name, text)
    g('Command_Initialise')
    g.set_keys(keys + b'\r.quit\r.quit\r')
    g('Command_Main')
    for n in ('Input', 'Output', 'Control', 'Error'):
        g(f'IO_{n}Stream')


STARTS = [
    ({}, b'.echo a'),
    ({'$.!Panos': '$ .echo starting\n$ .set CLI$Prompt "* "\n'}, b'.echo b'),
    (
        {'$.work.!Panos': '$ .echo here\n', '$.!Panos': '$ .echo not this\n'},
        b'.echo <CLI$ResultCode>',
    ),
    ({'$.work.!Debug': '$ .debug vdu:\n$ .storechains\n'}, b'.debug'),
    ({'$.!Panos': '$ .nothing\n$ .echo not here\n'}, b'.echo c'),
    ({'$.!Panos': 'not a command file\n'}, b''),
    ({'$.!Panos': '$ .echo a\n$ .quit\n'}, b'.echo d'),
]


def signalled(g, text):
    g.set_action(0, 0xF0303E05)
    line(g, text, 'X')


def in_a_file(g, texts):
    """As if from a command file."""
    g.set_interactive(0)
    for echo in ('false', 'true'):
        set_global(g, 'CLI$Echo', echo)
        lines(g, texts)


def by_chance(g, rnd):
    for name in rnd.sample(list(ALIASES), 8):
        set_global(g, 'Alias$' + name, ALIASES[name])
    set_global(g, 'CLI$Echo', rnd.choice(('true', 'false')))
    set_global(g, 'CLI$Stop', rnd.choice(('0', '-1', '-64')))
    everything = [t for few in SIMPLE for t in few] + RUNS + ALIASED
    for _ in range(14):
        g.set_action(*rnd.choice(RUN_SETTINGS)[1])
        line(g, rnd.choice(everything))


def by_hand(g):
    for few in SIMPLE:
        session(g, lines, g, few)
    for number, (setting, outcome) in enumerate(RUN_SETTINGS):
        few = RUNS if number < 2 else RUNS[number % 4 :: 4]
        for i in range(0, len(few), 7):
            session(g, runs, g, few[i : i + 7], setting, outcome)
    session(g, lines, g, ['plain', 'keys a', 'error', 'named'], quiet=False)
    for stop in ('-64', '-1', '0', '-512', '-511', '1', '16_E05', '-', '', '99999999999'):
        session(g, stopping, g, stop, ENDED if stop in ('-64', '0') else ENDED[2::3])
    for verbosity in ('', '10', '9'):
        few = ALIASED[::9] if verbosity == '9' else ALIASED
        for i in range(0, len(few), 9):
            session(g, aliased, g, few[i : i + 9], verbosity)
    for keys, prompt in TYPED:
        session(g, typed, g, keys, prompt)
    session(g, typed, g, b'.nothing', '-> ', 'X')
    for files, keys in STARTS:
        session(g, main_prompt, g, files, keys)
    for text in ('.echo a', '.nothing', 'nosuch', '.run prog', 'prog', 'error', ''):
        session(g, signalled, g, text)
    session(g, in_a_file, g, ['$ .echo a', '.echo a', '', '$', '$ .help', '$.help x', '$ .echo <nosuch>', '$ . <nosuch>', ' $ .echo b', '$.echo c', '$ ' + 'c' * 51, '$ nosuch', '<who>'])  # fmt: skip


STOPS = {
    a: n
    for a, n in (program_original.STOPS | decode_original.STOPS).items()
    if n not in ('obey', 'ended', 'call help')
} | {
    OBEYED: 'obeyed',
    FILE_ARGUMENTS: 'file arguments',
    ALIAS_ARGUMENTS: 'alias arguments',
}


def one_part(arguments, part, parts):
    with acorn(arguments[0], STOPS) as p:
        p.limit = 5
        p.writable = {f'R{i}' for i in range(8)} | {'FP', 'SP', 'SB', 'MOD', 'PC', 'PSR'}
        g = CommandRig(p, part, parts)
        start_modules(p)
        p.call(21, 0x6D8A)
        p.call(31, 0xC7D3)
        p.call(35, 0x10617)
        by_hand(g)
        for i in range(24):
            session(g, by_chance, g, random.Random(1985 + i))
        calls_original.start(g)
        if g.endless:
            print(g.endless, 'sessions were stopped, as they went on for ever')
    return g.lines


def main():
    started = time.time()
    path, calls = error_original.run_parts(__file__, one_part, 2)
    name = 'command_original.py'
    error_original.write_calls(path, 'command_calls', name, calls)
    names = [*SETTINGS, *COMMAND, 'COMMAND_END']
    error_original.write_names(path.with_name('command_names.h'), name, 'P_PROGRAM_END', names)
    error_original.report(calls, started, COMMAND)


if __name__ == '__main__':
    main()
