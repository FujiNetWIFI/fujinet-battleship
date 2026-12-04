# Battleship for the TRS-80 Model 4/4P

LS-DOS 6.3, with a FujiNet on the RS-232 port. There are two builds of the same game, one for each kind of FujiNet:

- **fujinet-nio** (`FUJINET=nio`, the default): a [fujinet-nio](https://github.com/fujinet-nio/fujinet-nio) at 19200
  baud, 8 data bits, odd parity, as [boot-trs80-4p](https://github.com/fujinet-nio/boot-trs80-4p) sets it up: LS-DOS
  booted from the FujiNet with no floppy, or from a floppy.
- **FujiNet** (`FUJINET=fujinet`): a FujiNet running fujinet-firmware's RS-232 build, at 19200 baud, 8 data bits, no
  parity. LS-DOS boots from a floppy or hard disk, and the game has the serial port to itself.

## Building

    make model4                                   # r2r/model4/FBS.CMD, for fujinet-nio
    make model4 LSDOS_DSK=/path/to/L631NEW.DSK    # and r2r/model4/fbs.img
    make model4 FUJINET=fujinet                   # r2r/model4-fujinet/FBS.CMD, for FujiNet

Needs z88dk (`zcc`, `z88dk-z80asm`), python3 and git, and sjasmplus for the fujinet-nio build.
`support/model4/build.sh` fetches checkouts at pinned commits into `_cache/model4/`; `NIO_LIB=<dir>`, `BOOT_4P=<dir>`
and `FN_LIB=<dir>` use local ones instead.

For fujinet-nio:

- **fujinet-nio-lib**: its headers, and the legacy appkey calls (`src/legacy/`) that keep the name, server and
  preferences in `persist:///FujiNet/*.key`, as fujinet-lib's appkeys do on other machines.
- **boot-trs80-4p**: `nioclient`, the Z80 FujiNet client that FMOUNT, FUJIDRV and CONFIG use. It is assembled for
  D000h and goes into FBS/CMD as a second segment.

For FujiNet:

- **fujinet-lib**: its FujiBus calls (`bus/fujiversal/`), network and appkey calls (`common/`), compiled into a
  library so only what the game calls is linked. fujinet-lib has no Model 4 platform: the build gives the 4 the Model
  II's settings (both are FujiBus over a serial port) in a copy of `fujinet-platform.h`, and `src/model4/fujinet/`
  supplies the port routines for the 4's UART (`portio.c`), as fujinet-lib's `bus/model2` does for the Model II's.

`fbs.img` (fujinet-nio only) is an LS-DOS data disk holding only FBS/CMD, as a raw 256-byte-sector image. It is made from LS-DOS 6.3.1's
own disk (`L631NEW.DSK`, from GmEsoft/LSDOS631L), which boot-trs80-4p uses but does not carry. Without it, copy
FBS.CMD over with `SERIAL` and `trs80put.py` (see boot-trs80-4p's README).

## Running

For FujiNet, copy FBS/CMD to an LS-DOS disk and run `FBS`.

For fujinet-nio, with the image in the FujiNet's `host:/images/`:

    FUJIDRV :1                                    (unless the drive already has the driver)
    FMOUNT :1 host:/images/fbs.img SS=256
    FBS

Q at the table list returns to LS-DOS Ready.

Controls: the arrows (or `,` `.` `-` `=`, or F1/F2 for up/down) move, SPACE or ENTER selects/fires/readies, `R`
refreshes/rotates, BREAK (or SHIFT+Up) opens the in-game menu, and `H`, `N`, `S` and `Q` are help, name, sound and
quit. Left arrow is also backspace when typing a name.

## Memory

LS-DOS loads programs at 3000h. The FujiNet code takes the top 8K:

| Address     | What                                                              |
|-------------|-------------------------------------------------------------------|
| 0000-2FFF   | LS-DOS                                                            |
| 3000-CFFF   | FBS: code, data, bss, and its stack growing down from D000h (40K) |
| D000-DFFF   | nioclient: code from D000h, buffers D900h-DFFFh                   |
| E000-       | FUJIDRV (when LS-DOS was booted from the FujiNet; HIGH$ is DFFFh)  |

So the game has 40K, not 50K, and uses about 26K of it: 20K of code and data, 6K of bss (the screen and its saved
copy are 3.75K of that). `support/model4/mkcmd.py` fails the build if the program would leave less than 512 bytes of
stack below D000h, and prints what is free; at present that is about 14K.

Nothing else may live in D000h-DFFFh: an LS-DOS driver or filter loaded high (KSM, a spooler, MEMDISK) that sits
below E000h is overwritten when FBS loads. CONFIG/CMD has the same rule.

## How it works

- **Screen** (`console.c`): a back buffer of video codes, sent a changed row at a time with `@VDCTL` function 9.
  The 4's character set has no line characters, and its reverse video would turn off the 2x3 block graphics
  (80h-BFh), so frames are block graphics in half a cell, hits are `><`, misses `()`, and the active player's badge
  is a solid bar (`graphics.c`).
- **Keyboard**: `@KBD`, which does not wait.
- **Time**: a task in LS-DOS task slot 8, run every 33.33 ms, counts 30 ticks a second. It is taken out of the task
  table before the program leaves (`termExit`, also called if `main` ever returns).
- **Sound**: the Atari port's sounds as pulses on the speaker (port 90h), one voice: square-wave tones, and a
  shift register for noise. Interrupts are off for a note at a time, except in the cursor and countdown sounds; the
  game's clock is given back the ticks it missed, LS-DOS's is not. At start-up half a second goes to timing the
  pulse loop against the clock, which sets the pitch whatever the CPU speed.
  `@SOUND` is not used: with `SYSTEM (FAST)` its shortest tone is a third of a second.
- **fujinet-nio** (`nio/fujinet.c`): HTTP GET is the NetworkDevice's Open, Read (polled while the reply says "not
  ready") and Close, built by hand and sent through `nioclient`'s `nio_request` at D003h.
- **FujiNet** (`fujinet/fujinet.c`): fujinet-lib's `network_open`, `network_read` and `network_close`, and its
  appkey calls, as the Model II port makes them. `fujinet/portio.c` drives the UART: polling loops timed for the 4
  MHz Z80 count the timeouts in milliseconds, and the SLIP framing is fujinet-lib's `bus/portslip`.
- In both builds interrupts are off during an exchange (the UART has no FIFO), so LS-DOS's clock and the game's
  countdown slow a little while the game talks to the server, and a key pressed and let go entirely within an
  exchange can be missed. The program, its stack and its memory map are the same in both: 3000h-CFFFh. The FujiNet
  build leaves D000h and up alone, so it needs only that LS-DOS's HIGH$ is at least CFFFh.

## sccz80

sccz80 (z88dk 20251002) miscompiles a `?:` whose condition is an `||`, such as `(r == 0 || r == 9) ? a : b`: it
loads 0 or 1 and then branches on a carry flag left over from the comparison. `graphics.c` uses `if`s instead. The
shared code has no such expression (checked by compiling it to assembly).

## Testing without a 4P

MAME's `trs80m4p` with boot-trs80-4p's `tools/mame4p.py`, its serial port bridged (`tools/ptybridge.py`) to a pty
pair whose other end is the fujinet-nio POSIX build (`FN_SERIAL_PORT=<pty> ./fujinet-nio`), or for the FujiNet build
fujinet-firmware's PC build for RS-232 (`FUJINET_TARGET=RS232`, with `[Serial] port=<pty>` and `baud=19200`, and
`[BOIP] enabled=0`, in its `fnconfig.ini`; MAME's pty set to no parity). The disk MAME boots must have free space: a
completely full LS-DOS disk made FBS hang while loading.
