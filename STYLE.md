# Rules for the C

The code is for people to read. Someone who knows C, but not the 32016 or Modula-2, should be able to follow it.

`lint.sh` applies the layout and checks for mistakes. Run it before the tests. It must finish with no warnings.

## Layout

- `.clang-format` decides the layout. Don't argue with it by hand.
- One statement on each line, and one variable in each declaration.
- Lines are at most 100 characters.
- Every `if`, `for` and `while` has braces.

## Size

- **One job for each function.** If its comment needs the word "and" to say what it does, it may be two functions.
- A function has at most 45 lines and, if possible, no more than three levels of nesting. `lint.sh` checks the length. A plain table, such as one `switch` with a line for each case, may be longer.
- A file has at most about 300 lines, and one subject. Split a longer Acorn module into files with names that begin the same, such as `store.c` and `store_free.c`. What they share goes in a private header.

## Names

- Public procedures are `Module_Procedure`, with Acorn's names where they are known. If the name is ours, the comment says so.
- Everything else is lower case, in whole words: `free_before`, not `fb`. `i` is fine for a loop.
- Private functions and variables are `static`.
- A number with a meaning gets a name, in an `enum`. Character codes can stay as characters.
- Yes-or-no values are `bool`.
- Numbers are `uint32_t`, `int32_t` and so on. Don't give them other names, such as Modula-2's `CARDINAL`.
- A `typedef` is for a type that means something more than its size: `result_t` is negative for an error, `address_t` is a place inside Panos, and `stream_t` is an open stream. The type of a procedure may have one too. Their names are lower case and end in `_t`.

## Comments

- Each file begins with what it is for, the Acorn module it comes from, and what is left out.
- Each function has a comment above it that says what it does, for someone who hasn't read the body. It includes what it returns if that isn't plain, and when it fails.
- Inside a function, say **why**, not what the line does.
- Data structures are explained where they are declared.
- Write whole, plain sentences.

## Fidelity to Acorn's code

- The comment above each converted function ends with the original address: `Acorn: 0174C`. Two addresses mean that two procedures became one.
- The C must do what Acorn's code does, faults included. A fault that is kept is marked `FAULT:`, with what it does and what would be right.
- Where the C differs on purpose, it is marked `DIFFERENT:`, with the reason.
- Structure it as good C. It need not follow the order of the 32016 instructions.

## Portability

- `panos/` is freestanding: no operating system and no C library, only `<stdint.h>` and `<stdbool.h>`.
- Anything about the machine goes through `panos/machine.h`. Only `x86/` and `pi/` may touch hardware.
- Addresses inside Panos are `address_t`, which has 32 bits. Use `AT` to turn one into a pointer.

## Tests

- Every converted function is compared with Acorn's own code, run in Beebium.
- Then break the C on purpose, and see that a test fails.
