# The BBC Micro's side

Acorn's 32016 was a second processor. A BBC Micro did everything outside its memory, and programs could ask it for anything. `io/` is that, in portable C.

| File | Does |
|---|---|
| `io_byte.c`, `io_word.c` | `OS_BYTE` and `OS_WORD` |
| `io_memory.c` | The BBC Micro's memory, as far as programs look at it, and the variables of its operating system |
| `io_keyboard.c`, `io_keys.c` | The keyboard, with cursor and function keys |
| `io_vdu.c` | The VDU codes, all of which are obeyed but paged scrolling |
| `io_screen.c` | Text, in its window |
| `io_graphics*.c`, `io_plot.c`, `io_triangle.c` | Graphics, and text at the graphics cursor |
| `io_picture.c`, `io_shape.c`, `io_palette.c` | The dots of MODEs 0 to 6, the shapes of characters, and the colours |
| `io_teletext.c`, `io_teletext_shape.c` | MODE 7, as the SAA5050 chip draws it |
| `io_show.c` | Copies what has changed to the machine's picture, 50 times in a second. A program can move where the picture starts, for smooth scrolling |
| `io_ports.c`, `io_sound.c` | The printer, the serial port, and the four channels of sound. On a PC's speaker only one is heard at a time |
| `io_edit.c` | The job of Edit's 6502 code |

**`io/io_shapes.h` has the BBC Micro's own shapes of characters.** `make_shapes.py` makes it from the ROM of MOS 1.20, and for MODE 7 from the source of RISC OS. RISC OS changed `:` and `M`, so those are put back.

## How it is tested

**The screens are the same, dot for dot, as those of MOS 1.20 in Beebium.** `tests/real/screen_both.py` writes the same random bytes to both: text, colours, windows, every kind of `PLOT`, and pages of teletext. Then it compares every dot in the screen's memory, the picture that comes out, with its colours and what flashes, and the variables that programs can read. In eight runs of 200 screens, 1,597 were the same. The other 3 come from two things that the BBC Micro does and this doesn't:

- After VDU 5 and a new text window, the text cursor can go up past the top of the screen. The BBC Micro then writes in other parts of its memory.
- **MOS 1.20 has a fault when a text window scrolls down (VDU 11) in MODEs 3, 6 and 7.** If the whole screen has scrolled before, one row can be partly at the end of the screen's memory and partly at its beginning, and the end of that row is lost.

Acorn's demonstrations `fourier` and `slide` look right too.

`test.sh` checks one of those runs without a BBC Micro, from the sums in `tests/screen/sums.txt`. Of 27 mistakes planted in this code, it finds 24. One of the others makes no difference. The other two are in what isn't compared: how the cursor looks, and characters below 128 that are given another shape.

## Found in MOS 1.20 and Panos

- The graphics rules come from reading the ROM. For example, a line always starts at its lower or left end, whichever way it was drawn.
- `OS_WORD 9`, which reads the colour of a dot, also changes where the next relative `PLOT` starts from.
- When `PLOT 77` can't fill anything, the cursor before this one ends up a dot too high. From the top row it goes to the bottom one, so a triangle drawn next can be very wrong.
- `VDU 2` alone doesn't print, on Acorn's Panos too. Panos turns the printer off, and only `lp:` turns it on.
