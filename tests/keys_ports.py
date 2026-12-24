"""Use the printer and the serial port from the small prompt, in the x86 kernel in QEMU.

usage: keys_ports.py KERNEL OUTPUT_FOLDER

QEMU's parallel port writes to a file, and its second serial port is a socket, with this program at the other end. A
Raspberry Pi has no parallel port.
"""

import pathlib
import socket
import sys

from typist import PI, Typist

kernel, folder = sys.argv[1], pathlib.Path(sys.argv[2]).resolve()
printed = folder / 'printed.bin'
printed.unlink(missing_ok=True)
listener = socket.create_server(('127.0.0.1', 0))
serial = f'tcp:127.0.0.1:{listener.getsockname()[1]}'

options = ['-serial', serial] + ([] if PI else ['-parallel', f'file:{printed.as_posix()}'])
with Typist(kernel, options=options) as t:
    wait, last = t.wait, t.last
    line, _ = listener.accept()
    line.settimeout(0.05)
    sent = b''

    def has_sent(want):
        """Has it sent these bytes, and no others, since the last time?"""

        def f():
            global sent
            try:
                sent += line.recv(100)
            except TimeoutError:
                pass
            return sent == want

        return f

    wait('the prompt', last('->'), 20)
    # The program that copies a file sets its date too, and a printer has none.
    t.type('save store:a to~tthe printer\ncopy store:a lp:\n')
    wait('the error', last('IO: Illegal operation  16_F0303E05', '->'))
    wait('printed', lambda: PI or printed.read_bytes() == b'to~tthe printer')
    t.type('append rs423: hello\n')
    wait('sent', has_sent(b'hello\n'))
    t.type('type rs423:\n')
    wait('reading the port', last('-> type rs423:'))
    line.sendall(b'from afar\r\nxyz')
    wait('arrived', last('-> type rs423:', 'from afar', 'xyz'))
    t.report()
