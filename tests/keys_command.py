"""Type at Panos's own prompt, in the x86 kernel in QEMU, and check the text on its screen.

usage: keys_command.py KERNEL OUTPUT_FOLDER

There is one disc, an ADFS one with nothing on it. The programs are those in the kernel, in the device "pc:".
"""

import pathlib
import sys

from typist import FAULT, PI, Typist

kernel, folder = sys.argv[1], pathlib.Path(sys.argv[2]).resolve()
sys.path.insert(0, str(pathlib.Path(__file__).parent / 'disc'))
import blank

disc = folder / 'command.dat'
disc.write_bytes(blank.adfs(4096))

with Typist(kernel, [f'file={disc},format=raw'], words='') as t:
    type_, wait, last, last_matches, rows = t.type, t.wait, t.last, t.last_matches, t.rows

    def clear():
        type_('vdu 12\n')
        wait('clear', lambda: [r for r in rows() if r] == ['->'])

    wait('the prompt', last('->'), 20)
    if PI:
        type_('clock 23 dec 26 12:34:00\n')
    clear()
    type_('.pwd\n.set who Panos\n.echo hello <who>\n.echo a~\nb "c d"\n.delete who\n.echo <who>\n')
    wait(
        'built-in commands',
        last(
            '-> .pwd',
            'adfs::0.$',
            '-> .set who Panos',
            '-> .echo hello <who>',
            'hello Panos',
            '-> .echo a~',
            'b "c d"',
            'ab "c d"',
            '-> .delete who',
            '-> .echo <who>',
            '<who>',
            '->',
        ),
    )
    clear()
    type_('.nothing\nnosuch a b\ncrash\n')
    wait(
        'errors',
        last_matches(
            '-> .nothing',
            r"\+\+\+ '\.nothing' is not a known built-in command",
            r'\+\+\+ Detected by module Command',
            '-> nosuch a b',
            r'\+\+\+ nosuch not found',
            r'\+\+\+ Detected by module Control',
            '-> crash',
            rf'\*\*\* Exception: {FAULT} trap',
            r'\*\*\* Detecting facility: 32000',
            'Registers .*',
            *['.*'] * 7,
            'Executing at PC: .*',
            '->',
        ),
    )
    clear()
    type_('.set CLI$Echo false\n.set Alias$list pc:dir\nsave job-cmd $\n')
    type_(
        'append job-cmd  .key From/A,Count/C[2] LOUD/S\nappend job-cmd $ .echo <from>: <count> <loud>\n'
    )
    type_('save twice-cmd $ job <arguments>\nlist\n')
    wait(
        'files, by an alias',
        last_matches('-> list', r'job-cmd  \d+  .*', r'twice-cmd  \d+  .*', '->'),
    )
    clear()
    type_('job a\njob b 5 -loud\ntwice c\njob\n.set CLI$Echo true\njob d\n')
    wait(
        'command files',
        last(
            '-> job a',
            'a: 2',
            '-> job b 5 -loud',
            'b: 5 -LOUD',
            '-> twice c',
            'c: 2',
            '-> job',
            "+++ Argument '-From' needs a parameter",
            '+++ Detected by module Parameter',
            '-> .set CLI$Echo true',
            '-> job d',
            '$ .echo d: 2',
            'd: 2',
            "[[[ End of command file '@.job-cmd' ]]]",
            '->',
        ),
    )
    clear()
    type_(
        '.set CLI$Echo false\n.cache job-cmd,twice-cmd both-cmd\n.cache twice-cmd\nsave store:x some text\n'
    )
    type_('delete twice-cmd\nstore:twice d\ntype store:x\npc:dir store:\n')
    wait(
        'files in the store',
        last_matches(
            '-> store:twice d',
            'd: 2',
            '-> type store:x',
            'some text-> pc:dir store:',
            r'both-cmd  \d+  .*',
            r'twice-cmd  \d+  .*',
            r'x  \d+  .*',
            '->',
        ),
    )
    clear()
    type_('save $.!Panos- $ .set CLI$Prompt "* "\n.quit\n')
    wait('the file that Panos starts with', last('-> .quit', '*'))
    type_('.set CLI$Prompt "-> "\nsigna')
    t.press('esc')
    wait(
        'Escape',
        last_matches(
            r'\* \.set CLI\$Prompt "-> "',
            r'-> signa\+\+\+ Escape',
            r'\+\+\+ Detected by module IO',
            '->',
        ),
    )

t.report()
