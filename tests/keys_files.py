"""Type the commands for files at the x86 kernel in QEMU, and check the text on its screen.

usage: keys_files.py KERNEL OUTPUT_FOLDER

There are three discs: an ADFS one, a FAT one, and a folder of this computer, which QEMU shows as a FAT disc. In the
end disc_tool, in the same folder, says what is on them.
"""

import pathlib
import shutil
import subprocess
import sys

from typist import Typist

kernel, folder = sys.argv[1], pathlib.Path(sys.argv[2]).resolve()
sys.path.insert(0, str(pathlib.Path(__file__).parent / 'disc'))
import blank

discs = folder / 'discs'
shutil.rmtree(discs, ignore_errors=True)
(discs / 'shared/A Folder').mkdir(parents=True)
(discs / 'shared/A Folder/Hello from outside.txt').write_text('This is on the real computer\n')
(discs / 'shared/notes.text').write_bytes(b'notes\n')
(discs / 'adfs.dat').write_bytes(blank.adfs(4096))
(discs / 'fat.img').write_bytes(blank.fat16())
drives = [
    f'file={discs / "adfs.dat"},format=raw',
    f'file={discs / "fat.img"},format=raw',
    f'file=fat:rw:{discs / "shared"},format=raw',
]

with Typist(kernel, drives) as t:
    type_, wait, last_matches, clear = t.type, t.wait, t.last_matches, t.clear
    wait('the prompt', t.last('->'), 20)
    type_('clock 29 feb 88 00:00:00\n')
    clear()
    type_('discs\ncd host::1.$\ndir\ndir $.a!folder\ncat $.AFOLDE!1.HELLOF!1-TXT\n')
    wait(
        'a folder of the computer',
        last_matches(
            '-> discs',
            'ADFS',
            'FAT16',
            'FAT16',
            r'-> cd host::1\.\$',
            r'host::1\.\$',
            '-> dir',
            'AFOLDE!1  directory',
            r'notes-text  6  20\d\d-\d\d-\d\d \d\d:\d\d',
            r'-> dir \$\.a!folder',
            r"File: Directory 'host:\$\.a!folder' not found  16_[89A-D]0F0FE09",
            r'-> cat \$\.AFOLDE!1\.HELLOF!1-TXT',
            'This is on the real computer',
            '->',
        ),
    )
    clear()
    type_(
        'cd adfs:$\nsave Hello-text some text\nmkdir Dir\ncopy *-text dir.*-copy\ncopy hello-text plain\ndir\n'
    )
    wait(
        'an ADFS disc',
        last_matches(
            '-> dir',
            'Dir  directory',
            r'Hello-text  9  1988-02-29 00:\d\d',
            r'plain  9  1988-02-29 00:\d\d',
            '->',
        ),
    )
    type_('cd dir\ndir ^...*-*\ncat hello-COPY\n')
    wait(
        'patterns',
        last_matches(
            '-> cd dir',
            r'adfs::0\.\$\.dir',
            r'-> dir \^\.\.\.\*-\*',
            r'\^\.Hello-text  9  1988-02-29 00:\d\d',
            r'\^\.Dir\.Hello-copy  9  1988-02-29 00:\d\d',
            '-> cat hello-COPY',
            'some text->',
        ),
    )
    clear()
    type_(
        'copy hello-copy host::0.$.Long/name-text\nrename $.plain $.new-name\ndelete $._text\ndelete $.dir\ncd $\ndelete $.dir\ndir host::0.$\n'
    )
    wait(
        'FAT and errors',
        last_matches(
            '-> copy hello-copy host:.*',
            '-> rename .*',
            r'-> delete \$\._text',
            r"File: File name '\$\._text' is illegal  16_[89A-D]0F0FE0B",
            r'-> delete \$\.dir',
            r"File: Can't delete component of current working directory path  16_F0F0FE26",
            r'-> cd \$',
            r'adfs::0\.\$',
            r'-> delete \$\.dir',
            r"File: Directory '\$\.dir' is not empty  16_[89A-D]0F0FE1C",
            r'-> dir host::0\.\$',
            r'Long/name-text  9  1988-02-29 00:\d\d',
            '->',
        ),
    )
    clear()
    type_('delete dir.hello-copy\ncat dir.hello-copy\ndir ...\n')
    wait(
        'a file that has gone',
        last_matches(
            '-> delete dir.hello-copy',
            '-> cat dir.hello-copy',
            r"File: File 'dir.hello-copy' not found  16_[89A-D]0F0FE03",
            r'-> dir \.\.\.',
            'Dir  directory',
            r'Hello-text  9  1988-02-29 00:\d\d',
            r'new-name  9  1988-02-29 00:\d\d',
            '->',
        ),
    )
    clear()
    type_(
        'save log-txt one\nappend log-txt two\nappend log-txt three\ntype log-txt\ntype adfs:$.dir\ntype nosuch\n'
    )
    wait(
        'streams on files',
        last_matches(
            '-> type log-txt',
            'onetwo',
            'three',
            r'-> type adfs:\$\.dir',
            r"File: Object '\$\.dir' is not a file  16_[89A-D]0F0FE1D",
            '-> type nosuch',
            r"File: File 'nosuch' not found  16_[89A-D]0F0FE03",
            '->',
        ),
    )
    type_(
        'type host::1.$.afolde!1.hellof!1-txt\ncopy log-txt host::0.$.log-txt\ndelete log-txt\ntype host::0.$.log-txt\n'
    )
    wait(
        "a stream on the computer's own file",
        last_matches(
            '-> type host::1.*',
            'This is on the real computer',
            '-> copy .*',
            '-> delete log-txt',
            '-> type host::0.*',
            'onetwo',
            'three',
            '->',
        ),
    )
    type_('delete host::0.$.log-txt\n')
    clear()
    type_('copy h*-tex? b*-tes?\ndir b*\ndelete bello-test\n')
    wait(
        "a '?' after a '*'",
        last_matches(
            r'-> copy h\*-tex\? b\*-tes\?',
            r'-> dir b\*',
            r'bello-test  9  1988-02-29 00:\d\d',
            '-> delete bello-test',
            '->',
        ),
    )


def disc_has(image, *want):
    """What is on a disc now, as disc_tool on this computer sees it."""
    t.checks += 1
    done = subprocess.run(
        [str(folder / 'disc_tool'), str(discs / image)], input=b'tree\n', capture_output=True
    )
    found = [
        line.split('\t')[0] for line in done.stdout.decode('latin1').splitlines() if '\t' in line
    ]
    if found != list(want):
        t.bad += 1
        print('FAILED:', image, 'has', found)


disc_has('adfs.dat', '$.Dir', '$._name', '$._name.new', '$._text', '$._text.Hello')
disc_has('fat.img', '$.Long/name/text')

t.report()
