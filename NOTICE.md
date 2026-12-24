# What is ours, and what isn't

The [MIT licence](LICENSE) covers only what was newly written for this project. It can't, and doesn't, give anyone rights in the work of others.

## Not ours

These are the work of Acorn Computers Ltd, or of others, whoever holds the rights now. They are here because they are interesting history. We don't claim to own them, and we give no licence for them.

| What | Where |
|---|---|
| Panos itself. The C in `panos/`, and parts of `programs/`, was worked out from the program of Acorn's Panos 1.40, with help from Acorn's source of version 0.12, so its design, names and messages are Acorn's | `panos/`, `programs/` |
| How the BBC Micro's operating system, MOS 1.20, draws and answers calls. The C was written after reading its ROM | `io/` |
| How Acorn's Edit works on the BBC Micro. The C does the job of its 6502 code | `io/io_edit.c` |
| The shapes of characters for MODEs 0 to 6, from the ROM of MOS 1.20 | `io/io_shapes.h` |
| The file of error messages, `!PError` | `tests/error_file.h` |
| Pieces of Acorn's programs, and what they did, in the recorded tests | `tests/*_vectors.h` |
| What Acorn's C compiler made of a small program | `examples/first-native/first.icode` |
| A hard disc with Panos 1.40, its compilers and its other programs, which are by Acorn and others | `discs/panos-1.40.dat` |

## Under other licences

| What | Where | Licence |
|---|---|---|
| The shapes of characters for MODE 7, from the source of [RISC OS](https://gitlab.riscosopen.org/RiscOS/Sources/Kernel), Copyright 1996 Acorn Computers Ltd. Changed: moved by one dot, and two characters are as in the SAA5050 chip | `io/io_shapes.h` | [Apache 2.0](licences/Apache-2.0.txt) |

## Thanks

- The code for ADFS and FAT discs is based on [AcornDiskWrangler](https://github.com/drdpj/AcornDiskWrangler) and DiskWranglerCore, by Daniel Jameson. Those have the GPL. Their author has put the parts that are here under the MIT licence too.
- [Beebium](https://github.com/rob-smallshire/beebium), by Robert Smallshire, ran Acorn's code for the tests, and its study of the SAA5050 explains how MODE 7 looks. It has the GPL, and none of its code is here. Its script also made the image of the hard disc, by installing the seven floppies of Panos 1.40 as Acorn's guide says. The scripts that record or list Acorn's code need a copy of it.
- I-code is Peter Robertson's, from the University of Edinburgh. The specification of it that was used here is in [imp-documents](https://github.com/siliconsam/imp-documents), by its keepers. Nothing from that is here.
- The interpreter for the 32016 was written from the [NS32000 Guide](https://github.com/rob-smallshire/ns32000-guide), by Robert Smallshire.

## If something here is yours

Please open an issue, and it will be taken out or replaced.

This project isn't connected with Acorn, or endorsed by anyone who holds its rights. The C was written with help from an AI assistant (Claude).
