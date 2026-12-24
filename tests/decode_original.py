"""Run Acorn's own DecodeArg (Panos 1.40) in Beebium, and save what each call does.

usage: decode_original.py PanData decode_vectors.h [PARTS]     it also writes decode_names.h beside it
See file_original.py and handler_original.py. The files are those of the first, and the programs those of the second.
Parts of Program are here too: those that DecodeArg uses, or that use it.

In four places the original uses something that it never set, and the C has DIFFERENT. Python stops it there:
  an error of its own when a value is asked for: the error keeps its information
  a message about a word when there is none: the word is empty
  what is known about a file that isn't there: zeros
  the arguments after DecodeInit has failed: NIL
"""

import random
import struct
import time

import calls_original
import error_original
import file_original
import handler_original
from acorn import BASE, acorn
from calls_original import BUF, INFO, VAR, Over
from error_original import NIL, start_modules, string, table
from file_original import FileRig
from handler_original import HandlerRig

DECODE = table("""DecodeArg_DecodeInit 35 10073 5,DecodeArg_ArgumentInit 35 10103 8,DecodeArg_GetFileArg 35 1037b 8,
    DecodeArg_GetStringArg 35 103e0 7,DecodeArg_GetStateArg 35 1044b 4,DecodeArg_GetPresence 35 10470 4,
    DecodeArg_GetIntegerArg 35 10495 5,DecodeArg_GetCardinalArg 35 104f5 5,DecodeArg_GetBooleanArg 35 10555 5,
    DecodeArg_GetNumberOfValues 35 105b7 4,DecodeArg_Substitute 35 105ee 6,DecodeArg_DecodeEnd 35 1060b 1,
    DecodeArg_XDecodeInit 41 13594 4,DecodeArg_XArgumentInit 41 135bb 7,DecodeArg_XGetStateArg 41 135eb 3,
    DecodeArg_XGetPresence 41 1360f 3,DecodeArg_XGetStringArg 41 13633 6,DecodeArg_XGetFileArg 41 13663 7,
    DecodeArg_XGetBooleanArg 41 13693 4,DecodeArg_XGetIntegerArg 41 136ba 4,DecodeArg_XGetCardinalArg 41 136e1 4,
    DecodeArg_XGetNumberOfValues 41 13708 3,DecodeArg_XSubstitute 41 1372c 5,DecodeArg_XDecodeEnd 41 13756 1,
    Program_SwitchRequired 37 11438 4,Program_VerbosityRequired 37 11381 1,Program_Verbosity 37 1142c 0,
    Program_HelpRequired 37 114d5 2,Program_IdentifyRequired 37 114ff 2,Program_Arguments 37 112de 2,
    Program_FileName 37 11318 2,Program_Stop 37 11268 1""")
NO_RESULT = {'DecodeArg_XDecodeEnd', 'Program_Stop'}

# Where a value was wrong, or there was an error before that: an instruction of 6 bytes, and where to go on if it was that.
AFTER_ERROR = {
    0x103B8: 0x103D9,
    0x10423: 0x10444,
    0x104D6: 0x104EE,
    0x10536: 0x1054E,
    0x10598: 0x105B0,
}
NOT_SET = 0xDEADBEEF
EMPTY = BASE + 0x1BD7C  # an address with a zero byte
PROGRAM = 0x5700  # what Program knows about the program that is running
CALL_HELP = 0xB8FF


class DecodeRig(HandlerRig, FileRig):
    procedures = HandlerRig.procedures | FileRig.procedures | DECODE
    no_result = HandlerRig.no_result | FileRig.no_result | NO_RESULT

    def __init__(s, p, part, parts):
        super().__init__(p, part, parts)
        p.bus.write(BASE + CALL_HELP, bytes((0xA2, 0x32, 4)))
        s.program = p.r.mods[36]['sb'] + BASE
        p.hooks |= {
            'get value': s.get_value,
            'after error': s.after_error,
            'no word': s.no_word,
            'add value': s.add_value,
            'call help': s.call_help,
        }

    # ---- The hooks. The first four do the instruction that they stop at ----

    def frame(s, offset):
        return s.words(s.p.regs['FP'] + offset, 1)[0]

    def push(s, value, size):
        sp = s.p.regs['SP'] - 4
        s.put_words(sp, value)
        s.p.c.cpu.update(SP=sp, PC=s.p.regs['PC'] + size)

    def get_value(s, p):
        s.put_words(s.frame(32) + 4, NOT_SET)
        p.c.cpu.update(R7=s.frame(24), PC=p.regs['PC'] + 3)

    def after_error(s, p):
        if s.words(s.frame(-8) + 4, 1)[0] == NOT_SET:
            p.c.cpu.update(PC=BASE + AFTER_ERROR[p.regs['PC'] - BASE])
        else:
            s.push(0x3FFFFFFF, 6)

    def no_word(s, _):
        word = s.frame(16)
        if word == NIL:
            word = EMPTY
            s.put_words(s.p.regs['FP'] + 16, word)
        s.push(word, 3)

    def add_value(s, p):
        information = s.frame(-12)
        if s.words(p.regs['R7'], 1)[0] & NIL:
            s.put_words(information, *[0] * 7)
        s.push(information, 3)

    def call_help(s, _):
        s.note(b'X' + struct.pack('<I', *s.arguments(1)))
        s.leave(0)

    # ---- Calls ----

    def poke(s, a, b):
        """Most of the texts are there already, from the call before."""
        if s.mem[a - calls_original.MEM :][: len(b)] != b:
            super().poke(a, b)

    def set_program(s, name, arguments):
        """Each is an address and a length."""
        s.put_words(PROGRAM + 12, *name, *arguments)
        s.put_words(s.program + 24, PROGRAM)
        s.record('PROGRAM', (*name, *arguments), 0, 0, 0, b'')


# ---- Sessions ----

TEXT, NAME, OUTPUT = BUF + 0x400, BUF + 0x700, BUF + 0x800
LENGTH, VALUE = VAR + 4, VAR + 8
INFORMATION = INFO + 0x20
HELP = 0x00129000
WRONG_TYPE = 0xDE01  # the last digits of the error
GLOBALS = {'glob': 'a global', 'Program$Confirm': 'true', 'Program$Force': 'false', 'Program$Abandon': 'perhaps',
           'empty': '', 'long': 'y' * 240}  # fmt: skip


def begin(g):
    file_original.begin(g, 1200)
    for name, value in GLOBALS.items():
        error_original.set_global(g, name, value)
    g.poke(VAR, struct.pack('<4I', NIL, 0, 0, 0))


def session(g, f, *arguments):
    if g.mine():
        try:
            begin(g)
            f(*arguments)
        except Over:
            pass


def show_error(g):
    """The information of the last error, if its number says that it has any."""
    r = g.lines[-1][3]
    if r & NIL and r & 0x70000000 != 0x70000000:
        g('Error_GetErrorInformation', OUTPUT, 256, LENGTH, r)


def decode(g, keys, text, x=''):
    """Returns the arguments, or None."""
    keys, text = string(g, keys), string(g, text, TEXT)
    g.poke(VAR, struct.pack('<I', NIL))
    if x:
        return g('DecodeArg_XDecodeInit', *keys, *text)
    r = g('DecodeArg_DecodeInit', VAR, *keys, *text)
    show_error(g)
    return None if r is None else g.words(VAR, 1)[0]


def names_of(keys):
    """The first name of each keyword."""
    names = []
    for k in keys.replace(',', ' ').split():
        name = k.partition('/')[0].partition('[')[0].partition('=')[0].strip('"\'')
        if name and ']' not in name:
            names.append(name)
    return names


def ask(g, handle, name, indexes=(1, 2), x=''):
    """Everything about an argument."""
    call = lambda n, *a: g(f'DecodeArg_{x}{n}', *a)
    at = string(g, name, NAME)
    variable = () if x else (VALUE,)
    length = () if x else (LENGTH,)
    for n in ('GetPresence', 'GetStateArg', 'GetNumberOfValues'):
        call(n, *variable, *at, handle)
    for i in indexes:
        call('GetStringArg', OUTPUT, 256, *length, *at, i, handle)
        show_error(g)
        if g.lines[-1][3] & 0xFFFFF != WRONG_TYPE:
            continue
        for n in ('GetIntegerArg', 'GetCardinalArg', 'GetBooleanArg'):
            call(n, *variable, *at, i, handle)
            show_error(g)


KEYS = {  # and texts to give them
    'Source/A/E-mod Object/K/E-obj Lines/C[66] LISt/S Options/L': [
        'x', '-source x', '-SOURCE x -list', '-s x -o y', '-lis x', '-list x -lines 5', 'x -l 7', 'x -lines', 'x 12 -list', 'x 12 a b c',
        'x 12  spaced  out  ', 'x 12 "all quoted"', "x 12 'all quoted' ", 'x 12 "one" two', 'x 12 a -list', 'x -options a-list b', 'x -options -y -list',
        'x -options "-list" b', '-nolist x', '-nosource x', '-nolines x', '-Nolines x 9', 'x -list -list', 'x -list,y', '', '   ', '-', '- x', '-,',
        '-"list"', '-zz', 'x -zz', '-source -list', '-source', '$.work.a', 'Hello', 'Hello-*', 'Hello-mod', '*', 'nosuch*', 'kb:', 'x,y', '$.x!j',
        '$.nosuch.*', '-options', 'x -options "', 'x -options a "b', 'x 12 "a" "b"', 'x 12 "a"-list', 'x -5', 'x 5 -5', 'x 16_FF', 'x 99999999999', 'x a',
        '-object a x', 'x -object nosuch -list', '-no', '-nono', '-nozz x', 'x\t12\tq', '\\-list', 'x 12 \\"q\\"', 'a\\', "'", '"', '"" 5', 'x ""',
    ],
    'N/I/? B/B C/=2/C Q/P[8] F/N[7] Z': [
        '1,2,3 true 4,5', '-n 1,2 ,3 , 4', '1,', '1,,2', ',', '1,-2,-3 yes', '-c 4', '-c 4,5,6', '-c 4 5', '-c 1,2 -q', '-c 1,2 -noq', '-c 1,2 -q 5 -nof',
        '-c 1,2 -f', '-c 1,2 -n 1,2,3,4,5,6,7,8,9', '-c 1,2 -b FALSE', '-c 1,2 -b maybe', '-c 1,2 -n x,3,y', '-n 1,-b', '-c 1,2 -z "a, b"', '-c 1,2 -z a\\ b',
        '-c 1,2 -n 1 -n 2 -n 3', '-c 1 -c 2', '-c 1,2 -noc', '-noc 1,2', '1 true 1,2 x y', '-c 1,2 -n -5', '-c 1,2 -n -', '-c 1,2 -n 1,"2"', '-c 1,2,', '-c 1,x',
        '-c 1,2 -n 80000000000', '-c 1,2 -n -2147483648', '-c 1,2 -n 2147483648', '-c 1,2 -noq -q', '-c 1,2 -q -noq', '-c 1,2 -q "" ', '-c', '-n\f1\n-c\r1,2',
    ],
    'Files/E/?-mod All=Everything/S Rest/R': [
        'Hello', '*', '*,a', '-files *', '-files *,Hello,nosuch', 'a rest of it ', '-all a the rest', '-rest', '-rest  x  ', '-rest -all', '-everything', '-e',
        '-a', '-ev', '-every', '-everythingx', '-files a -rest b -all', 'a ', 'a  ', '$.work.* tail', '$...* tail', 'x!j', '-noall', '-nofiles x', '-norest x', '"a" "b"',
        "a 'b c'", '-files', '-files -all', '$.work.a-', 'a-', '-mod', 'test:$.work.Hello', 'flat:$.flat.*', '-files a,b,c,d,e,f,g rest', 'a,"b",c', 'a\t',
    ],
    'A/3[x,y,z] B/2["p q",\'r\'] C[] D[ s ] E/?/C[1,2,x,4] HELP/S IDentify/S': [
        '', 'q', 'q,w', 'q,w,e', 'q,w,e,r', '-help', '-identify', '-help -identify', '-id', '-zz -help', '-help -zz', 'q,w,e,r help', '-zz identify', '-zz help,identify',
        '-zz -zz2 -zz3 -zz4 -zz5 -zz6 -help', '-zz a b c d e f', "-zz 'help", '-zz -"help"', '-zz help x', 'q,w,e,r , -id ,', '-nohelp', '-noid', '-zz nohelp', '-e 5',
        '-e 5,6,7,8,9,10', '-a 1 -b 2 -c 3 -d 4', '-b', '-a', '-c -d', '-noa', '-e x -help', '-zz \\help', '-zz ->help', '-hel', '-h', '-i', '-\\help', '-zz h',
    ],
    'Go/K Lit/K/L Verbose=Verbosity/K/N/C[3]': [
        '-lit a b -go c', '-lit "a b" -go c', '-lit -go c', '-lit', '-go c -lit', '-go c', 'c', '-v', '-verbose', '-verb', '-verbosi', '-verbosity 5', '-noverbose',
        '-nov 6', '-verbose 1 2', '-go a -go b', "-lit 'x' -verbose", "-lit x'y' z -v", '-lit -no go', '-lit -nogo x', '-lit "a', '-lit - -go x', '-lit a - b', '-lit "" ',
        '-lit "a" ', '-lit \\-go x', '-lit \\', '-go "-lit"', '-go -5', '-go -', '-go -x', '-lit a,b', '-go a,b',
    ],
    'FOrce/S FOrmat/S FO Rest/L': ['-fo x', '-for', '-forc', '-force', '-form', '-f', '-fo', '-forced', '-force -form a', 'x -fo y', '-nofo x', '-nofor', '-noforc', 'a -for b'],
}  # fmt: skip

BAD_KEYS = """ |/S|a//|a/|a/X|a/S/S|a/I/C|a/S/I|a/E-|a/E-mod/K|a/K/E-mod|a/E/K-mod|a/=|a/=x|a/=3|a/=0|a/0|a/0[x]|a/10000|a/10001|a/99999999999|a/3/4|a/?/3
    |a/=?|a/3x|a/="3" b|a/="3"|a/"3"|a/'3' b|a/=/3|a[|a[x|a[x,|a[x]b|a[]|a[ ]|a[,x]|a[x y]|a[x  ,  y]|a/2[x,y,z]|a/=2[x,y]|a/S[x]|a/R[x]|a/L[x]|a/R/3|a/3/R|a/L/3|a/I[x]|a/B[true]
    |a/B[truth]|a/C[-1]|a/I[-1]|a/E[Hello-mod]|a/E[nosuch]|a/E/?[*]|a/E/2[*]|"a b"|"a|'a'/S|a b|a,b|a ,, b|a\tb|a:b|a;b|a\\|a\\ b/S|\\a|a=b|=a|a=|=|a==b|a=b=c/S|aB=cD|a[\\]]|a["]"]
    |a[""]|a/A[x]|a/A|a/A/S|a/P|a/P[x]|a/N/3|a/a|a/s/k|a/E-toolong[Hello]|a/E'-mod'|a /S|a/ S|a ,b|, a|,|/""".replace('\n    ', '').split('|')  # fmt: skip


def one_set(g, keys, texts, x):
    """Each text in turn, with everything about the arguments that it gives."""
    names = names_of(keys)
    for text in texts:
        handle = decode(g, keys, text, x)
        if handle is None:
            continue
        for name in names:
            ask(g, handle, name, x=x)
        r = g(f'DecodeArg_{x}DecodeEnd', handle)
    show_error(g)


def bad_keys(g, keys):
    for text in ('', '-a x y', '-b 1'):
        handle = decode(g, keys, text)
        if handle is not None:
            for name in ('a', 'b'):
                ask(g, handle, name, (1, 2, 3))
            g('DecodeArg_DecodeEnd', handle)


def bad_calls(g):
    """Wrong names, indexes and types, small arrays, and arguments that aren't."""
    keys = 'Text File/?/E-mod Int/I Card/C Bool/B State/S Rest/R'
    handle = decode(g, keys, 'word *,nosuch 5 6 true more')
    for x in ('', 'X'):
        length = () if x else (LENGTH,)
        for name in (
            'text',
            'T',
            'zz',
            '',
            'notext',
            'file',
            'int',
            'card',
            'bool',
            'state',
            'rest',
            't e',
            'x' * 40,
            'x' * 42,
            'x' * 60,
        ):
            for h in (handle, NIL, BUF):
                ask(g, h, name, (0, 1, 99, 0xFFFFFFFF), x)
                g(f'DecodeArg_{x}GetFileArg', OUTPUT, 256, *length, INFORMATION, *string(g, name, NAME), 1, h)  # fmt: skip
                show_error(g)
        for i in range(12):
            g(f'DecodeArg_{x}GetFileArg', OUTPUT, 256, *length, INFORMATION, *string(g, 'file', NAME), i, handle)  # fmt: skip
            show_error(g)
        for size in (0, 1, 3, 4, 5):
            g(
                f'DecodeArg_{x}GetStringArg',
                OUTPUT,
                size,
                *length,
                *string(g, 'text', NAME),
                1,
                handle,
            )
        for extra in (0, 3):
            g(f'DecodeArg_{x}GetStringArg', OUTPUT, 9, *length, *string(g, 'text', NAME, extra), 1, handle)  # fmt: skip
    empty = decode(g, 'text', '""')
    g('DecodeArg_GetStringArg', OUTPUT, 0, LENGTH, *string(g, 'text', NAME), 1, empty)
    g('DecodeArg_DecodeEnd', handle)
    for h in (handle, NIL, BUF):
        g('DecodeArg_DecodeEnd', h)
        g('DecodeArg_XDecodeEnd', h)


def full(g, left):
    """There is little room in the heap. With more, Acorn's code goes on to write a string at address 0."""
    g('Store_SetHeapEnd', g.words(g.sb + calls_original.HEAP_END, 1)[0] + left)
    decode(g, 'a', 'x')
    decode(g, 'a', 'x')


def long_words(g):
    for n in (254, 255, 256, 257):
        for text in ('x' * n, '"' + 'x' * n + '"', '-' + 'x' * n, '-r ' + 'x' * n, '-e ' + 'x' * n):
            handle = decode(g, 'a e/E/K-mod r/K/R', text)
            if handle is not None:
                ask(g, handle, 'a')
                ask(g, handle, 'r')
                g('DecodeArg_DecodeEnd', handle)
        decode(g, 'k' * n, '-' + 'k' * n)


LINES = """plain text|<text>|a <text> b|  <text>  |<text><text>|x<text>y|<file>|<-file>|<files>|<-files>|<-text>|< text >|< -file >|<text more>|<int> <card> <bool>|<state>|<state2>
    |<lit>|<named>|<named2>|<named3>|<neg>|<glob>|<-glob>|<nosuch>|<text|<|<>|>|<<text>>|\\<text>|a\\ b|a\\|it's <text>|"<text>"|'a <text>|<"text">|<'text>|<text>,<int>|,,|a,b
    |<empty>|<long>|<long><long>|<wrong>|x <wrong> y|<none>|<TEXT>|<te>|<alias>|a\\\\b|<text\\>|\t<text>\t|<\ttext>|<\\ text>|<lmany>|<default>|<many>|<rest>|<->|<- file>|<notext>""".replace('\n    ', '').split('|')  # fmt: skip
SUBSTITUTE_KEYS = """TExt File/E/K-mod FILES/E/K/? Int/I/K Card/C/K Bool/B/K STATE/S State2/S Lit/L/K NAMED/P NAMED2=other/P NAMED3/P
    neg/N/C wrong/C/K None/K Alias=long/K many/?/K[x,y,z] LMany/L/K/3 DEFAult/P[usual] Rest/R""".replace('\n    ', ' ')  # fmt: skip
SUBSTITUTE_TEXT = """"a word" -file Hello -files ???,a -int -5 -card 7 -bool TRUE -state2 -lit some text -named 5 -named2 -neg 6 -wrong x
    -alias q -many 1,2 -lmany one -lmany two the rest""".replace('\n    ', ' ')


def substitute(g, lines, x):
    given = decode(g, SUBSTITUTE_KEYS, SUBSTITUTE_TEXT)
    fewer = decode(g, SUBSTITUTE_KEYS, '-state -noneg -nonamed "a"')
    length = () if x else (LENGTH,)
    if given is None or fewer is None:
        return
    for line in lines:
        for handle in (given, fewer, NIL, BUF):
            for size in (500, 256, 20, 7, 1, 0) if handle == given else (500,):
                g(f'DecodeArg_{x}Substitute', OUTPUT, size, *length, *string(g, line, TEXT), handle)
                show_error(g)
    for handle in (given, fewer):
        g('DecodeArg_DecodeEnd', handle)


# ---- Program ----


def wants(g):
    handles = [
        decode(g, 'Confirm/S Force/S Abandon/S Verbose/N/K/C[2] Help/S Identify/S', text)
        for text in ('', '-confirm -noforce -abandon', '-noconfirm -verbose', '-verbose 7', '-noverbose', '-verbose x',
                     '-help -identify')
    ]  # fmt: skip
    for verbosity in ('', '5', 'x', '16_F', '1' * 40):
        error_original.set_global(g, 'Program$Verbosity', verbosity)
        for h in (*handles, NIL):
            g('Program_VerbosityRequired', h)
        g('Program_Verbosity')
    for h in (*handles, NIL):
        for name in ('Confirm', 'Force', 'abandon', 'other', 'x' * 33):
            for otherwise in (0, 1, 7):
                g('Program_SwitchRequired', *string(g, name, NAME), h, otherwise)
        for error in (0, 1, 0xF0E0EE1F, 0xF0E0EE20, 0xF0E0EE15, 0xF0E0EE16, 0x10E0EE1F, 0xF0303E05):
            g('Program_HelpRequired', h, error)
            g('Program_IdentifyRequired', h, error)
    for name, value in (('Help', 'true'), ('Identify', 'true'), ('Help', 'false')):
        error_original.set_global(g, 'Program$' + name, value)
        for h in (handles[0], handles[-1], NIL):
            g('Program_HelpRequired', h, 0)
            g('Program_IdentifyRequired', h, 0)
    for text in ('', 'some text'):
        at = string(g, text, TEXT)
        g.set_program((at[0], len(text)), (at[0] + 1, max(len(text) - 1, 0)))
        for size in (0, 1, 8, 9, 10):
            g('Program_Arguments', OUTPUT, size)
            g('Program_FileName', OUTPUT, size)


ARGUMENTS = """|x|x -help|-help|-help -identify|-identify x|-zz|-zz -help|-zz -identify|-zz help identify|x -error vdu:|x -error nosuch:|x -error null: -identify|x -control kb:
    |x -control nosuch:|x -input null:|x -input nosuch:|x -output null:|x -output nosuch:|x null: -output null:|x -from null:|x -to null:|x -err null: -cont null: -in null: -out null: -v 5
    |-error nosuch: -help|x -input null: -output nosuch: -identify|x -output null: -help|x -noverbose|a b c d|x -error|x "|-identify -zz -error null:""".replace('\n    ', '').split('|')  # fmt: skip


def argument_init(g, text, keys, x, kinds=((0, 0), (1, 1))):
    g('IO_SelectUpdate', g('IO_FindUpdate', *string(g, 'tt:')))
    g('IO_SetErrorStream', g('IO_FindOutput', *string(g, 'vdu:')))
    g('Handler_Initialise', 100)
    g('Handler_PushEnvironment')
    name = string(g, 'Prog', NAME)
    identity = string(g, 'version 1', NAME + 0x20)
    at = string(g, text, TEXT)
    g.set_program((name[0], 4), (at[0], len(text)))
    variable = () if x else (VAR,)
    for with_input, with_output in kinds:
        g.poke(VAR, struct.pack('<I', NIL))
        r = g(f'DecodeArg_{x}ArgumentInit', *variable, *string(g, keys), with_input, with_output, *identity, HELP)  # fmt: skip
        for n in ('Input', 'Output', 'Control', 'Error'):
            g(f'IO_{n}Stream')
        g('IO_SetErrorStream', g('IO_FindOutput', *string(g, 'vdu:')))
        if r is not None:
            handle = r if x else g.words(VAR, 1)[0]
            for name in ('text', 'verbose'):
                ask(g, handle, name)
            g('DecodeArg_DecodeEnd', handle)


def stopping(g, has_program):
    g('Handler_Initialise', 100)
    if has_program:
        g('Handler_PushEnvironment')
    g('Program_Stop', 5)
    g('Program_Stop', 0xF0303E05)


# ---- By chance ----

OPTIONS = [''] * 4 + '/K /S /P /N /A /I /C /B /E /E-mod /L /R /? /3 /=2 [5] [a,b]'.split()
WORDS = [
    '5',
    '-5',
    'a',
    'Hello',
    '*',
    'true',
    '"q r"',
    "'",
    '"',
    '\\',
    '\\-',
    'x-y',
    ',',
    ' ',
    ' ',
    ' , ',
    '-',
    '- ',
]


def by_chance(g, rnd):
    names = ['Alpha', 'ALPine', 'Beta=Gamma', 'delta', 'NOte', 'Te']
    for _ in range(12):
        chosen = rnd.sample(names, rnd.randrange(1, 5))
        keys = ' '.join(n + ''.join(rnd.sample(OPTIONS, rnd.randrange(3))) for n in chosen)
        for _ in range(3):
            text = ''
            for _ in range(rnd.randrange(7)):
                name = rnd.choice(chosen).partition('=')[0]
                word = rnd.choice(
                    [f'-{name}', f'-no{name}', f'-{name[: rnd.randrange(1, 6)]}', *WORDS, *WORDS]
                )
                text += word + rnd.choice((' ', ' ', ' ', ',', ''))
            handle = decode(g, keys, text)
            if handle is None:
                continue
            for name in chosen:
                ask(g, handle, name.partition('=')[0], (1,))
                g('DecodeArg_Substitute', OUTPUT, 200, LENGTH,
                  *string(g, f'{rnd.choice(WORDS)}<{rnd.choice(("", "", "-"))}{name.partition("=")[0]}>', TEXT), handle)  # fmt: skip
            g('DecodeArg_DecodeEnd', handle)


def each(items, f):
    for item in items:
        f(item)


def in_groups(items, n):
    return [items[i : i + n] for i in range(0, len(items), n)]


def by_hand(g):
    for keys, texts in KEYS.items():
        for x in ('', 'X'):
            for few in in_groups(texts if not x else texts[::4], 12):
                session(g, one_set, g, keys, few, x)
    for few in in_groups(BAD_KEYS, 3):
        session(g, each, few, lambda keys: bad_keys(g, keys))
    session(g, bad_calls, g)
    session(g, long_words, g)
    for left in (0, 60, 100):
        session(g, full, g, left)
    for few in in_groups(LINES, 4):
        for x in ('', 'X'):
            session(g, substitute, g, few, x)
    session(g, wants, g)
    session(g, stopping, g, True)
    session(g, stopping, g, False)
    for text in ARGUMENTS:
        for x in ('', 'X'):
            session(g, argument_init, g, text, 'Text', x)
    for keys in ('Text/', '', 'Text/A Help'):
        session(g, argument_init, g, 'x -help', keys, '')
    session(g, argument_init, g, 'x', 'Text', '', ((1, 0), (0, 1)))


STOPS = (
    file_original.STOPS
    | handler_original.STOPS
    | dict.fromkeys(AFTER_ERROR, 'after error')
    | {
        0xE82C: 'get value',
        0xE983: 'no word',
        0xF070: 'add value',
        CALL_HELP: 'call help',
    }
)
for a in [a for a, n in STOPS.items() if n in ('information', 'load', 'check')]:
    del STOPS[a]  # these are Acorn's again


def one_part(arguments, part, parts):
    with acorn(arguments[0], STOPS) as p:
        p.limit = 5
        p.writable = {f'R{i}' for i in range(8)} | {'FP', 'SP', 'SB', 'MOD', 'PC', 'PSR'}
        g = DecodeRig(p, part, parts)
        start_modules(p)
        p.call(21, 0x6D8A)
        p.call(35, 0x10617)
        p.call(37, 0x1152B)
        by_hand(g)
        for i in range(34):
            session(g, by_chance, g, random.Random(1984 + i))
        calls_original.start(g)
    return g.lines


def main():
    started = time.time()
    path, lines = error_original.run_parts(__file__, one_part, 2)
    name = 'decode_original.py'
    error_original.write_calls(path, 'decode_calls', name, lines)
    names = ['PROGRAM', *DECODE, 'DECODE_END']
    error_original.write_names(path.with_name('decode_names.h'), name, 'P_HANDLER_END', names)
    error_original.report(lines, started, DECODE)


if __name__ == '__main__':
    main()
