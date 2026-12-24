# Running programs

Acorn's own programs are 32016 code. [PROGRAMS.md](../PROGRAMS.md) says how they are made. This is what runs them.

| File | Does |
|---|---|
| `cpu/` | The interpreter: the NS32016, and the NS32081 for floating point. It uses only integers, so its results don't depend on the machine. It knows nothing about Panos |
| `programs/running*.c` | Starts and ends programs, calls their procedures, and tells `Handler` where they are. This does the work of Acorn's module 29 |
| `programs/running_links.c` | Makes a module with all of Panos's procedures in it, and tells the Loader their names. The code for each is a supervisor call, which stops the interpreter, and then a return |
| `programs/link_*.c` | The C for each procedure that a program can call |
| `programs/running_supervisor.c` | The few of Pandora's calls that programs make themselves |
| `panos/bbc.c` | `OSByte`, `OSWord` and `OSFile` (module 45) |

The rules for the processor come from the [NS32000 Guide](https://github.com/rob-smallshire/ns32000-guide). Where it says that a real 32016 does something odd, this does the same.

- A program has the first 16 MB of memory, which is all that a 32016 can reach. The kernel is outside that (above it on x86, and below it on the Pi), where a program's own instructions can't damage it. The interpreter ignores the highest byte of an address, as the 32016 does. That lets a program keep something else there.
- Programs always run in user mode. Events are looked for every 2,000 instructions.
- **C programs run before they start.** Acorn's C library calls `main` when the Loader tells its module that the program is about to start.
- 1.4 passes arguments on by the numbers in a table, and two of those are wrong. So `XGetGlobalStringName` never works there, and `XInitDirRead` gets a wrong length. Here both work.
- The Modula-2 linker of October 1985 crashes when it has finished, here and on the original.
- Programs can add devices of their own, whose code is then called from here.
- **`Edit` puts 6502 code in the BBC Micro,** for its keys and its cursor. There is no 6502 here. `io/io_edit.c` knows that code by its sum, and does the same.

## How it is tested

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
