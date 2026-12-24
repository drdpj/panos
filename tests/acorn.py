"""Panos 1.40 in Beebium: load the whole image into the 32016's memory, and call its procedures there through CXPD.
Needs BEEBIUM_SRC and BEEBIUM_SERVER, as the Pandora tests do."""

import contextlib, os, pathlib, struct, sys, time

H = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(H.parent))
sys.path.insert(0, str(H))
from rif import Rif

R = pathlib.Path(os.environ['BEEBIUM_SRC']) / 'clients/beebium-python-client/tests/ns32016'
sys.path.insert(0, str(R))
sys.path.insert(0, str(R.parent))
import ns32016_host as host
from beebium.client.screen import read_mode7_screen

BASE, MODS, STUB, DESC, STACK = 0x20000, 0x8000, 0x4000, 0x4100, 0x70000


class Acorn:
    def __init__(s, r, b, stops):
        s.r, s.b = r, b
        s.limit = None
        s.hooks = {}  # name of a stop: function that deals with it, and the call goes on
        s.c = b.connect_coprocessor()
        s.bus = s.c.memory.region('ram').bus
        b.debugger.ensure_stopped()
        s.c.debugger.ensure_stopped()
        m = bytearray(r.mem)
        for a, mode in r.reloc_at.items():
            v = r.u32(a)
            if mode == 1:
                v = (v & 0xFFFF0000) | (MODS + 16 * ((v & 0xFFFF) - 1))
            elif mode in (2, 3, 4, 5):
                v += BASE
            struct.pack_into('<I', m, a, v & 0xFFFFFFFF)
        s.image = bytes(m)
        for i in range(0, len(m), 4096):
            s.bus.write(BASE + i, s.image[i : i + 4096])
        s.bus.write(
            MODS,
            b''.join(
                struct.pack('<4I', x['sb'] + BASE, x['link'] + BASE, x['code'] + BASE, 0)
                for x in r.mods
            ),
        )
        s.bus.write(
            STUB,
            bytes.fromhex('7fa8') + (0xC0000000 | DESC).to_bytes(4, 'big') + bytes.fromhex('ea00'),
        )  # CXPD @DESC; BR *
        s.stops = {STUB + 6: 'returned', **{BASE + a: n for a, n in stops.items()}}
        for a in s.stops:
            s.c.debugger.add_breakpoint(a, stop_counterpart=True)

    def call(s, module, at, *args):
        """Call the procedure at an address of the image. The first argument has the lowest address, as at 12(FP)."""
        s.bus.write(STACK, struct.pack(f'<{len(args)}I', *(a & 0xFFFFFFFF for a in args)))
        s.bus.write(
            DESC, struct.pack('<HH', MODS + 16 * (module - 1), at - s.r.mods[module - 1]['code'])
        )
        s.c.cpu.update(PC=STUB, SP=STACK)
        while True:
            how = s._run(at)
            if how not in s.hooks:
                return how, s.regs['R0'] & 0xFFFFFFFF
            s.hooks[how](s)

    def _run(s, at):
        s.b.debugger.run(run_counterpart=True)
        end = time.time() + (s.limit or 10)
        while not s.c.debugger.is_stopped:
            if time.time() > end:
                if s.limit is None:
                    sys.exit(f'{at:X} did not stop')
                s.b.debugger.ensure_stopped()
                s.c.debugger.ensure_stopped()
                s.regs = s.c.cpu.registers
                return 'endless'
        s.b.debugger.ensure_stopped()
        s.regs = g = s.c.cpu.registers
        return s.stops.get(g['PC'], hex(g['PC']))


@contextlib.contextmanager
def acorn(image, stops={}):
    host.configure(os.environ['BEEBIUM_SERVER'], pathlib.Path(os.environ['BEEBIUM_SRC']) / 'roms')
    with host.launch(host.host_args() + host.tube_args()) as b:
        assert b.run_until_or_timeout(
            lambda: any('Pandora' in l for l in read_mode7_screen(b)), emulated_seconds=30
        )
        yield Acorn(Rif(open(image, 'rb').read()), b, stops)
