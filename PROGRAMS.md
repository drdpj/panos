# How Panos programs are made

Notes on Acorn's programs for Panos 1.40, from running them and reading their code. They are for whoever works on this next.

## The file

A program is a relocatable image, `name-rif`. `panos/loader_private.h` has the layout. `rif.py` reads one, and `tests/programs/images.py` makes one.

- **It has modules**, up to 150 of them. Each has code, constants, variables and a link table.
- **It has four sections:** code, constants with the link tables, variables, and variables that begin as 0.
- **It names what it wants from Panos**, such as `IO` and `XBlockWrite`. The Loader puts the procedure's descriptor in the link table.
- Programs from the Modula-2 compiler also ask for `_IO`, `data` and `debug` in each of Panos's modules. These do nothing.

To look at one, use `rif.py` with `procs.py`, as `show.py` does for Panos itself.

## In memory

- A module's number (MOD) is the address of its entry in the module table: variables, links, code, and an unused word. So entries must be below 64 KB.
- A procedure's descriptor has its module in the lower half, and its distance from the start of the module's code in the upper half.
- Up to three words come before a module's links: its condition handler, its description, and whether it has been described. `panos/handler_modules.c` explains them.
- The program is in Panos's heap. Its stack grows down from the top of memory.
- **Addresses have 24 bits.** Some code relies on the top byte being ignored: `NIL` is 80000000, so reading through it reads address 0.

## Calls

- Arguments go on the stack, each in a word. The first has the lowest address, `12(FP)` after `ENTER`.
- An open array is an address and then the number of its elements.
- The procedure takes the arguments off, with `RXP n`. The result is in R0.
- A name with X in front is the version that signals its errors. The other returns them, as negative numbers.

## Starting

1. The Loader calls the condition handler of each module, with request 0 (start).
2. Panos calls the program's entry, in user mode with FP = 0. It is given three texts, as six words: its arguments, its name and the name of its file.

- **C programs do everything in step 1.** The C library's handler calls `main` and then `Program.Stop`. That ends only the call, and not the program.
- The main module of a program from the newer Modula-2 compiler is a list of calls to the start of each module. It has no `ENTER`.

## Ending

- `Program.Stop(result)`, or returning from the entry with the result in R0. 0 is good, and a negative number is an error.
- The October 1985 `m2l` returns in a way that needs an `ENTER` it doesn't have, and crashes ([issue 22](https://github.com/rob-smallshire/acorn-32016-notes/issues/22)).

## Errors

- An error is signalled to the condition handler of the module that called. Then that handler is asked to find the caller, and so on. `panos/handler.h` has the requests.
- A handler can change the registers in the place that it is given, and return 1. The program goes on from there.
- Modula-2 and C libraries both signal errors of their own that begin with E, to find out where they are. So a trace of a program that works has some.
- A Modula-2 program writes a dump if the global string `m2$dump` is set.

## Going round Panos

Most programs use only Panos's procedures. These also reach the machine themselves:

| Program | What it does |
|---|---|
| Pascal, `Link`, `LLbe` and others by the same compiler | `SVC 2` (`OS_STRING`), for a message when something is badly wrong |
| `Link` | `SVC 7` (`OS_WORD` 1), for the clock |
| `Star` | `SVC` 0 with a number in R0 |
| `slide`, `clock` and the other demonstrations | `BBC.OSWord` and `BBC.OSByte` |
| `Edit` | everything below |

### Edit

- It writes text **straight to the Tube**: it waits for bit 6 of the byte at FFFFF0, and puts the character at FFFFF2.
- It loads 6502 code at FFFF2900, puts its address in the user vector (FFFF0200) with `OS_WORD` 5 and 6, and runs it with `OS_BYTE` 136. `io/io_edit.c` says what that code does.
- It talks to the code with `OS_WORD` 240. If that works before it has loaded the code, it says that the editor is already running.
- It stops the screen from scrolling by setting bit 1 of the byte at FFFF00D0, and checks that byte with `OS_BYTE` 117.
- It adds two devices, for its windows. F3 runs Panos's prompt in one of them, and what is run there writes to the window.
- It asks for the mode with `OS_BYTE` 135, for the size of the screen, and draws its borders with characters from `VDU 23`.

## Finding out more

- `run_tool IMAGE` is Panos's prompt as an ordinary program, which a debugger can run. A breakpoint at `running_call_panos` shows each call that a program makes: the arguments are at `running_cpu.sp + 8`.
- `tests/real/run_both.py` gives the same commands to the original in Beebium, and `tests/real/edit_both.py` the same keys to `Edit`.
