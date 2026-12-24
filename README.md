# Panos 1.40 in C

Panos is the operating system that Acorn made in the 1980s for the 32016 second processor of the BBC Micro, and for the Cambridge Workstation. This is version 1.40 as portable C, worked out from Acorn's program and tested against it. It needs no other operating system. It starts by itself in an x86 virtual machine or on a Raspberry Pi, and runs Acorn's own programs.

**Not all of this is ours.** The new code has the [MIT licence](LICENSE). Panos, its disc and the characters belong to others: see [NOTICE.md](NOTICE.md).

## Trying it

Get a zip file from the [releases](https://github.com/drdpj/panos/releases), and follow [QUICKSTART.md](QUICKSTART.md). There is one for an emulator on any computer, and one for the memory card of a Raspberry Pi 1, Zero, 2 or 3.

**It has only been run in QEMU.** It hasn't been tried on a real PC or a real Pi.

At Panos's prompt:

- `adfs::0.$.PanosDemos.fourier` draws curves.
- `.swd adfs::0.$.PanosDemos`, then `slide`, shows Acorn's demonstration of the 32016.
- `.help` lists the commands that are built in.

## What works

- **Nearly all of Panos.** Each converted part does the same as Acorn's code in recorded tests.
- **Acorn's own programs**, in an interpreter for the 32016: `Edit`, the compilers, the assembler, the linker, Lisp and the utilities.
- **Native code from Acorn's C and Pascal compilers**, for x86, 32-bit ARM and AArch64. See [Native code](docs/native.md).
- **What the BBC Micro did**: the keyboard, the screen in all 8 modes, sound, the printer and the serial port.
- **Discs**: ADFS with the old map, and FAT12, FAT16 and FAT32.

What is left out is only about hardware that isn't here: printers on an Econet network, the clock of a Master, extensions on DFS discs, and Debug's list of the procedures on the stack. The Pi has no printer port and no clock.

## Building and testing

For x86 you need gcc, Python and QEMU, on Linux or on Windows with MSYS2.

```sh
sh build.sh build        # builds it and runs all the tests, which takes some minutes
cp discs/panos-1.40.dat build/panos.dat
qemu-system-i386 -kernel build/panos-x86.bin -drive file=build/panos.dat,format=raw,if=ide
```

`sh build.sh build build` leaves out the tests, and `sh test.sh build` runs them on what was built.

For the Raspberry Pi you need Clang, lld, Python and QEMU:

```sh
sh build_pi.sh build/pi  # what the memory card needs is then in build/pi/card
sh test_pi.sh build/pi
```

GitHub builds and tests everything on each push to `main`. [Converting and testing](docs/converting.md#on-github) says how, and how a release is made.

**The rules for the code are in [STYLE.md](STYLE.md).** Read them before adding any. `lint.sh` applies the layout and looks for mistakes.

## The folders

| Folder | Has |
|---|---|
| `panos/` | Panos itself, converted from Acorn's program |
| `cpu/` | The interpreter for the 32016 |
| `programs/` | Runs programs in 32016 code, and lets them call Panos |
| `io/` | What the BBC Micro did |
| `native/` | Makes native code from Acorn's compilers, and runs it |
| `disc/` | ADFS and FAT discs |
| `system/` | Starts Panos, on any machine |
| `hardware/` | What the rest needs from a machine |
| `x86/`, `pi/` | The two machines |
| `tests/` | The tests, and the recordings of Acorn's code |
| `examples/` | The first native program |
| `discs/` | A hard disc with Panos 1.40 and its programs |
| `patches/` | A [patch](patches/README.md) that takes Acorn's Panos beyond 1999 |
| `release/`, `.github/` | Make the zip files, and build, test and publish on GitHub |
| `licences/` | The licence of the characters for MODE 7 |

Most of the Python programs beside this file read Acorn's program: see [its tools](docs/original.md#tools).

## More to read

| File | Is about |
|---|---|
| [What is converted](docs/status.md) | Each part, how it was checked, and what is left out |
| [The original program](docs/original.md) | What 1.4 is, how names are found, the tools, and a table of its modules |
| [Converting and testing](docs/converting.md) | How to convert a module, the recordings, the scripts, and GitHub |
| [Found in Acorn's code](docs/findings.md) | Faults and oddities, module by module |
| [Running programs](docs/running-programs.md) | The interpreter, and the comparisons with Acorn's Panos |
| [Native code](docs/native.md) | Compiling C and Pascal to native code, and the I-code between the parts of Acorn's compilers |
| [How Panos programs are made](PROGRAMS.md) | Notes on Acorn's own programs |
| [The BBC Micro's side](docs/bbc.md) | The screen, keyboard, sound and ports, and how the screen was compared |
| [Discs](docs/discs.md) | The files, using discs, and a disc in a file |
| [Machines](docs/machines.md) | The hardware layer, the x86 kernel, the Raspberry Pi, and adding another |
