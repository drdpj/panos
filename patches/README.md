# Panos 1.40 beyond 1999

Panos 1.40 accepts no time after 1999. This patch moves the limit to the end of 2099. It changes 481 bytes in one module of Panos, `TimeAndDate`, and moves nothing.

```sh
python year2000.py hard-disc.dat patched.dat
```

The input can be Panos's program file, `PanData`, or a disc image that has it in one piece. The output is a copy, so the input isn't changed. It needs Python and [panasm](https://github.com/rob-smallshire/panasm).

## With the patch

- Set the date with four digits in the year: `set date 23-dec-2026 12:34`. Acorn's `set` already understood that, but Panos then refused the time. **Two digits still work only for 84 to 99**, because that check is in `set`, which isn't changed.
- `show date` and `cat -full` give the year as two digits, as before: `23 Dec 26`.
- A standard time has the right century: `2026-12-23 12:34:00.00`.
- For programs that give Panos a year with two digits, 80 to 99 are 19xx and 00 to 79 are 20xx. They were all 19xx, and 00 to 09 were refused.
- 2000 is a leap year. 2100 isn't, and is refused.

## Tests

- **Recorded calls.** In 11,019 steps, the patched Panos does the same as the C in `../panos`, which has the same change. For 1980 to 1999 the patched and original Panos leave every byte the same.
- **A running system.** Booted from a hard disc in Beebium: setting the date, copying a file and listing its date before and after a restart, and the clock passing midnight into 29 February 2024 and 1 January 2000.
- **A Master**, also in Beebium. Panos sets its clock from the Master's, which has two digits for the year. In 2026 the original gives new files the year 1926, and the patched one 2026.
- **Not tested** on a real machine.

## Not changed

- **Econet.** Panos can take the time and files' dates from a file server, and works out the year as 1981 plus a number of four bits. So those stop at 1996.
- **Other programs** with their own copies of Acorn's date code, such as the Modula-2 compiler.
