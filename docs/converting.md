# Converting and testing

## Converting a module

1. List it with `show.py`, beside the 0.12 source of the same name.
2. Write the C in `panos/`, by the rules in [STYLE.md](../STYLE.md).
3. Record what Acorn's code does, in Beebium. `tests/acorn.py` loads the whole of 1.4 into the 32016 and calls the procedures directly. A module's own start must be called first if it fills in tables.
4. Run `lint.sh`, until it finds nothing.
5. `build.sh OUTPUT_FOLDER` builds the C both ways, as an ordinary program and as an x86 kernel (with `compile.py`, which compiles only what has changed). Then `test.sh` runs the tests, and types at the kernel (`tests/keys_*.py`).
6. Break the C on purpose, to see that the tests notice.

## How each module is recorded

The recordings are in `tests/`, so the tests need neither Acorn's program nor Beebium.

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

`tests/stand_ins.c` stands in for the procedures that these modules call but that aren't converted yet. It has one file, `!PError`, from `error_file.h`. That file is Acorn's. The tests also put stand-ins in place of three procedures of `File`, one of `Handler`, one of `Command` and four of `Loader`. `compile.py` gives the real ones other names for that.

Some modules also have notes on their recordings in [the findings](findings.md). How the interpreter and Acorn's programs are tested is in [Running programs](running-programs.md#how-it-is-tested), and the screen's tests are in [The BBC Micro's side](bbc.md#how-it-is-tested).

## Building and testing

| Script | Does |
|---|---|
| `lint.sh` | Applies the layout and looks for mistakes. `--check` changes nothing |
| `build.sh FOLDER` | Builds the ordinary program and the x86 kernel, `panos-x86.bin`, and then runs `test.sh`. `build.sh FOLDER build` leaves out the tests |
| `test.sh FOLDER` | Runs the tests on what `build.sh` built |
| `build_pi.sh FOLDER` | Builds the kernels for the Raspberry Pi, and puts what a memory card needs in `FOLDER/card` |
| `test_pi.sh FOLDER [MACHINE...]` | Runs the tests on what `build_pi.sh` built, on QEMU's `raspi3b`, `raspi0` and `raspi2b`, or only those that are named |
| `release/package.sh X86_FOLDER PI_FOLDER OUTPUT_FOLDER` | Makes the zip files of a release from what the two built |

`build.sh` needs gcc and Python, and `test.sh` needs QEMU's `qemu-system-i386` and Python. `build_pi.sh` needs Clang, lld, `llvm-objcopy` and Python, and `test_pi.sh` needs `qemu-system-aarch64` and Python. The comment at the top of each says which variables tell it where they are.

These type at a kernel in QEMU. `tests/typist.py` does the work for them.

| Test | What it tries | x86 | Pi |
|---|---|---|---|
| `keys_console.py` | Everything but files | yes | yes |
| `keys_command.py` | Panos's own prompt | yes | yes |
| `keys_programs.py` | Programs in 32016 code | yes | yes |
| `keys_ports.py` | The printer and the second serial port. The Pi has no printer port | yes | yes |
| `keys_files.py` | The commands for files, with three discs | yes | |
| `keys_card.py` | A memory card, with an ADFS disc in a file on it. The keyboard is plugged into a hub | | yes |

## On GitHub

- **`.github/workflows/build.yml`** runs on each push to `main` and each pull request. It builds everything once and makes the zip files. Then it tests those same builds in separate jobs: one for x86, and one for each of the three Pis. `lint.sh --check` is another job.
- **`.github/workflows/release.yml`** runs for a tag that begins with `v`, such as `v1.0`. It builds and tests nothing. It publishes the zip files that `build.yml` made for the same commit, with their SHA-256 sums, and only if all the tests of that have passed.

`release/make_release.sh v1.2` makes a release. It does nothing if the last commit hasn't passed its tests on GitHub. `git config core.hooksPath release` has git run `lint.sh` before each push, and stop if that finds anything.
