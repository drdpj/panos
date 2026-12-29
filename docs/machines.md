# Machines

Panos runs on an x86 PC and on some Raspberry Pis, both from the same source. **Both have only been run in QEMU.** [QUICKSTART.md](../QUICKSTART.md) is the shortest way to try either.

## Another machine

`hardware/hardware.h` is all that the rest needs from a machine: where the picture is, a clock, keys, discs by the block, and a few more. `system/` starts Panos with it, and is the same everywhere. So a new machine needs one folder, and a line in `build.sh` or a script like `build_pi.sh`. A 64-bit processor will do, as an address in Panos is a 32-bit number counted from `Machine_Base`, and never a pointer. The tests run in a 64-bit program too. There are three such layers now:

| Folder | Machine |
|---|---|
| `x86/` | A PC that starts by itself |
| `pi/` | A Raspberry Pi 1, Zero, 2 or 3, as 32-bit or AArch64 code |
| `tests/programs/run_tool.c` | An ordinary program, with no picture |

| File | Does |
|---|---|
| `system/system.c` | Starts everything. Panos and its programs have 16 MB from `Machine_Base`. On x86 that is the first 16 MB, and the kernel is above it. On the Pi it begins at 64 MB, and the kernel is below it |
| `system/machine.c` | The calls in `panos/machine.h`, which the converted modules make |
| `system/programs.c`, `program_events.c`, `program_module.c` | Runs each command of the prompt as a program, for `Handler`, and passes programs in 32016 code on to `programs/` |
| `system/pc_device.c` | The device `pc:`. Its files are the programs in the kernel, which are the commands of the small prompt |
| `system/prompt.c`, `*commands.c` | The small prompt, and its commands. `prompt.c` lists them |
| `system/clock.c`, `discs.c` | Sets the clock, and finds which kind each disc is |

`panos/way_out.h` is a way to leave several procedures at once, like the C library's `setjmp` and `longjmp`. It uses the compiler's own, but Clang has none that works for AArch64, so `pi/support64.S` has that.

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
| `x86/sound.c`, `date.c`, `ata.c` | The speaker, the date, and hard discs, with `disc/blocks.c` |

To try it: `qemu-system-i386 -kernel panos-x86.bin`. It needs a disc for Acorn's programs: see [Discs](discs.md#discs-in-qemu). On Windows, `x86\try.cmd panos-x86.bin` does the same at twice the size, for a screen with small pixels. Add `-append tests` to run the tests first (`-append "tests share1"` runs a third of them, and `test.sh` runs all three at once), or `-append prompt` for the small prompt instead of Panos's. At Panos's prompt, `.help` lists what is built in, and `pc:dir pc:` the programs in the kernel. Acorn's `!Panos` sets a path without `pc:`, so put `pc:` before their names if there is one. `store:` has the files in memory. `tests/typist.py` presses the keys through QEMU's monitor, then checks a copy of the screen's text and the cursor.

For the printer, add `-parallel file:printed.txt`. For `rs423:`, add `-serial null` and then another `-serial`, such as `-serial tcp:127.0.0.1:5555`.

Each command runs as a program of its own. If it signals an error, or the processor finds something wrong, `Handler` reports that, with the place, and the prompt goes on. Escape ends a command too. Events reach a command only while Panos waits for a key. A program in 32016 code gets them at any time.

## The Raspberry Pi

This is for the Raspberry Pi 1, Zero, 2 and 3. It isn't for the Pi 4 or 5, whose chips are different. **It has never run on a real Pi.**

`build_pi.sh` makes these from the same source, with Clang and lld:

| File | Is |
|---|---|
| `kernel.img`, `kernel7.img` | 32-bit code. The two are the same. It is ARMv6 code, which the first Pi needs and the later ones can run |
| `kernel8.img` | AArch64 code. A Pi 3 runs this, unless `arm_64bit` is 0 in `config.txt` |

They are in the folder `card`, with `config.txt` and `cmdline.txt`. The words in `cmdline.txt` are the options, such as `tests` and `prompt`, which are the same as for x86.

| File | Does |
|---|---|
| `pi/boot32.S`, `boot64.S` | Starts the processor, and has the entries for interrupts |
| `pi/support32.S`, `support64.S` | What the compiler and `panos/way_out.h` need |
| `pi/kernel.c` | Starts the rest |
| `pi/memory32.c`, `memory64.c` | The tables that say what kind of memory is where. Without them the processor doesn't use its caches, and is very slow |
| `pi/mailbox.c` | Asks the graphics chip for things. It looks after the screen, the clocks and the power |
| `pi/picture.c` | A picture with 256 colours, as large as the screen allows |
| `pi/text.c` | A copy of the text on the screen, for Panos and `tests/typist.py` |
| `pi/keyboard.c` | A USB keyboard with the UK layout. The keys are as on x86. Its lights don't work |
| `pi/usb.c`, `usb_device.c`, `usb_transfer.c` | Starts USB, goes through hubs to find keyboards and mice, and moves the data |
| `pi/card.c` | The memory card |
| `pi/serial.c`, `pins.c` | The two serial ports, and what the pins do |
| `pi/serial_type.c` | Types what arrives at the first of them |
| `pi/sound.c` | Notes on the headphone socket. The Pi Zero has none |
| `pi/timer.c`, `exceptions.c` | The timer, interrupts, and what the processor finds wrong |

- **The keyboard must be plugged in at the start.**
- The first serial port is on pins 8 and 10, at 115,200 bits a second. It has a copy of what is written to the screen, and what arrives there is typed. So a Pi needs no screen or keyboard.
- `rs423:` is the second serial port. QEMU has it, but a real Pi has no pins left for it.
- There is no printer port, and no clock. Set the date with `set date 24-dec-2026 12:00`.
- The card is the only disc, but [a file on it](discs.md#an-adfs-disc-in-a-file) can be another.

### In QEMU

QEMU loads a raw 32-bit image at another address than a real Pi does. So the 32-bit kernel needs the ELF file there, and the AArch64 one needs `kernel.img`. With `FOLDER` as the one that was given to `build_pi.sh`:

```sh
qemu-system-aarch64 -M raspi3b -kernel FOLDER/64/kernel.img -device usb-kbd
qemu-system-aarch64 -M raspi2b -kernel FOLDER/32/kernel.elf -device usb-kbd
```

`raspi0` is the Pi Zero, and takes the same file as `raspi2b`. For a memory card, add `-drive file=card.img,format=raw,if=sd`. QEMU wants its size to be a power of 2.

### How it is tested

`test_pi.sh` runs the tests in QEMU, on `raspi0` and `raspi2b` with the 32-bit code and on `raspi3b` with AArch64. All the recorded tests pass on each. So do the tests that type with a USB keyboard, also through a hub, and those of a memory card and the second serial port. The picture was the same as the x86 kernel's, dot for dot, in the cases that were compared.

These could not be tried, as QEMU doesn't have them:

- Sound.
- A slow keyboard behind a fast hub, as on a Pi 2 or 3. USB calls that split transactions.
