# The first native program

On 24 December 2026, `first.c` became the first program that Acorn's C compiler for Panos, from 1986, compiled to native x86 code. It printed:

```
11
```

| File | Is |
|---|---|
| `first.c` | The program |
| `first.icode` | What Acorn's compiler made of it: I-code, which it passes to a back end |
| `first-rif` | The native program, as Panos loaded and ran it. This is the file from that run |
| `listing.txt` | The code in it |

Acorn's compiler is a 32016 program, and ran in the interpreter. Its own back end makes 32016 code. This was made by a new back end, which is still being written. So `first-rif` may not run in later versions, if the format of native programs changes. `first.c` will.
