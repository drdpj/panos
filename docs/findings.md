# Found in Acorn's code

Faults and oddities in Acorn's Panos 1.4, found while it was converted. In the C, a fault that is kept is marked `FAULT:`, and a place where the C differs on purpose is marked `DIFFERENT:`.

- [Convert](#convert)
- [Error and GlobalString](#error-and-globalstring)
- [TimeAndDate](#timeanddate)
- [IO](#io)
- [File and Wild](#file-and-wild)
- [The printer and the serial port](#the-printer-and-the-serial-port)
- [Command](#command)
- [Program](#program)
- [DecodeArg](#decodearg)
- [Handler](#handler)
- [The device `store:`](#the-device-store)
- [The Loader](#the-loader)
- [Streams on files](#streams-on-files)
- [The console driver](#the-console-driver)
- [Store](#store)
- [String and Debug](#string-and-debug)

## Convert

- Digits above 9 are capitals. 0.12 used small letters.
- `10_16_FF` is accepted, as 255. The check for a second base never works.
- If the string is too short, `IntegerToString` stops the program, but `CardinalToString` returns an error.

## Error and GlobalString

- An error's number says which of the last five pieces of information belongs to it, in bits 28 to 30. So the same error can have different numbers.
- `!PError` has two lines numbered `0404`, so Loader errors 5 to 7 get the wrong message.
- A `%` in a name cuts the message short.
- **`SetGlobalString` loses the old value if there isn't room for the new one.**
- Seven beginnings of names, such as `Context$`, are kept as one character from 128 up. Acorn's code goes past the end of its table for a name that begins with character 135 or more. The C doesn't, and is marked `DIFFERENT:`.
- 0.12 had the texts of messages in its code. 1.4 reads them from a file when it starts, and stops if one line of it is wrong.

## TimeAndDate

- A time stamp has room for about 348 years, but no year after 1999 is accepted.
- Dates from an Econet file server stop at 1996.
- A date with day 0 is accepted.
- On a Master, Panos sets its clock from the Master's, and takes 26 as 1926.

## IO

- A stream's handle is the address of its record in the heap. The record of a closed stream is used again, so an old handle can come to mean a new stream.
- **If there is no room for another stream, `FindInput` and the others open the null stream itself.** It stands for "nothing selected". From then on, reading with nothing selected reads from that device, and gives no error. The code for error 6 can never run.
- `CloseStream` deselects the stream as the input or output, but not as the control or error stream.
- After an error in reading, Escape included, a console stream can't be read again: it gives error 5. It must be opened again.
- `StreamType` gives the last column and row of the text window (79 and 24). `DeviceType` gives fixed numbers, 80 and 24.
- `FullDeviceType` sets ten words. For most devices six of them are whatever was on the stack. The C makes them 0.
- An alias is a global string: `Context$fred` stands for the device `fred:`. Ten can follow one another.

`io_original.py` replaces the machine and the modules that aren't converted. The other devices are not added there, so there is no default device either, except where a session sets one. `calls_device.c` is a device made for the tests.

The drivers' buffers (073AF) are converted with the streams on files.

## File and Wild

- A name without a device needs a device with an empty name to be in the list. Panos adds one when it starts.
- **`FileReplace` overwrites memory if the last `*` of a pattern stands for nothing**, as with `Hello*` and a file `Hello`. The C doesn't, and is marked `DIFFERENT:`.
- A `?` after a `*` gets the wrong character in the new name. The C gets it right.
- A directory read that is stopped by an event never gives back the rest of its list of files.
- On `host:`, capitals matter in a pattern's extension: `*-txt` doesn't find `README-TXT`.
- There is no check for room in the heap while a directory is read.
- An extension has at most 4 characters, and a name with its extension at most 15.

`file_original.py` gives Acorn's code two devices whose driver is in Python: one with directories for extensions, like ADFS, and one without. `calls_tree.c` is the same driver in C.

## The printer and the serial port

- The printer looks for Escape after 20 characters, but does nothing about it. If a tab takes the count past 20, it never looks again.
- A name with a `#`, such as `lp#Spool:`, is for a printer on a network. If the BBC Micro has no network ROM, Panos waits for ever.
- `rs423:` writes a block of characters to the Tube's register itself. The C calls `Machine_WriteChar` instead.

## Command

`panos/command.h` explains the lines, and the global strings that change what happens.

- **1.4 has much more than 0.12**: aliases, `.echo`, `.cache`, `.wait`, `.path` and others are new.
- An alias can have a key string of its own: `.Key From/A,To/A ~ copy <From> <To>`.
- An alias isn't used twice in one line, so `Alias$dir` can use `dir` itself.
- `CLI$Stop` is compared only with the last 9 bits of an error, which are its code.
- In a command file, lines that begin with `.Help` are what `-help` shows.
- **A file name with more than 124 characters after `.obey` hangs Panos.**
- `.nonPanosFS` has `File` take any name, and not look in directories such as `_mod`.

`.singleFloppy`, `.dualFloppy`, `.compatible` and `.procDebug` do nothing here, as they are about the BBC Micro's drives and the 32016.

## Program

- A program runs in an environment of its own: its store, random numbers, streams, event handlers and modules. Each is given back when it ends.
- Its file is `name-cmd` or `name-rif`. Without an extension, `-cmd` is tried first. With any other extension, the first byte says what it is: `$` for a command file, or 80 for an image.
- A name with `$`, `:`, `&` or `@` in it is used as it is. Any other is looked for in the directories of the path. Something else must set the path, with `SetKnownCommandsPath`.
- **`XRun` never returns after a program that ends well**, as its `RETURN` is missing.
- `Execute` uses a result that nothing has set. The C has `DIFFERENT` there.
- Every program begins with the same random numbers, from the seed 17.

## DecodeArg

`panos/decode_arg.h` explains the key strings that say what arguments a program has.

- **A wrong value isn't an error at once.** `DecodeInit` returns how many values are wrong, such as a file that isn't there. The program gets the error when it asks for that value.
- What the user gives replaces the defaults one by one. With `A/3[x,y,z]`, giving `q` leaves `q`, `y` and `z`.
- A name in quotes isn't substituted: `"<name>"` stays as it is.
- An error that isn't about help is changed to one that is, if `-help` or `-identify` is anywhere in the text.
- `Go/K` can be given as `-nogo`, though it has no `/N`. Nothing reads that option.
- `/L` text ends at any `-` that is followed by the name of a keyword, even inside a word.

In four places the original uses something that it never set. The C has `DIFFERENT` there, and `decode_original.py` says what Python does so that the two can still be compared.

## Handler

- An error's number says where its information is kept, in bits 28 to 30. Handler also uses those bits to know whether an error has been reported: it clears them when it has.
- A module's condition handler is in the word before its link table. Two more words before that can give its name and where its code begins.
- **"Cannot resume program" never happens**, as the check for it looks at the wrong flags.
- After a program is called, the status of its events is unknown until it sets each one.
- An event that ends a program is reported as "Fatal event", with its name.

`handler_original.py` plays the programs in Python: modules with link tables in the test memory, and condition handlers that answer from a list. `calls_programs.c` is the same in C.

Not converted: `Signal`, for a program's own errors. It needs the registers of the program that calls it.

## The device `store:`

`panos/store_device.h` explains its paths. Files are in pieces of up to 16 KB, and all of it is lost when Panos stops.

- **A file that is open can be deleted, or replaced by a new one.** The stream goes on using its old store. In one test it read what was in another file.
- **`SBlockRead` never comes back** if a stream that has written to its file reads past the end. The C gives the error for the end, and is marked `DIFFERENT:`.
- **Loading a file that is still being written copies all the store that it has**, which can be far more than there is room for: 384 bytes into 8, in one test. The C doesn't, and is marked `DIFFERENT:`.
- A directory can be moved inside itself. Then nothing can reach it.
- A new directory is locked, so its attributes must be changed before it can be deleted.
- `$.Dir.^` isn't understood, though `Dir.^` is.
- A block that ends just where the file does gives the error for the end, though all of it was read.

The recordings use pieces of 400 bytes, as the tests have little memory.

## The Loader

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

## Streams on files

- The buffer holds 512 bytes. A file of 1 to 2,048 bytes that is only read is held in the heap whole, and is closed at once.
- **`SBlockRead` can copy memory without end**: after writing at the end of a stream that reads and writes, or after moving past the end of a file that is held whole. The C doesn't, and is marked `DIFFERENT:`.
- `SFlushOutput` moves a stream that reads and writes on to the end of its buffer.
- Moving such a stream to the end of its file gives the error for the end, though it has moved. `append` at the prompt allows for that.

## The console driver

- Reading a line waits with `OS_BYTE` 129, three hundredths of a second at a time. Backspace (127) and Ctrl-U edit the line. Ctrl-D ends the file. A line holds 255 characters.
- Tab stops come from a string with a `*` at each one. It is empty at first. Column 256 and above always count as stops, so without tab stops a tab writes spaces up to column 256.
- Control characters are shown as `[07]`, except tab, newline and return.
- A control-L starts a new line before its `[0C]`. It does not clear the screen.
- The driver turns the printer off while a line is read (`OS_BYTE` 3). If Escape ends the line, it does not turn it back on.
- It writes to the Tube's register itself. The C calls `Machine_WriteChar` instead.

`tests/console_original.py` replaces two of the driver's procedures in the 32016, the ones that wait for a key and write a byte. So the 249 sessions do not cover those two. On x86, `tests/keys_console.py` does.

## Store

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

## String and Debug

- `ExtractCC` checks its arrays one place too late.
- If the heap is full, the original writes a new string over the start of memory. The C returns a null pointer instead, and `ConcatCC` joins without the heap.
- In `Debug`'s strings, `*"` prints `'` and `*'` prints `"`.

## Elsewhere

- [Running programs](running-programs.md) has two wrong numbers in a table of 1.4, and the crash of the Modula-2 linker.
- [The BBC Micro's side](bbc.md) has the faults of MOS 1.20.
