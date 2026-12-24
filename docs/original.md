# The original program

What Acorn's Panos 1.4 is, and how it was read.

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
