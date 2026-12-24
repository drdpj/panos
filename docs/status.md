# What is converted

This lists each part, and how it was checked against Acorn's code. "Module" is a module of Acorn's program: [the original program](original.md#modules) has a table of them. [Converting a module](converting.md) says how the recordings are made. What was odd in each is in [the findings](findings.md).

## Acorn's modules

- **`Convert`** (module 36, 1,156 bytes). It gives the same results as Acorn's code in 1,466 test calls.
- **The console driver** (module 47): line editing, tabs, and the raw keyboard and screen. The core gives the same results as Acorn's code in 249 scripted sessions. Its devices and streams are tested with `IO`.
- **`IO`** (modules 34 and 40), the null device (46), and the parts of the device module (23) that take names apart, replace aliases and keep the tab stops. They do the same as Acorn's code in 21,194 recorded steps, in 177 sessions.
- **`Error`** (module 4) and **`GlobalString`** (module 25). They do the same as Acorn's code in 10,210 recorded steps, in 111 sessions, with the texts from Acorn's own `!PError`.
- **`TimeAndDate`** (module 7). It goes on to 2099, where the original stops at 1999. A [patch for the original](../patches/README.md) makes the same change, and the C does the same as the patched Panos in 11,019 recorded steps, in 63 sessions. Before the change, the C did the same as the original in 7,659 steps.
- **`String`** (module 9), **`Store`**, the heap (modules 11 and 55), and **`Debug`** (modules 12 and 13, without the list of procedures on the stack). They do the same as Acorn's code in 8,147 recorded steps, nearly all of them calls, in 180 sessions. After each step every byte of the 16 KB that they work in is the same, by its CRC.
- **`File`** (modules 21 and 54) and **`Wild`** (49), which matches names with `*` and `?`, with the lists and sorting that they use (50 and 51). They do the same as Acorn's code in 43,602 recorded steps, in 442 sessions. The part that keeps extensions on DFS discs is left out.
- **Streams on files** (module 31, and parts of 23 and 24): the buffer, and reading, writing and moving about in a file that is open. They do the same as Acorn's code in 22,686 recorded steps, in 328 sessions.
- **`Handler`** (modules 32, 33 and 28): errors that are signalled, reports of errors, and events. They do the same as Acorn's code in 26,626 recorded steps, in 327 sessions. What runs programs (module 29) is written afresh for each machine, behind `panos/programs.h`.
- **`DecodeArg`** (modules 35 and 41), which works out a program's arguments. It does the same as Acorn's code in 36,137 recorded steps, in 211 sessions. The parts of `Program` that it uses are recorded with it.
- **`Command`** (module 39), which is Panos's own prompt, with its built-in commands, aliases and command files. It does the same as Acorn's code in 16,619 recorded steps, in 129 sessions.
- **`Program`** (module 37), which finds and runs programs, and **`Random`** (38). They do the same as Acorn's code in 15,113 recorded steps, in 117 sessions.
- **`Loader`** (module 19), which loads relocatable images and links them to Panos. It does the same as Acorn's code in 56,953 recorded steps, in 1,091 sessions, with images made for the tests. It also loads 36 of Acorn's own programs, such as the Modula-2 compiler and Lisp, and leaves every byte of memory as Acorn's does.
- **The device `store:`** (module 48), which keeps files and directories in memory. It does the same as Acorn's code in 60,405 recorded steps, in 626 sessions.
- **The devices `lp:`, `rawlp:`, `printer:` and `rs423:`** (modules 43 and 44), which are the BBC Micro's printer and serial port. They do the same as Acorn's code in 5,583 recorded steps, in 123 sessions. Printers on an Econet network (42) are left out.
- **`Dump`** (module 53), which writes a program's memory to a file for a debugger. It is recorded with `Loader`.

## What takes the place of the BBC Micro and the 32016

These aren't converted from Acorn's Panos.

- **Discs** (`disc/`). Acorn's Panos left files to the BBC Micro. Each kind of disc has the same interface, `disc/filing.h`. See [Discs](discs.md):
  - **ADFS**, with the old map. The rules come from Daniel Jameson's [AcornDiskWrangler](https://github.com/drdpj/AcornDiskWrangler).
  - **FAT12, FAT16 and FAT32**, with long names and partitions. QEMU can show a folder of the computer it runs on as a FAT disc.
  - **The devices `adfs:` and `host:`**, which connect `File` to the discs. They take the place of Acorn's module 24.
- **What the BBC Micro did** (`io/`): the keyboard, the screen in all 8 modes with graphics and teletext, sound, the printer and the serial port. See [The BBC Micro's side](bbc.md).
- **An x86 kernel.** It starts in QEMU at Panos's own prompt, and obeys all of `!Panos` if there is one on the first disc. Only `x86/` is about the PC, so another machine needs only [another folder like it](machines.md#another-machine).
- **A kernel for the Raspberry Pi** 1, Zero, 2 and 3, from the same source, as 32-bit or AArch64 code. Only `pi/` is about the Pi. It passes all the recorded tests in QEMU, but **it has never run on a real Pi**. See [Machines](machines.md#the-raspberry-pi).
- **It runs Acorn's own programs,** which are 32016 code: `Edit`, the C, Pascal, FORTRAN and Modula-2 compilers, the assembler, the linker, Lisp and the utilities. See [Running programs](running-programs.md), and [PROGRAMS.md](../PROGRAMS.md) for how such programs are made.
  - **The interpreter** (`cpu/`) gives the same results as the 32016 in Beebium for 15,000 random instructions, and did for 80,000 before that.
  - **What programs can call** (`programs/`): all of Panos's public procedures.

## What is left out

**That is all of Panos,** but for these parts. They are only about hardware that isn't here:

- Module 24, which asks the BBC Micro for files, and 29, which runs programs. `disc/` and `programs/` do their work.
- Printers on an Econet network, and the clock of a Master.
- The way that extensions are kept on DFS discs, which have no directories.
- Debug's list of the procedures on the stack.
