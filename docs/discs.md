# Discs

| File | Does |
|---|---|
| `disc/filing.h` | What every kind of disc can do, and the errors |
| `disc/adfs*.c`, `disc/fat*.c` | The two kinds |
| `disc/filing_device.h` | What `adfs:` and `host:` do with names |
| `disc/filing_driver.c`, `filing_file.c` | What `File` can ask of them |
| `disc/filing_open.c` | The files that are open. `panos/file_stream.c` reaches them through `machine.h` |
| `disc/filing_place.c`, `filing_name.c` | Finds where a name leads, and changes names to and from those on the disc |
| `disc/blocks.c` | Makes sectors of 256 bytes from a disc's blocks of 512. The x86 kernel and the Pi both use it |
| `disc/file_disc.c` | A disc that is a file on a FAT disc |
| `x86/ata.c`, `pi/card.c` | The PC's hard discs, and the Pi's memory card |
| `system/discs.c` | Finds which kind each disc is |
| `tests/disc/device_test.py` | Makes random changes through `File`, and compares each result with a list of what should be there |
| `tests/disc/stream_test.py` | The same for streams, with up to four open at once |
| `tests/disc/adfs_test.py` | Makes the same changes with the C and with AcornDiskWrangler, and compares every byte. Also stops in the middle of changes |
| `tests/disc/fat_test.py` | Makes changes to discs from `mkfs.fat`, and checks them with `fsck.fat` and `pyfatfs` |

## Discs in QEMU

To use discs with the x86 kernel in QEMU, add up to four to its command. ADFS discs are the drives of `adfs:`, and FAT ones those of `host:`, from 0:

```
-drive file=panos.dat,format=raw,if=ide
-drive file=fat:rw:FOLDER,format=raw,if=ide
```

## An ADFS disc in a file

If the first FAT disc has a file `panos.dat` in its main directory, that is an ADFS disc too. This is so on every machine. So the memory card of a Raspberry Pi needs only ordinary files: the card is `host:`, and the file on it is `adfs:`.

- The file can be in up to 64 pieces on the FAT disc. If it is in more, it isn't used.
- Panos finds where the file is when it starts, and nothing may move it after that. So `panos.dat` is then locked: Panos won't delete, rename or replace it.

## Using them

- Every change is written at once, in such an order that if the machine stops, at most some space is lost.
- In the prompt: `cd host:$`, `dir`, `dir $...*-text`, `copy *-old *-new`, `cat FILE`, `save FILE TEXT`, `rename`, `delete` and `mkdir`. `adfs::1.$.Src` is on the second ADFS disc.
- `Hello-mod` is `_mod.Hello` on an ADFS disc, as Acorn's Panos had it, and `Hello.mod` on `host:`.
- Panos can't use every name that a PC can. A file whose name is too long or has a space is shown by a name made from its short one, such as `ALONGN!1-TXT`, and that works in commands too.
- `type FILE` reads a file through a stream, and `append FILE TEXT` adds a line with one. `cat` loads the whole file.
- A file that is open for writing can't be opened again, deleted, renamed or replaced. Up to 16 can be open.
- On an ADFS disc a file has to be all in one place. One that grows moves to the longest free piece of the disc, if what follows it isn't free.
- In the FAT code itself, a dot in a name is `/`: `README.TXT` is `README/TXT`. A file's date is kept, but not other load and execution addresses.
- An image of a double-sided floppy (`.adl`) can't be used, as it isn't in the disc's own order.
- AcornDiskWrangler sets the attribute bits in a directory's own copy of its name. Acorn's ADFS doesn't, and nor does this.
