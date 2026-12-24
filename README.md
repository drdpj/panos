# Panos 1.40 in C

Panos is the operating system that Acorn made in the 1980s for the 32016 second processor of the BBC Micro, and for the Cambridge Workstation. This is version 1.40 as portable C, worked out from Acorn's program and tested against it. It needs no other operating system. It starts by itself in an x86 virtual machine, and runs Acorn's own programs.

**Not all of this is ours.** The new code has the [MIT licence](LICENSE). Panos, its disc and the characters belong to others: see [NOTICE.md](NOTICE.md).

## Trying it

You need gcc, Python and QEMU, on Linux or on Windows with MSYS2. It has only been run in QEMU.

```sh
sh build.sh build        # builds it and runs all the tests, which takes some minutes
cp discs/panos-1.40.dat build/panos.dat
qemu-system-i386 -kernel build/panos-x86.bin -drive file=build/panos.dat,format=raw,if=ide
```

Then try these at Panos's prompt:

- `adfs::0.$.PanosDemos.fourier` draws curves.
- `.swd adfs::0.$.PanosDemos`, then `slide`, shows Acorn's demonstration of the 32016.
- `.help` lists the commands that are built in.

## What is here

**Done so far:**

- **`Convert`** (module 36, 1,156 bytes). It gives the same results as Acorn's code in 1,466 test calls.
- **The console driver** (module 47): line editing, tabs, and the raw keyboard and screen. The core gives the same results as Acorn's code in 249 scripted sessions. Its devices and streams are tested with `IO`.
- **`IO`** (modules 34 and 40), the null device (46), and the parts of the device module (23) that take names apart, replace aliases and keep the tab stops. They do the same as Acorn's code in 21,194 recorded steps, in 177 sessions.
- **`Error`** (module 4) and **`GlobalString`** (module 25). They do the same as Acorn's code in 10,210 recorded steps, in 111 sessions, with the texts from Acorn's own `!PError`.
- **`TimeAndDate`** (module 7). It goes on to 2099, where the original stops at 1999. A [patch for the original](patches/README.md) makes the same change, and the C does the same as the patched Panos in 11,019 recorded steps, in 63 sessions. Before the change, the C did the same as the original in 7,659 steps.
- **`String`** (module 9), **`Store`**, the heap (modules 11 and 55), and **`Debug`** (modules 12 and 13, without the list of procedures on the stack). They do the same as Acorn's code in 8,147 recorded steps, nearly all of them calls, in 180 sessions. After each step every byte of the 16 KB that they work in is the same, by its CRC.
- **`File`** (modules 21 and 54) and **`Wild`** (49), which matches names with `*` and `?`, with the lists and sorting that they use (50 and 51). They do the same as Acorn's code in 43,602 recorded steps, in 442 sessions. The part that keeps extensions on DFS discs is left out.
- **Streams on files** (module 31, and parts of 23 and 24): the buffer, and reading, writing and moving about in a file that is open. They do the same as Acorn's code in 22,686 recorded steps, in 328 sessions.
- **`Handler`** (modules 32, 33 and 28): errors that are signalled, reports of errors, and events. They do the same as Acorn's code in 26,626 recorded steps, in 327 sessions. What runs programs (module 29) is written afresh for each machine, behind `panos/programs.h`.
- **`DecodeArg`** (modules 35 and 41), which works out a program's arguments. It does the same as Acorn's code in 36,137 recorded steps, in 211 sessions. The parts of `Program` that it uses are recorded with it.
- **`Command`** (module 39), which is Panos's own prompt, with its built-in commands, aliases and command files. It does the same as Acorn's code in 16,619 recorded steps, in 129 sessions.
- **`Program`** (module 37), which finds and runs programs, and **`Random`** (38). They do the same as Acorn's code in 15,113 recorded steps, in 117 sessions.
- **`Loader`** (module 19), which loads relocatable images and links them to Panos. It does the same as Acorn's code in 56,953 recorded steps, in 1,091 sessions, with images made for the tests. It also loads 36 of Acorn's own programs, such as the Modula-2 compiler and Lisp, and leaves every byte of memory as Acorn's does.
- **The device `store:`** (module 48), which keeps files and directories in memory. It does the same as Acorn's code in 60,405 recorded steps, in 626 sessions.
- **Discs** (`disc/`). This isn't converted from Acorn's Panos, which left files to the BBC Micro. Each kind of disc has the same interface, `disc/filing.h`:
  - **ADFS**, with the old map. The rules come from Daniel Jameson's [AcornDiskWrangler](https://github.com/drdpj/AcornDiskWrangler).
  - **FAT12, FAT16 and FAT32**, with long names and partitions. QEMU can show a folder of the computer it runs on as a FAT disc.
  - **The devices `adfs:` and `host:`**, which connect `File` to the discs. They take the place of Acorn's module 24.
- **The devices `lp:`, `rawlp:`, `printer:` and `rs423:`** (modules 43 and 44), which are the BBC Micro's printer and serial port. They do the same as Acorn's code in 5,583 recorded steps, in 123 sessions. Printers on an Econet network (42) are left out.
- **What the BBC Micro did** (`io/`): the keyboard, the screen in all 8 modes with graphics and teletext, sound, the printer and the serial port. See [The BBC Micro's side](#the-bbc-micros-side).
- **An x86 kernel.** It starts in QEMU at Panos's own prompt, and obeys all of `!Panos` if there is one on the first disc. Only `x86/` is about the PC, so another machine needs only [another folder like it](#another-machine).
- **It runs Acorn's own programs,** which are 32016 code: `Edit`, the C, Pascal, FORTRAN and Modula-2 compilers, the assembler, the linker, Lisp and the utilities. See [Running programs](#running-programs), and [PROGRAMS.md](PROGRAMS.md) for how such programs are made.
  - **The interpreter** (`cpu/`) gives the same results as the 32016 in Beebium for 15,000 random instructions, and did for 80,000 before that.
  - **What programs can call** (`programs/`): all of Panos's public procedures.
- **`Dump`** (module 53), which writes a program's memory to a file for a debugger. It is recorded with `Loader`.

**That is all of Panos,** but for these parts. They are only about hardware that isn't here:

- Module 24, which asks the BBC Micro for files, and 29, which runs programs. `disc/` and `programs/` do their work.
- Printers on an Econet network, and the clock of a Master.
- The way that extensions are kept on DFS discs, which have no directories.
- Debug's list of the procedures on the stack.

**The rules for the code are in [STYLE.md](STYLE.md).** Read them before adding any. `lint.sh` applies the layout and looks for mistakes.

## What 1.4 is

- It is compiled Modula-2, with 949 procedures. 0.12 has 614.
- **It is mostly new code.** About 7% closely matches 0.12 (a score of 0.75 or more). But 2 to 3% matches Acorn's Modula-2 compiler and linker just as well, because they share a compiler and a library.
- The public procedures kept their names and arguments, so the 0.12 source still explains what each one is for.
- 1.4 was compiled without array bounds checks. Our build of 0.12 has them, which `match.py` allows for.

## How names are found

Panos holds a table of 284 public procedures, for programs to link to. In 1.4 the addresses in it are false ones:

1. Each lands in a row of `CXP 34` instructions in low memory.
2. The dispatcher, in module 29, works out the procedure's number from the MOD and PC it was called with.
3. The number selects the real address from a table at 17C58.

`names.py` does the same. All 284 lead to an `ENTER` instruction. Private procedures have no names, so they are called `P` and an address.

## Tools

| File | Does |
|---|---|
| `rif.py` | Reads the program file, as Panos's own loader does |
| `names.py` | Finds the public names |
| `procs.py` | Finds every procedure, by following calls and branches |
| `show.py IMAGE MODULE` | Lists a module, with its calls named |
| `match.py A B` | Compares the procedures of two programs |
| `modules.py IMAGE` | Makes the table below |
| `check_map.py`, `check_procs.py` | Check the first three against the linker's map of 0.12: all 614 procedures that begin with `ENTER` are found |

`IMAGE` is `PanData` from the Panos 1.40 disc. The name must contain `14`.

## Converting a module

1. List it with `show.py`, beside the 0.12 source of the same name.
2. Write the C in `panos/`, by the rules in [STYLE.md](STYLE.md).
3. Record what Acorn's code does, in Beebium. `tests/acorn.py` loads the whole of 1.4 into the 32016 and calls the procedures directly. A module's own start must be called first if it fills in tables.
4. Run `lint.sh`, until it finds nothing.
5. `build.sh OUTPUT_FOLDER` builds the C both ways (with `compile.py`, which compiles only what has changed) and runs the tests, then types at the kernel (`tests/keys_*.py`).
6. Break the C on purpose, to see that the tests notice.

| Module | Recorded by | Into | Compared by |
|---|---|---|---|
| `Convert` | `convert_original.py` and `make_c.py`, with the calls in `convert_calls.py` | `convert_vectors.h` | `convert_run.c` |
| Console | `console_original.py` | `console_vectors.h` | `console_run.c` |
| `String`, `Store`, `Debug` | `calls_original.py` | `calls_vectors.h`, `calls_names.h` | `calls_run.c`, `calls_string.c`, `calls_store.c` |
| `Error`, `GlobalString` | `error_original.py`, which also needs `!PError` from the 1.40 disc | `error_vectors.h`, `error_names.h`, `error_file.h` | `calls_run.c`, with `calls_error.c` and `calls_system.c` |
| `TimeAndDate` | `time_original.py`, given the program with `patches/year2000.py` applied | `time_vectors.h`, `time_names.h` | `calls_run.c`, with `calls_time.c` and `calls_system.c` |
| `File`, `Wild` | `file_original.py` | `file_vectors.h`, `file_names.h`, `file_tree.h` | the same, with `calls_file.c`, `calls_file_signal.c` and `calls_tree.c` |
| Streams on files | `stream_original.py` | `stream_vectors.h`, `stream_names.h` | the same, with `calls_open.c` |
| `Handler` | `handler_original.py` | `handler_vectors.h`, `handler_names.h` | the same, with `calls_handler.c` and `calls_programs.c` |
| `DecodeArg`, part of `Program` | `decode_original.py` | `decode_vectors.h`, `decode_names.h` | the same, with `calls_decode.c` |
| `Command` | `command_original.py` | `command_vectors.h`, `command_names.h` | the same, with `calls_command.c` |
| The device `store:` | `store_device_original.py` | `store_device_vectors.h`, `store_device_names.h` | the same, with `calls_store_device.c` |
| Printer, serial port | `port_original.py` | `port_vectors.h`, `port_names.h` | the same, with `port_tests.c` |
| `Loader`, `Dump` | `loader_original.py` | `loader_vectors.h`, `loader_names.h` | the same, with `calls_loader.c` |
| The interpreter | `cpu_original.py` | `cpu_vectors.h` | `cpu_tests.c`, with `cpu_state.c` |
| `Program`, `Random` | `program_original.py` | `program_vectors.h`, `program_names.h` | the same, with `calls_program.c` |
| `IO`, devices | `io_original.py` | `io_vectors.h`, `io_names.h` | the same `calls_run.c`, with `calls_io.c` and `calls_io_signal.c` |

`tests/stand_ins.c` stands in for the procedures that these modules call but that aren't converted yet. It has one file, `!PError`, from `error_file.h`. That file is Acorn's. The tests also put stand-ins in place of three procedures of `File`, one of `Handler` and one of `Command`. `build.sh` gives the real ones other names for that.

## Found in Convert

- Digits above 9 are capitals. 0.12 used small letters.
- `10_16_FF` is accepted, as 255. The check for a second base never works.
- If the string is too short, `IntegerToString` stops the program, but `CardinalToString` returns an error.

## Found in Error and GlobalString

- An error's number says which of the last five pieces of information belongs to it, in bits 28 to 30. So the same error can have different numbers.
- `!PError` has two lines numbered `0404`, so Loader errors 5 to 7 get the wrong message.
- A `%` in a name cuts the message short.
- **`SetGlobalString` loses the old value if there isn't room for the new one.**
- Seven beginnings of names, such as `Context$`, are kept as one character from 128 up. Acorn's code goes past the end of its table for a name that begins with character 135 or more. The C doesn't, and is marked `DIFFERENT:`.
- 0.12 had the texts of messages in its code. 1.4 reads them from a file when it starts, and stops if one line of it is wrong.

## Found in TimeAndDate

- A time stamp has room for about 348 years, but no year after 1999 is accepted.
- Dates from an Econet file server stop at 1996.
- A date with day 0 is accepted.
- On a Master, Panos sets its clock from the Master's, and takes 26 as 1926.

## Found in IO

- A stream's handle is the address of its record in the heap. The record of a closed stream is used again, so an old handle can come to mean a new stream.
- **If there is no room for another stream, `FindInput` and the others open the null stream itself.** It stands for "nothing selected". From then on, reading with nothing selected reads from that device, and gives no error. The code for error 6 can never run.
- `CloseStream` deselects the stream as the input or output, but not as the control or error stream.
- After an error in reading, Escape included, a console stream can't be read again: it gives error 5. It must be opened again.
- `StreamType` gives the last column and row of the text window (79 and 24). `DeviceType` gives fixed numbers, 80 and 24.
- `FullDeviceType` sets ten words. For most devices six of them are whatever was on the stack. The C makes them 0.
- An alias is a global string: `Context$fred` stands for the device `fred:`. Ten can follow one another.

`io_original.py` replaces the machine and the modules that aren't converted. The other devices are not added there, so there is no default device either, except where a session sets one. `calls_device.c` is a device made for the tests.

The drivers' buffers (073AF) are converted with the streams on files.

## Found in File and Wild

- A name without a device needs a device with an empty name to be in the list. Panos adds one when it starts.
- **`FileReplace` overwrites memory if the last `*` of a pattern stands for nothing**, as with `Hello*` and a file `Hello`. The C doesn't, and is marked `DIFFERENT:`.
- A `?` after a `*` gets the wrong character in the new name. The C gets it right.
- A directory read that is stopped by an event never gives back the rest of its list of files.
- On `host:`, capitals matter in a pattern's extension: `*-txt` doesn't find `README-TXT`.
- There is no check for room in the heap while a directory is read.
- An extension has at most 4 characters, and a name with its extension at most 15.

`file_original.py` gives Acorn's code two devices whose driver is in Python: one with directories for extensions, like ADFS, and one without. `calls_tree.c` is the same driver in C.

## Found in the printer and the serial port

- The printer looks for Escape after 20 characters, but does nothing about it. If a tab takes the count past 20, it never looks again.
- A name with a `#`, such as `lp#Spool:`, is for a printer on a network. If the BBC Micro has no network ROM, Panos waits for ever.
- `rs423:` writes a block of characters to the Tube's register itself. The C calls `Machine_WriteChar` instead.

## Found in Command

`panos/command.h` explains the lines, and the global strings that change what happens.

- **1.4 has much more than 0.12**: aliases, `.echo`, `.cache`, `.wait`, `.path` and others are new.
- An alias can have a key string of its own: `.Key From/A,To/A ~ copy <From> <To>`.
- An alias isn't used twice in one line, so `Alias$dir` can use `dir` itself.
- `CLI$Stop` is compared only with the last 9 bits of an error, which are its code.
- In a command file, lines that begin with `.Help` are what `-help` shows.
- **A file name with more than 124 characters after `.obey` hangs Panos.**
- `.nonPanosFS` has `File` take any name, and not look in directories such as `_mod`.

`.singleFloppy`, `.dualFloppy`, `.compatible` and `.procDebug` do nothing here, as they are about the BBC Micro's drives and the 32016.

## Found in Program

- A program runs in an environment of its own: its store, random numbers, streams, event handlers and modules. Each is given back when it ends.
- Its file is `name-cmd` or `name-rif`. Without an extension, `-cmd` is tried first. With any other extension, the first byte says what it is: `$` for a command file, or 80 for an image.
- A name with `$`, `:`, `&` or `@` in it is used as it is. Any other is looked for in the directories of the path. Something else must set the path, with `SetKnownCommandsPath`.
- **`XRun` never returns after a program that ends well**, as its `RETURN` is missing.
- `Execute` uses a result that nothing has set. The C has `DIFFERENT` there.
- Every program begins with the same random numbers, from the seed 17.

## Found in DecodeArg

`panos/decode_arg.h` explains the key strings that say what arguments a program has.

- **A wrong value isn't an error at once.** `DecodeInit` returns how many values are wrong, such as a file that isn't there. The program gets the error when it asks for that value.
- What the user gives replaces the defaults one by one. With `A/3[x,y,z]`, giving `q` leaves `q`, `y` and `z`.
- A name in quotes isn't substituted: `"<name>"` stays as it is.
- An error that isn't about help is changed to one that is, if `-help` or `-identify` is anywhere in the text.
- `Go/K` can be given as `-nogo`, though it has no `/N`. Nothing reads that option.
- `/L` text ends at any `-` that is followed by the name of a keyword, even inside a word.

In four places the original uses something that it never set. The C has `DIFFERENT` there, and `decode_original.py` says what Python does so that the two can still be compared.

## Found in Handler

- An error's number says where its information is kept, in bits 28 to 30. Handler also uses those bits to know whether an error has been reported: it clears them when it has.
- A module's condition handler is in the word before its link table. Two more words before that can give its name and where its code begins.
- **"Cannot resume program" never happens**, as the check for it looks at the wrong flags.
- After a program is called, the status of its events is unknown until it sets each one.
- An event that ends a program is reported as "Fatal event", with its name.

`handler_original.py` plays the programs in Python: modules with link tables in the test memory, and condition handlers that answer from a list. `calls_programs.c` is the same in C.

Not converted: `Signal`, for a program's own errors. It needs the registers of the program that calls it.

## Found in the device `store:`

`panos/store_device.h` explains its paths. Files are in pieces of up to 16 KB, and all of it is lost when Panos stops.

- **A file that is open can be deleted, or replaced by a new one.** The stream goes on using its old store. In one test it read what was in another file.
- **`SBlockRead` never comes back** if a stream that has written to its file reads past the end. The C gives the error for the end, and is marked `DIFFERENT:`.
- **Loading a file that is still being written copies all the store that it has**, which can be far more than there is room for: 384 bytes into 8, in one test. The C doesn't, and is marked `DIFFERENT:`.
- A directory can be moved inside itself. Then nothing can reach it.
- A new directory is locked, so its attributes must be changed before it can be deleted.
- `$.Dir.^` isn't understood, though `Dir.^` is.
- A block that ends just where the file does gives the error for the end, though all of it was read.

The recordings use pieces of 400 bytes, as the tests have little memory.

## Found in the Loader

`panos/loader_private.h` explains the parts of an image.

- **A program can be run although it is only partly linked.** Besides its link tables, an image has a list of other places to relocate. If one of them needs a name that isn't found, the rest are passed over, and the error is lost. The C does the same, and is marked `FAULT:`.
- **A procedure that is used as data gets the wrong address**, because one instruction uses the wrong register. The C gives the right one, and is marked `DIFFERENT:`. None of the 36 programs uses this.
- Naming something in a module whose own name has more than 255 characters overwrites the stack. In the C that is a bad name.
- A procedure whose own name begins with X can't be found by that name, as the X always means the version that signals its errors.
- A program in `store:` is run where it is. Only its constants and variables are copied.
- A program can put its own procedure in place of one of Panos's, for the programs that it runs.
- When Escape has ended a program, its modules aren't told that it is ending. When it ends in another way they are.

`tests/real/real_programs.py` does the check with Acorn's own programs. They have to be given to it, as they aren't here. It takes a few seconds:

```
python tests/real/real_programs.py PanData OUTPUT_FOLDER FOLDER_WITH_PROGRAMS
```

`OUTPUT_FOLDER` is the one that was given to `build.sh`.

## Found in streams on files

- The buffer holds 512 bytes. A file of 1 to 2,048 bytes that is only read is held in the heap whole, and is closed at once.
- **`SBlockRead` can copy memory without end**: after writing at the end of a stream that reads and writes, or after moving past the end of a file that is held whole. The C doesn't, and is marked `DIFFERENT:`.
- `SFlushOutput` moves a stream that reads and writes on to the end of its buffer.
- Moving such a stream to the end of its file gives the error for the end, though it has moved. `append` at the prompt allows for that.

## Found in the console driver

- Reading a line waits with `OS_BYTE` 129, three hundredths of a second at a time. Backspace (127) and Ctrl-U edit the line. Ctrl-D ends the file. A line holds 255 characters.
- Tab stops come from a string with a `*` at each one. It is empty at first. Column 256 and above always count as stops, so without tab stops a tab writes spaces up to column 256.
- Control characters are shown as `[07]`, except tab, newline and return.
- A control-L starts a new line before its `[0C]`. It does not clear the screen.
- The driver turns the printer off while a line is read (`OS_BYTE` 3). If Escape ends the line, it does not turn it back on.
- It writes to the Tube's register itself. The C calls `Machine_WriteChar` instead.

`tests/console_original.py` replaces two of the driver's procedures in the 32016, the ones that wait for a key and write a byte. So the 249 sessions do not cover those two. On x86, `tests/keys_console.py` does.

## Found in Store

The heap is not like the one in 0.12, so that source doesn't explain it. `panos/store_private.h` does.

**`DeallocateTop` has a serious fault.** It gives back the end of a block. If that is 20 bytes or less, and the next block is free, the end should join the free block. The original then changes the wrong word in the free block before it (at 02697). Any used blocks between the two drop out of the heap:

1. Allocate A, B and C, of 40 bytes each, and give back A.
2. Give back the last 8 bytes of C.
3. B and C can no longer be given back: that gives the error F0202E07.
4. The next `Allocate` of 80 bytes returns memory that B and C are still using.

This was recorded from Acorn's own code. The C does the same, marked `FAULT:`.

Smaller things, also kept:

- `ReturnSystemTag` checks a system tag against the highest tag of a program.
- `Initialise` does not reset the highest system tag.
- The message for a damaged heap has a `!` in place of a `*`, so it prints `!N` and no new line.

## Found in String and Debug

- `ExtractCC` checks its arrays one place too late.
- If the heap is full, the original writes a new string over the start of memory. The C returns a null pointer instead, and `ConcatCC` joins without the heap.
- In `Debug`'s strings, `*"` prints `'` and `*'` prints `"`.

## Running programs

| File | Does |
|---|---|
| `cpu/` | The interpreter: the NS32016, and the NS32081 for floating point. It uses only integers, so its results don't depend on the machine. It knows nothing about Panos |
| `programs/running*.c` | Starts and ends programs, calls their procedures, and tells `Handler` where they are. This does the work of Acorn's module 29 |
| `programs/running_links.c` | Makes a module with all of Panos's procedures in it, and tells the Loader their names. The code for each is a supervisor call, which stops the interpreter, and then a return |
| `programs/link_*.c` | The C for each procedure that a program can call |
| `programs/running_supervisor.c` | The few of Pandora's calls that programs make themselves |
| `panos/bbc.c` | `OSByte`, `OSWord` and `OSFile` (module 45) |

The rules for the processor come from the [NS32000 Guide](https://github.com/rob-smallshire/ns32000-guide). Where it says that a real 32016 does something odd, this does the same.

- A program has the first 16 MB of memory, which is all that a 32016 can reach. The kernel is above that, where a program's own instructions can't damage it. The interpreter ignores the highest byte of an address, as the 32016 does. That lets a program keep something else there.
- Programs always run in user mode. Events are looked for every 2,000 instructions.
- **C programs run before they start.** Acorn's C library calls `main` when the Loader tells its module that the program is about to start.
- 1.4 passes arguments on by the numbers in a table, and two of those are wrong. So `XGetGlobalStringName` never works there, and `XInitDirRead` gets a wrong length. Here both work.
- The Modula-2 linker of October 1985 crashes when it has finished, here and on the original.
- Programs can add devices of their own, whose code is then called from here.
- **`Edit` puts 6502 code in the BBC Micro,** for its keys and its cursor. There is no 6502 here. `io/io_edit.c` knows that code by its sum, and does the same.

### How it is tested

| Test | Does |
|---|---|
| `tests/cpu_original.py` | Records what Beebium's 32016 does with random instructions, into `cpu_vectors.h`. `cpu_cases.py` makes them. It takes about 12 seconds |
| `tests/cpu_tests.c` | Does the same with the interpreter |
| `tests/programs/run_test.py` | Runs small programs, made by `images.py`, in all of Panos as an ordinary program |
| `tests/keys_programs.py` | Runs them in the kernel |
| `tests/real/edit_both.py` | Presses the same keys in `Edit` on Acorn's Panos in Beebium and on ours in QEMU, and compares the two screens after each step. All 54 were the same, and so was the file that was saved |
| `tests/real/edit_code.py` | Runs Edit's 6502 code in a small interpreter, and compares it with `io/io_edit.c`: 2,394 keys, characters and variables, all the same |
| `tests/real/run_both.py` | Gives the same commands to Acorn's Panos in Beebium and to ours, and compares what they write. It needs a hard disc image with Panos, which isn't here |

`run_tool IMAGE`, which `build.sh` makes, is Panos's prompt as an ordinary program. It is the quickest way to try something.

`run_both.py` has two lists of commands: compiling, linking and running programs in each language, and the utilities. Of 85 commands, 80 wrote the same. The other five:

- `catalogue -bydate` put new files in another order, as the clock is different.
- The crash of the Modula-2 linker showed other rubbish in the registers.
- Two came after a program that changes the screen's mode, and `run_both.py` couldn't find Acorn's prompt. (That program is now last in the list.)
- `slide` also changes the mode, and an error message that Acorn's kept was cleared from ours. We haven't found out why.

The files that they made were the same in every byte but the dates in them.

Of 33 mistakes planted in the interpreter, the tests found all. They found 12 of 14 in `Dump`, and the other two make no difference.

## The BBC Micro's side

Acorn's 32016 was a second processor. A BBC Micro did everything outside its memory, and programs could ask it for anything. `io/` is that, in portable C.

| File | Does |
|---|---|
| `io_byte.c`, `io_word.c` | `OS_BYTE` and `OS_WORD` |
| `io_memory.c` | The BBC Micro's memory, as far as programs look at it, and the variables of its operating system |
| `io_keyboard.c`, `io_keys.c` | The keyboard, with cursor and function keys |
| `io_vdu.c` | The VDU codes, all of which are obeyed but paged scrolling |
| `io_screen.c` | Text, in its window |
| `io_graphics*.c`, `io_plot.c`, `io_triangle.c` | Graphics, and text at the graphics cursor |
| `io_picture.c`, `io_shape.c`, `io_palette.c` | The dots of MODEs 0 to 6, the shapes of characters, and the colours |
| `io_teletext.c`, `io_teletext_shape.c` | MODE 7, as the SAA5050 chip draws it |
| `io_show.c` | Copies what has changed to the machine's picture, 50 times in a second. A program can move where the picture starts, for smooth scrolling |
| `io_ports.c`, `io_sound.c` | The printer, the serial port, and the four channels of sound. On a PC's speaker only one is heard at a time |
| `io_edit.c` | The job of Edit's 6502 code |

**`io/io_shapes.h` has the BBC Micro's own shapes of characters.** `make_shapes.py` makes it from the ROM of MOS 1.20, and for MODE 7 from the source of RISC OS. RISC OS changed `:` and `M`, so those are put back.

**The screens are the same, dot for dot, as those of MOS 1.20 in Beebium.** `tests/real/screen_both.py` writes the same random bytes to both: text, colours, windows, every kind of `PLOT`, and pages of teletext. Then it compares every dot in the screen's memory, the picture that comes out, with its colours and what flashes, and the variables that programs can read. In eight runs of 200 screens, 1,597 were the same. The other 3 come from two things that the BBC Micro does and this doesn't:

- After VDU 5 and a new text window, the text cursor can go up past the top of the screen. The BBC Micro then writes in other parts of its memory.
- **MOS 1.20 has a fault when a text window scrolls down (VDU 11) in MODEs 3, 6 and 7.** If the whole screen has scrolled before, one row can be partly at the end of the screen's memory and partly at its beginning, and the end of that row is lost.

Acorn's demonstrations `fourier` and `slide` look right too.

`build.sh` checks one of those runs without a BBC Micro, from the sums in `tests/screen/sums.txt`. Of 27 mistakes planted in this code, it finds 24. One of the others makes no difference. The other two are in what isn't compared: how the cursor looks, and characters below 128 that are given another shape.

- The graphics rules come from reading the ROM. For example, a line always starts at its lower or left end, whichever way it was drawn.
- `OS_WORD 9`, which reads the colour of a dot, also changes where the next relative `PLOT` starts from.
- When `PLOT 77` can't fill anything, the cursor before this one ends up a dot too high. From the top row it goes to the bottom one, so a triangle drawn next can be very wrong.
- `VDU 2` alone doesn't print, on Acorn's Panos too. Panos turns the printer off, and only `lp:` turns it on.

## Another machine

`hardware/hardware.h` is all that the rest needs from a machine: where the picture is, a clock, keys, discs by the block, and a few more. `system/` starts Panos with it, and is the same everywhere. So a new machine needs one folder, and a line in `build.sh`. A 64-bit processor will do, as an address in Panos is a 32-bit number counted from `Machine_Base`, and never a pointer. The tests run in a 64-bit program too. There are two such layers now:

| Folder | Machine |
|---|---|
| `x86/` | A PC that starts by itself |
| `tests/programs/run_tool.c` | An ordinary program, with no picture |

| File | Does |
|---|---|
| `system/system.c` | Starts everything. Panos and its programs have the first 16 MB, and the kernel is above that |
| `system/machine.c` | The calls in `panos/machine.h`, which the converted modules make |
| `system/programs.c`, `program_events.c`, `program_module.c` | Runs each command of the prompt as a program, for `Handler`, and passes programs in 32016 code on to `programs/` |
| `system/pc_device.c` | The device `pc:`. Its files are the programs in the kernel, which are the commands of the small prompt |
| `system/prompt.c`, `*commands.c` | The small prompt, and its commands. `prompt.c` lists them |
| `system/clock.c`, `discs.c` | Sets the clock, and finds which kind each disc is |

## The x86 kernel

| File | Does |
|---|---|
| `x86/boot.S`, `kernel.c` | Starts the PC |
| `x86/picture.c` | A picture of 640 by 512 dots, on the video chip that QEMU, Bochs and VirtualBox have |
| `x86/video.c` | Characters only, for a PC with another chip |
| `x86/keyboard.c` | A UK keyboard. F10 is the BBC Micro's f0, and End is Copy |
| `x86/interrupts.c`, `exceptions.c` | The timer (100 Hz), the keyboard's interrupt, and what the processor finds wrong |
| `x86/ports.c` | The parallel port, and the second serial port for `rs423:` |
| `x86/serial.c` | A copy of the screen's text on the first serial port |
| `x86/sound.c`, `date.c`, `ata.c` | The speaker, the date, and hard discs |

To try it: `qemu-system-i386 -kernel panos-x86.bin`. On Windows, `x86\try.cmd panos-x86.bin` does the same at twice the size, for a screen with small pixels. Add `-append tests` to run the tests first (`-append "tests share1"` runs a third of them, and `build.sh` runs all three at once), or `-append prompt` for the small prompt instead of Panos's. At Panos's prompt, `.help` lists what is built in, and `pc:dir pc:` the programs in the kernel. Acorn's `!Panos` sets a path without `pc:`, so put `pc:` before their names if there is one. `store:` has the files in memory. `tests/typist.py` presses the keys through QEMU's monitor, then checks a copy of the screen's text and the cursor. It has only been run in QEMU.

For the printer, add `-parallel file:printed.txt`. For `rs423:`, add `-serial null` and then another `-serial`, such as `-serial tcp:127.0.0.1:5555`.

Each command runs as a program of its own. If it signals an error, or the processor finds something wrong, `Handler` reports that, with the place, and the prompt goes on. Escape ends a command too. Events reach a command only while Panos waits for a key. A program in 32016 code gets them at any time.

## Discs

| File | Does |
|---|---|
| `disc/filing.h` | What every kind of disc can do, and the errors |
| `disc/adfs*.c`, `disc/fat*.c` | The two kinds |
| `disc/filing_device.h` | What `adfs:` and `host:` do with names |
| `disc/filing_driver.c`, `filing_file.c` | What `File` can ask of them |
| `disc/filing_open.c` | The files that are open. `panos/file_stream.c` reaches them through `machine.h` |
| `disc/filing_place.c`, `filing_name.c` | Finds where a name leads, and changes names to and from those on the disc |
| `x86/ata.c`, `system/discs.c` | Finds the PC's hard discs, and which kind each is |
| `tests/disc/device_test.py` | Makes random changes through `File`, and compares each result with a list of what should be there |
| `tests/disc/stream_test.py` | The same for streams, with up to four open at once |
| `tests/disc/adfs_test.py` | Makes the same changes with the C and with AcornDiskWrangler, and compares every byte. Also stops in the middle of changes |
| `tests/disc/fat_test.py` | Makes changes to discs from `mkfs.fat`, and checks them with `fsck.fat` and `pyfatfs` |

To use discs in QEMU, add up to four to its command. ADFS discs are the drives of `adfs:`, and FAT ones those of `host:`, from 0:

```
-drive file=panos.dat,format=raw,if=ide
-drive file=fat:rw:FOLDER,format=raw,if=ide
```

- Every change is written at once, in such an order that if the machine stops, at most some space is lost.
- In the prompt: `cd host:$`, `dir`, `dir $...*-text`, `copy *-old *-new`, `cat FILE`, `save FILE TEXT`, `rename`, `delete` and `mkdir`. `adfs::1.$.Src` is on the second ADFS disc.
- `Hello-mod` is `_mod.Hello` on an ADFS disc, as Acorn's Panos had it, and `Hello.mod` on `host:`.
- Panos can't use every name that a PC can. A file whose name is too long or has a space is shown by a name made from its short one, such as `ALONGN!1-TXT`, and that works in commands too.
- `type FILE` reads a file through a stream, and `append FILE TEXT` adds a line with one. `cat` loads the whole file.
- A file that is open for writing can't be opened again, deleted, renamed or replaced. Up to 16 can be open.
- On an ADFS disc a file has to be all in one place. One that grows moves to the longest free piece of the disc, if what follows it isn't free.
- In the FAT code itself, a dot in a name is `/`: `README.TXT` is `README/TXT`. A file's date is kept, but not other load and execution addresses.
- An image of a double-sided floppy (`.adl`) can't be used, as it isn't in the disc's own order.
- AcornDiskWrangler sets the attribute bits in a directory's own copy of its name. Acorn's ADFS doesn't, and nor does this.

## What Acorn's Panos asked for

1.4 reaches the machine almost only through `SVC 0`, with one of these numbers in R0:

| Number | Pandora call |
|---|---|
| 1 | `OS_WRCH` |
| 6, 7 | `OS_BYTE`, `OS_WORD` |
| 11, 12 | `OS_FIND`, `OS_ARGS` |
| 31 | `OS_ERROR` |
| 52 | `OS_VERSION` |

Module 5 makes the same call with a number given to it. Modules 29 and 56 use a few more calls, for traps and for ending a program.

## Modules

Module 1 calls the start of every other module. Descriptions are the public names. Modules without them are private.

| No. | At | Bytes | Procedures | SVCs | Public names | Calls modules |
|---|---|---|---|---|---|---|
| 2 | 00000 | 272 | 2 |  |  | 4 7 11 13 15 24 25 32 34 39 45 |
| 3 | 00110 | 160 | 3 |  |  | 4 13 14 37 |
| 4 | 001B0 | 2476 | 25 | 1 | Error: ClearErrorInformationCache, GetErrorInformation, GetErrorMessage, SetErrorInformation | 9 11 12 17 21 28 36 |
| 5 | 00B5C | 68 | 1 | 1 |  |  |
| 6 | 00BA0 | 44 | 2 |  |  |  |
| 7 | 00BCC | 2932 | 37 | 2 | TimeAndDate: BinaryTime, BinaryTimeOfStandardTime, BinaryTimeOfTextualTime, Date and 6 more | 4 6 9 28 |
| 8 | 01740 | 12 | 1 |  |  |  |
| 9 | 0174C | 1380 | 23 |  |  | 3 6 10 56 |
| 10 | 01CB0 | 64 | 3 |  |  | 11 |
| 11 | 01CF0 | 3808 | 61 |  | Store: Allocate, AllocateWithTag, Deallocate, DeallocateBottom and 8 more | 4 12 13 17 18 19 |
| 12 | 02BD0 | 128 | 3 |  |  | 13 14 56 |
| 13 | 02C50 | 1180 | 15 | 2 |  | 6 9 |
| 14 | 030EC | 196 | 2 |  |  | 13 15 16 |
| 15 | 031B0 | 24 | 2 |  |  |  |
| 16 | 031C8 | 132 | 3 |  |  |  |
| 17 | 0324C | 232 | 2 |  |  | 3 |
| 18 | 03334 | 140 | 4 |  |  | 3 |
| 19 | 033C0 | 5112 | 48 |  | Loader: DeclareData, DeclareProc | 4 11 12 17 21 26 28 29 30 32 52 |
| 20 | 047B8 | 12 | 1 |  |  |  |
| 21 | 047C4 | 9832 | 70 |  | File: CreateDirectory, CreateFile, DeleteFile, EndDirRead and 22 more | 4 7 9 10 11 12 18 23 25 26 29 34 49 50 51 |
| 22 | 06E2C | 92 | 1 |  |  |  |
| 23 | 06E88 | 1832 | 17 | 2 |  | 4 9 10 18 21 24 25 26 34 43 47 |
| 24 | 075B0 | 12712 | 47 | 14 |  | 4 5 6 7 9 11 12 17 21 23 25 26 31 36 42 56 |
| 25 | 0A758 | 1916 | 21 |  | GlobalString: DeleteGlobalString, GetGlobalString, GetGlobalStringName, SetGlobalString | 4 7 9 11 12 26 28 30 |
| 26 | 0AED4 | 748 | 8 |  |  | 9 |
| 27 | 0B1C0 | 20 | 1 |  |  |  |
| 28 | 0B1D4 | 24 | 2 |  |  | 29 |
| 29 | 0B1EC | 2972 | 22 | 15 |  | 12 32 |
| 30 | 0BD88 | 144 | 3 |  |  |  |
| 31 | 0BE18 | 2528 | 17 | 4 |  | 4 5 9 23 24 26 30 |
| 32 | 0C7F8 | 4872 | 63 |  | Handler: CallHandler, ControlEventVariable, DeclareConditionHandler, DeclareEventHandler and 4 more | 4 9 11 12 16 17 19 26 28 29 33 56 |
| 33 | 0DB00 | 228 | 8 |  |  | 9 34 56 |
| 34 | 0DBE4 | 2656 | 55 |  | IO: AddDevice, BlockRead, BlockWrite, BytesOutstanding and 33 more | 4 9 10 11 12 23 26 |
| 35 | 0E644 | 8256 | 66 |  | DecodeArg: ArgumentInit, DecodeEnd, DecodeInit, GetBooleanArg and 8 more | 4 6 9 11 18 21 25 29 33 34 36 37 56 |
| 36 | 10684 | 1156 | 17 |  | Convert: BooleanToString, CardinalToString, IntegerToString, StringToBoolean and 2 more | 4 9 26 28 |
| 37 | 10B08 | 2680 | 41 |  | Program: Arguments, Call, CallProcedure, CallRunOrObey and 15 more | 4 9 11 12 17 19 21 25 26 28 32 34 35 36 38 56 |
| 38 | 11580 | 140 | 5 |  | Random: Random, SetRandomSeed | 11 12 |
| 39 | 1160C | 7060 | 43 |  | Command: InterpretCommands, InterpretString | 4 6 9 11 12 13 17 21 24 25 26 28 29 34 35 36 37 40 41 |
| 40 | 131A0 | 1012 | 38 |  | IO: only the X versions | 28 34 |
| 41 | 13594 | 484 | 13 |  | DecodeArg: only the X versions | 28 35 |
| 42 | 13778 | 1108 | 10 | 6 |  | 7 9 21 |
| 43 | 13BCC | 1808 | 13 | 13 |  | 9 21 23 26 42 |
| 44 | 142DC | 644 | 3 | 5 |  | 9 21 23 45 |
| 45 | 14560 | 388 | 7 | 4 | BBC: OSByte, OSFile, OSWord | 24 28 |
| 46 | 146E4 | 264 | 3 |  |  | 23 |
| 47 | 147EC | 1976 | 21 | 3 |  | 4 9 21 23 26 45 |
| 48 | 14FA4 | 5540 | 21 | 2 |  | 7 9 11 21 23 26 30 31 |
| 49 | 16548 | 1000 | 7 |  | Wild: Match, Replace | 4 6 9 28 |
| 50 | 16930 | 184 | 4 |  |  |  |
| 51 | 169E8 | 224 | 3 |  |  | 56 |
| 53 | 16AC8 | 1108 | 17 |  | Dump: Dump | 11 12 19 28 34 56 |
| 54 | 16F1C | 872 | 26 |  | File: only the X versions | 21 28 |
| 55 | 17284 | 6948 | 13 |  | Store: only the X versions | 11 28 |
| 1 | 18DA8 | 120 | 0 |  |  |  |
| 52 | 18E20 | 112 | 2 |  |  |  |
| 56 | 18E90 | 656 | 3 | 1 |  |  |
