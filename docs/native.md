# Native code

Acorn's C compiler for Panos makes 32016 code, which runs in an interpreter here. It can also make native code, for the processor that Panos itself is running on: x86, 32-bit ARM or AArch64. This isn't part of Acorn's Panos.

```
pc:native                  cc and link make native programs from now on
cc hello
link hello
hello
pc:native off              they make 32016 programs again
```

`link` can have Acorn's libraries after the file's name, as in `link hello c,pas`, but they aren't used. The program is in `hello-rif`, as before, and Panos finds and runs it in the same way. It can only run on the kind of processor that it was made for.

Native programs come from C only so far. Pascal is next.

## How it works

Acorn's compilers have two parts. The front end reads the program, and writes a file of **I-code**. The back end, `LLbe`, reads that and makes 32016 code. The global string `LL$be` says which back end to use, and `pc:native` sets it to the one here. The front end is still Acorn's, in the interpreter.

| File in `native/` | Does |
|---|---|
| `icode.c`, `icode.h` | Reads I-code. The header lists its instructions |
| `names*.c`, `data.c` | What the program defines, and the memory for it |
| `build*.c`, `tree.c` | Make a list of statements for each procedure, with trees for the expressions |
| `variables.c` | Chooses which variables are kept in registers |
| `generate.c`, `trees.c` | Go through that, and have the target make the code |
| `x86_*.c`, `arm_*.c`, `a64_*.c` | The targets. `target.h` says what one must do |
| `object.c`, `link.c`, `load.c` | The object files, the linker, and running a program |
| `library.c`, `lib_*.c` | The C library, which is in the kernel |
| `real.c` | Real numbers to and from text, exactly, without real arithmetic |

A native program has Panos's addresses, with 32 bits, on every processor. So an `int` and a pointer have the same size, as programs from then expect. Escape stops it even if it never asks Panos for anything.

In QEMU on a PC, `fib(30)` took 0.06 seconds and 8.4 in the interpreter, and a sieve for primes 0.6 and 7.5.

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

## What was checked

`tests/native/c` has programs that use nearly all of the language and much of the library. Each was compiled with Acorn's back end, and what it writes is kept. `tests/keys_native.py` compiles each to native code in the kernel, and it must write the same. That is so on x86, and on QEMU's Pi Zero and Pi 3. Numbers were compared with another C library in 200,000 random cases, and all were the same.

[The first native program](../examples/first-native/README.md) is kept too.

## Differences from Acorn's back end

- A real number that is stored in an `int` has its fraction cut off, as C says. Acorn's rounds it down, so -7.9 becomes -8.
- `%g` writes `0.5` and `1e+06`. Acorn's writes `.5` and `1.e+06`.
- These faults of Acorn's back end aren't here: a value that was used as an index is remembered after it has changed, and an array of records can get too little room. They are in [issue 24](https://github.com/rob-smallshire/acorn-32016-notes/issues/24), with others.

## Not right, or not here

- **The front end's faults are still there**, as it is Acorn's. For example, an `unsigned short` is taken as signed in a comparison, and a cast to a smaller type does nothing. The notes on [Acorn's C compiler](https://github.com/rob-smallshire/acorn-32016-notes/blob/main/c/compiler-faults.md) list them. The front end also refuses real constants above about 1e80.
- Programs can't call Panos's own procedures, such as `XWriteByte`. Only the C library is there.
- These parts of the library are missing: `fdopen`, `open`, `read`, `write`, `lseek`, `close`, `creat`, `isatty`, `sbrk`, `ecvt`, `fcvt`, `gcvt` and `cabs`.
- `getc` and `putc` can have 4 files besides the standard ones, as in Acorn's library.
- `sin` and the others are right to about 15 figures, but not always to the last.
