# Quick start

This is Panos 1.40, the operating system that Acorn made for the 32016 second processor of the BBC Micro. It runs in an emulator on any computer, or on a Raspberry Pi. Get a zip file from the [releases](https://github.com/drdpj/panos/releases) and unpack it.

## In an emulator

1. Get [QEMU](https://www.qemu.org/download/). On Debian, Ubuntu or a Raspberry Pi: `sudo apt install qemu-system-x86`. On a Mac: `brew install qemu`.
2. Unpack `panos-x86.zip`.
3. Run `start.cmd` on Windows, or `sh start.sh` on anything else.

## On a Raspberry Pi

It is for the Pi 1, Zero, 2 and 3. It isn't for the Pi 4 or 5, whose chips are different. **It hasn't been tried on a real Pi yet, only on QEMU's.** Please say in an [issue](https://github.com/drdpj/panos/issues) how it goes.

1. Format a memory card as FAT32. This removes what is on it.
2. Get `bootcode.bin`, `start.elf` and `fixup.dat` from [Raspberry Pi's firmware](https://github.com/raspberrypi/firmware/tree/master/boot), and put them on the card. They start every Pi.
3. Unpack `panos-raspberry-pi.zip`, and put all of its files on the card too, not in a folder.
4. Plug in a screen and a USB keyboard, then the card, and then the power.

A Pi doesn't know the date. Set it with `set date 24-dec-2026 12:00`.

You can also use a serial cable on pins 8 and 10, at 115,200 baud. What is written on the screen goes there as text, and what you type there works too.

## At the prompt

Panos shows `->` when it is ready. Try these:

| Type | What it does |
|---|---|
| `.help` | Lists the commands that are built in. They all begin with a dot |
| `cat` | Lists the files in this directory |
| `adfs::0.$.PanosDemos.fourier` | Draws curves |
| `.swd adfs::0.$.PanosDemos` | Goes to the directory of Acorn's demonstrations |
| `slide` | Acorn's demonstration of the 32016. This one needs the directory above |
| `edit cWorld-c` | Opens Acorn's editor on a file, in `adfs::0.$.PanosTests`. Shift-Esc shows help. Shift-F3, then Y and Return leave it |
| `pc:dir pc:` | Lists the programs that aren't Acorn's, but part of this project |

- **Names of files** end with a minus and a kind, such as `cWorld-c`. To run a program, leave out `-rif`.
- **`adfs:`** is Acorn's hard disc, which is the file `panos.dat`. What you change there is kept.
- **`host:`** is the memory card of a Pi. In QEMU it can be a folder: add `-drive file=fat:rw:FOLDER,format=raw,if=ide` after the start command. In names there, a dot becomes a minus: `notes.txt` is `notes-txt`.

## Keys

| Key | On the BBC Micro |
|---|---|
| Esc | Escape. It stops a program |
| F1 to F9, and F10 | f1 to f9, and f0 |
| End | Copy |
| Backspace | Delete |
| Ctrl-U | Deletes the line |

The layout is a UK one.

## Compiling a program

The disc has Acorn's compilers for C, Pascal and FORTRAN 77, and Lisp. It also has a small program for each. This is for C:

```
.swd adfs::0.$.PanosTests
pc:type cWorld-c
cc cWorld
link cWorld c,pas
cWorld
```

These are Acorn's own compilers. They make code for the 32016, which Panos runs with an interpreter, as it does the compilers.

To make a program of your computer's own code instead, type `pc:native` first. That is for C and Pascal. See [Native code](https://github.com/drdpj/panos/blob/main/docs/native.md).

## Building it yourself

See the [README](https://github.com/drdpj/panos#building-and-testing).
