# Native code

Acorn's C and Pascal compilers for Panos make 32016 code, which runs in an interpreter here. They can also make native code, for the processor that Panos itself is running on: x86, 32-bit ARM or AArch64. This isn't part of Acorn's Panos.

```
pc:native                  cc, pascal and link make native programs from now on
cc hello                   or pascal hello
link hello
hello
pc:native off              they make 32016 programs again
```

`link` can have Acorn's libraries after the file's name, as in `link hello c,pas`, but they aren't used. The program is in `hello-rif`, as before, and Panos finds and runs it in the same way. It can only run on the kind of processor that it was made for.

A program can be made of several files. For Pascal those are modules, which need `pascal -extend`.

Acorn's own demonstrations work from their original source, in `PanosDemos` on the disc: the sieves `cerat` and `perat`, and the clock by Tim Hartley from 1985, with his graphics library `glib`:

```
.swd adfs::0.$.PanosDemos
pascal glib -extend
pascal clock -extend
link clock,glib pas
clock
```

## How it works

Acorn's compilers have two parts. The front end reads the program, and writes a file of **I-code**. The back end, `LLbe`, reads that and makes 32016 code. The global string `LL$be` says which back end to use, and `pc:native` sets it to the one here. The front end is still Acorn's, in the interpreter.

| File in `native/` | Does |
|---|---|
| `icode.c`, `icode.h` | Reads I-code. The header lists its instructions |
| `names*.c`, `data.c` | What the program defines, and the memory for it |
| `build*.c`, `tree.c` | Make a list of statements for each procedure, with trees for the expressions. `build_pascal.c`, `build_set.c`, `build_text.c`, `build_loop.c`, `build_frame.c` and `build_check.c` are only for Pascal |
| `variables.c` | Chooses which variables are kept in registers |
| `generate.c`, `trees.c` | Go through that, and have the target make the code |
| `x86_*.c`, `arm_*.c`, `a64_*.c` | The targets. `target.h` says what one must do |
| `object.c`, `link.c`, `load.c` | The object files, the linker, and running a program |
| `library.c`, `lib_*.c` | The C library, which is in the kernel. Programs find it by name when they are loaded |
| `pascal_*.c` | The library for Pascal, there too |
| `real.c` | Real numbers to and from text, exactly, without real arithmetic |

A native program has Panos's addresses, with 32 bits, on every processor. So an `int` and a pointer have the same size, as programs from then expect. Escape stops it even if it never asks Panos for anything.

In QEMU on a PC, `fib(30)` took 0.06 seconds and 8.4 in the interpreter, and a sieve for primes 0.6 and 7.5.

## The C library

It has everything that a C program can use in Acorn's library, and does the same: files by name and by number, `printf` and `scanf` and what they are made of, memory, texts, mathematics, `setjmp`, `assert`, and the digits of real numbers. It also has a few that Acorn's lacks: `index`, `rindex`, `strchr`, `strrchr`, `unlink`, `abort`, `frexp`, `ldexp`, `modf`, `hypot` and `cabs`.

**Arguments.** As with Acorn's, the program's line goes to Panos with the key `ARGS/L`, and what is left becomes `argv`. So all programs obey `-input`, `-output`, `-error`, `-control`, `-help` and `-identify`:

```
count -input story-txt -output result-txt
```

**Panos's own procedures.** A C program declares one with `asm`, and then calls it. Robert Smallshire's notes on [calling Panos from C](https://github.com/rob-smallshire/acorn-32016-notes/blob/main/panos/calling-panos-from-c.md) say how: a text is two arguments, its address and its length. With `X` in front, a procedure signals its errors and doesn't return them.

```c
extern int BinaryTime() asm;
struct { unsigned int low, high; } now;
BinaryTime(&now);
```

## I-code

I-code comes from Peter Robertson's compilers for IMP at Edinburgh, and was described in his thesis of 1981. Lattice Logic, who wrote these compilers for Acorn, used it and added to it. It is for a machine with a stack: each instruction is a character, and some have a number, a name or a text after them. For `g = add(i, 2)`:

| I-code | Does |
|---|---|
| `@1` | Puts the variable `g` on the stack, which is definition 1 |
| `C4` | Puts it there again. An assignment has a value in C, which can be used |
| `@4` | The procedure `add` |
| `@8 p` | The variable `i`, which is a parameter for that |
| `N2 p` | The number 2, the same |
| `E7` | Calls it. Its result is on the stack |
| `S` | Stores that in `g` |
| `D0` | Drops the other `g`, as nothing wants it here |

The codes from 80 up are Lattice Logic's own. They were worked out by compiling small programs, and `native/icode.h` says what each does.

### Pascal's

Pascal's front end uses the same I-code, with more instructions:

| I-code | Does |
|---|---|
| `z`, `G name`, `H` | The file begins with `z`, and then all of the runtime library is defined. `G` gives the next procedure's name there. `H` begins the main program |
| `D2 tag`, `F2 tag` | Defines a range from two constants, and checks that a number, or a set, is in it |
| `E6 tag`, `f label` | For. The variable, the first value, the step and the last value are on the stack, and the range is for the variable. The loop ends where `B` jumps back to the label |
| `b`, `W tag`, `_ tag` | Case, if every value has a place: the bounds, the jump and the places. Other cases are comparisons |
| `e 8` | No case has that value |
| `DA`, `B1`, `B2`, `C9`, `E9` | The empty set, adding an element or a range, and `in`. `E9` comes before a jump |
| `ED`, `E3` | Copies and compares texts. Two lengths come first |
| `DB`, `D5`, `DD` with a number | Begin, use and end a `with` |
| `g` | What is in a pointer or a file. It mustn't be nil |
| `FB`, `AC`, `FD` | In a record: variants begin, the next one, and the end |
| `B6`, `CC` | For an array whose bounds are parameters: checks an index, and copies the array if it isn't a `var` |
| `v`, `X`, `x`, `CD`, `CF`, `D4` | `abs`, a power, `mod`, `round` and `trunc` |

An array is a record with one field. If its bounds are parameters, its address is where element 0 would be. A definition with the flags `0008` is either a procedure whose body comes later, or says which parameters a procedure has that is itself a parameter.

`write` is one call of the library. Its first parameter is a text of codes, with their length before them, and the others are the values:

| Code | Means |
|---|---|
| 11 | The file is the next value |
| 13 n, 1 | The width is n, or the next value |
| 2 | How many digits come after the point is the next value |
| 15 n | The length of a text |
| 4, 5, 6 | Writes an integer, a character or a boolean |
| 7, 8 | Writes a real number, with a point or with an exponent |
| 9 | Writes a text |
| 10 | Ends the line |

A procedure inside another is given the address of the other's frame, after its parameters, and so can use its variables. Those of the main program have a fixed place if a procedure uses them, so procedures that are only inside that need nothing. A procedure that is passed as a parameter is two words: its address and that frame.

## What was checked

`tests/native/c` and `tests/native/pas` have programs that use nearly all of each language, and much of the C library and all of Pascal's but `RESET` and `REWRITE` with a name. Each was compiled with Acorn's back end, and what it writes is kept. `tests/keys_native.py` compiles each to native code in the kernel, and it must write the same. That is so on x86, and on QEMU's Pi Zero and Pi 3. Numbers were compared with another C library in 200,000 random cases, and all were the same.

[The first native program](../examples/first-native/README.md) is kept too.

## Differences from Acorn's back end

- A real number that is stored in an `int` has its fraction cut off, as C says. Acorn's rounds it down, so -7.9 becomes -8.
- `%g` writes `0.5` and `1e+06`. Acorn's writes `.5` and `1.e+06`. `gcvt` writes them as Acorn's does.
- `ecvt` and the others give the right digits. Acorn's can be wrong in the last one: 99.995 to four figures is `9999`, and not `1000`.
- These faults of Acorn's back end aren't here: a value that was used as an index is remembered after it has changed, and an array of records can get too little room. They are in [issue 24](https://github.com/rob-smallshire/acorn-32016-notes/issues/24), with others.

In Pascal:

- **Nothing notices that a variable has no value yet.** Acorn's stops with `Unassigned variable`.
- When something goes wrong, the message is Acorn's, with the line and the procedure if the compiled code found it. Acorn's also lists the variables, though it often fails in the middle of that. `-nochecks` leaves out most checks of ranges, but not that of the values for the variable of a `for`.
- `<=` and `>=` for sets are right. With Acorn's back end they are always true, unless they are what an `if` or a loop depends on.
- A `mod` by 0 says so. Acorn's says `Negative argument for square root`.
- The last line of a text always has an end, as the standard for Pascal says. In Acorn's library, `eof` is true after the last character if the program didn't write one.
- `writeln(x:20:1)` works for numbers above 2147483647, which are a `Real overflow` in Acorn's.
- `size` gives whole words: 8 for a text of 5 characters, and not 5.

## Not right, or not here

- **The front end's faults are still there**, as it is Acorn's. For example, an `unsigned short` is taken as signed in a comparison, and a cast to a smaller type does nothing. The notes on [Acorn's C compiler](https://github.com/rob-smallshire/acorn-32016-notes/blob/main/c/compiler-faults.md) list them. The front end also refuses real constants above about 1e80.
- Procedures of Panos that call the program back, such as `DeclareEventHandler`, don't work for native programs.
- Pascal programs can import only `FindInput`, `FindOutput`, `CloseStream`, `SReadByte`, `SWriteByte`, `Time`, `XOSByte` and `OSWord`.
- On Unix each piece of memory from `sbrk` begins where the last one ended. Here it may not.
- Of what `pascal -extend` allows, only modules, `static`, `import` and `export` of procedures, `otherwise`, `size`, and names for files in `reset` and `rewrite` were tried.
- A Pascal program can have 32 files at once. Those without a name are called `pas01-tmp` and so on while the program runs.
- `getc` and `putc` can have 4 files besides the standard ones, as in Acorn's library.
- `sin` and the others are right to about 15 figures, but not always to the last.
