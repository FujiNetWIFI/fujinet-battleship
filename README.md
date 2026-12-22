# Fuji Battleships
This is a WIP cross platform game client for the Fuji Battleships server.



### Supported Platforms
* **Apple II**
* **Atari**
* **CoCo** and **Dragon**
* **Coleco Adam**
* **MS-Dos**
* **NES** (FujiNet NES cartridge)
* **ColecoVision** (FujiNet ColecoVision cartridge)
* **Heathkit H89** (H89 FujiNet card; HDOS and CP/M)
* **TRS-80 Model II** (Pickles & Trout CP/M)
* **TRS-80 Model 4/4P** (LS-DOS 6.3, FujiNet or fujinet-nio over RS-232)
* **Tesla PMD 85** (all models; FujiNet over the DriveWire Becker port)
* **ZX Spectrum** (48K, 128K, +2, +2A, +3; FujiNet ZX Spectrum card)
* **C64** (WIP)
* **Sega Master System**, **Atari 7800**, **Atari 5200** (FujiNet cartridges; not currently building)
* **Odyssey 2 / Videopac** (FujiNet O2 cartridge): see [o2/README.md](o2/README.md)
* *Please contribute to add more!*

### To Build
1. Review/edit the Post Build and the emulator start commands in `Makefile`
2. To build and test: `make [platform]`
3. Platforms: **apple2** **atari** **adam** **coco*** **dragon** **msdos** **nes** **coleco** **h89-cpm** **h89-hdos** **model2** **model4** **pmd85** **zxspectrum** **c64***

### C64
To test in VICE, run support/c64/fuji_mock_network.py and make as follows:
* `make c64 VICE=1`

### CoCo
The distribution disk includes two binaries and a small loader to detect Coco 1/2 or 3 and run the appropriate binary. You may also build just one binary for testing.
* 	CoCo 1/2: 		`make coco`
* 	CoCo 3: 		`make coco3`
*   Combined Disk:  `make coco-dist`
*   Test Disk:      `make coco-dist test-coco-dist`

### NES
Built with cc65:
* `make nes`

The output is `r2r/nes/fbs.nes` (NROM, 32K PRG + 8K CHR), stamped with the "FUJI" claim the cartridge needs. The art is the MS-DOS sheet converted by `src/nes/mkchr.py`, which runs before every build. Test in MAME with the FujiNet NES slot against fujinet-pc:
* `make nes-smoke EXPECT="FUJI BATTLESHIP" [SCRIPT="a,wait5,select+start"] [SNAP=/path/shot.png]`
* `make nes-play`

Controls: d-pad moves, A selects/fires, B refreshes/rotates, START opens the in-game menu, SELECT changes name, SELECT+A help, SELECT+B sound, SELECT+START quit.

### Sega Master System
Does not currently build: fujinet-lib has no SMS bus. Built with z88dk (`zcc +sms`):
* `make PLATFORMS=sms sms`

The output is `r2r/sms/fbs.sms`, a flat 32K image stamped with the "FUJI" claim the cartridge needs. The art is the CoCo 3's 16-color sheet, which Mode 4 shows without losing a color; `src/sms/mktiles.py` converts it, with the MS-DOS font for text, before every build. Test in MAME's `sms1` driver with the FujiNet slot against fujinet-pc (BoIP on 127.0.0.1:9995):
* `make sms-smoke EXPECT="FUJI BATTLESHIP" [SCRIPT="b1,wait5,b2+up,snap"] [SNAP=/path/shot.png]`
* `make sms-smoke NOTHROTTLE= ...` for a live game: the server's lobby countdown runs on wall-clock time
* `make sms-play`

Controls: d-pad moves, 1 selects/fires/readies, 2 refreshes/rotates, Pause opens the in-game menu. Holding 2 shifts: 2+Up help, 2+Down sound, 2+Left/Right change name, 2+1 quit.

### Heathkit H89
Built with z88dk (`zcc +hdos` / `zcc +cpm`). Both builds share `src/h89`:
* HDOS: `make h89-hdos` makes `r2r/h89-hdos/fbs.abs`, and `fbs.h8d`, a 100K H17 disk holding `FBS.ABS`: `MOUNT SY1:` then `RUN SY1:FBS.ABS`
* CP/M: `make h89-cpm` makes `r2r/h89-cpm/fbs.com`, and `fbs.h8d`, an H17 disk holding `FBS.COM`: `B:FBS`

The disks need z88dk's `z88dk-appmake` on the PATH. The game draws on the H19 terminal in 80x24 with its graphics characters, reverse video and cursor addressing, and sends only what changes on screen, since the console runs at 9600 baud. Test it in FujiNet Go H89 (`~/Workspace/fujinet-go-h89-desktop`), with the disk in drive 2 beside its HDOS 2.0 or 64K CP/M boot disk.

Controls: the keypad arrows (or `,` `.` `-` `=`) move, SPACE or RETURN selects/fires/readies, `R` refreshes/rotates, ESC (or f1-f5) opens the in-game menu, and `H`, `N`, `S` and `Q` are help, name, sound and quit. Quitting returns to HDOS or CP/M.

### TRS-80 Model II
Built with z88dk (`zcc +cpm`) for Pickles & Trout CP/M, from `src/model2`: `make model2` makes `r2r/model2/fbs.imd`, an 8" disk holding `FBS.COM`: `B:FBS`. It is the H89's 80x24 board, drawn with the Model II's graphics characters and reverse video.

Controls: the arrows (or `,` `.` `-` `=`, or F1/F2 for up/down) move, SPACE or ENTER selects/fires/readies, `R` refreshes/rotates, ESC or BREAK opens the in-game menu, and `H`, `N` and `Q` are help, name and quit. There is no sound: the Model II has no speaker. Quitting loads the Model II lobby.

### TRS-80 Model 4/4P
Built with z88dk for LS-DOS 6.3, from `src/model4`, in two variants. `make model4` is for a [fujinet-nio](https://github.com/fujinet-nio/fujinet-nio) on the RS-232 port, built against fujinet-nio-lib and talking through the FujiNet client from [boot-trs80-4p](https://github.com/fujinet-nio/boot-trs80-4p): it makes `r2r/model4/FBS.CMD`, and with `LSDOS_DSK=<L631NEW.DSK>` also `fbs.img`, a raw LS-DOS data disk holding it: `FMOUNT :1 host:/images/fbs.img SS=256`, then `FBS`. `make model4 FUJINET=fujinet` is for a FujiNet with the RS-232 firmware, built against fujinet-lib with the 4's own serial port code: it makes `r2r/model4-fujinet/FBS.CMD`, to copy to an LS-DOS disk. Neither is in `PLATFORMS`, since they are not mekkogx builds. The game has 3000h-CFFFh (40K, stack included), below the nio client at D000h and FUJIDRV at E000h; see [src/model4/README.md](src/model4/README.md).

Controls: the arrows (or `,` `.` `-` `=`, or F1/F2 for up/down) move, SPACE or ENTER selects/fires/readies, `R` refreshes/rotates, BREAK opens the in-game menu, and `H`, `N`, `S` and `Q` are help, name, sound and quit. Quitting returns to LS-DOS Ready.

### Tesla PMD 85
Built with z88dk (`zcc +pmd85`, 8080) from `src/pmd85`, for all models (1, 2, 2A and 3), with FujiNet on the DriveWire Becker port:
* `make pmd85` makes `r2r/pmd85/fbs.bin`, loaded and started at 0000h, and `fbs.rmm`, a ROM module image that boots by itself on models 2 and up (on model 1: `JOB 000001100000`)
* `make pmd85 PMD85_SOFT_TIMER=1` makes `fbs-soft.bin` and `fbs-soft.rmm`, which time the game with busy waits instead of the 8253, for a PMD 85 whose 8253 reads unreliably
* `make pmd85-both` makes both

Controls: the arrows (or `,` `.` `<` `>`, or `|<-` `->|` for up/down) move, SPACE or EOL selects/fires/readies, `R` refreshes/rotates, `K0` opens the in-game menu, and `H`, `N`, `S`, `C` and `Q` are help, name, sound, colours and quit.

### ZX Spectrum
Built with z88dk (`zcc +zx`) from `src/zxspectrum`, for the 48K, 128K, +2, +2A and +3 with the FujiNet card, against fujinet-lib's zxspectrum target (on main):
* `make zxspectrum` makes `r2r/zxspectrum/fbs.tap`, a BASIC loader and the program at 8000h

The board is the Adam's 32x24, drawn on the Spectrum's bitmap with one ink and one paper a cell, in the CoCo 3's colours: the active board's frame and name badge red, the others cyan. The text is the Namco font. `support/zxspectrum/mkart.py` makes the glyphs (`src/zxspectrum/charset.c`) from the CoCo 3 art before every build; `--preview DIR` draws them. The 128K and later play the sounds on the AY, a 48K on the beeper. The card boots only 16K cartridges until it loads tapes, so play it in FujiNet Go ZX Spectrum: put the tape on its SD, mount it in CONFIG's slot 1 and boot it. `support/zxspectrum/README.md` has the test rig.

Controls: CAPS SHIFT with 5-8 (or 5-8 alone, or `,` `.` `-` `=` with SYMBOL SHIFT) move, ENTER or SPACE selects/fires/readies, `R` refreshes/rotates, BREAK (or EDIT) opens the in-game menu, and `H`, `N`, `S` and `Q` are help, name, sound and quit; a Kempston joystick works too. Quitting boots the game lobby, or CONFIG without one.

### Atari 7800
Does not currently build: fujinet-lib has no 7800 bus. Built with cc65 (the linker config and romstamp are in `mekkogx/`):
* `make PLATFORMS=atari7800 atari7800`

The output is `r2r/atari7800/fbs.bin` (32K at $8000, for the cartridge) and `r2r/atari7800/fbs.a78` (for MAME), stamped with the "FUJI" claim and checked for stores to $00-$1F. The screen is the shared MARIA text and tile engine (`src/atari7800/maria.s`); `src/atari7800/mkchr.py` fits the MS-DOS art into its 128 tiles and two palettes before every build. Sound is the cartridge's POKEY. Test in MAME with the FujiNet 7800 cartridge against fujinet-pc:
* `make atari7800-smoke EXPECT="FUJI BATTLESHIP" [SCRIPT="until:ai_-_1_on_1,down,fire"] [SNAP=/path/shot.png] [A7800_SYSTEM=a7800p]`
* `make atari7800-play`

Controls: joystick moves, button 1 selects/fires, button 2 (or RESET) refreshes/rotates, PAUSE opens the in-game menu, SELECT changes name, SELECT+1 help, SELECT+2 sound, SELECT+PAUSE quit.

### Atari 5200
Does not currently build against fujinet-lib. Built with cc65 (the linker config and romstamp are in `mekkogx/`):
* `make PLATFORMS=atari5200 atari5200`

The output is `r2r/atari5200/fbs.bin`, a flat 32K image at $4000-$BFFF for the cartridge and MAME's `-cart`, checked for the "FUJI" claim and for stores into the cart window. The screen is the Atari 8-bit's: ANTIC mode 4 with `support/atari/charset.fnt`, its charset copy, screen and player graphics in the top 4K of RAM. Test in MAME's `a5200` driver with the FujiNet 5200 cartridge against fujinet-pc:
* `make atari5200-smoke EXPECT="FUJI BATTLESHIP" [SCRIPT="until:ai_-_1_on_1,down,fire"] [SNAP=/path/shot.png]`
* `make atari5200-play`

Controls: stick moves, top fire (or # or START) selects/fires/readies, lower fire (or 1) refreshes/rotates, PAUSE (or *) opens the in-game menu, 2 help, 3 sound, 4 changes name, 5 quit. Name entry is an on-screen keyboard: top fire types, lower fire or * deletes, the digits type themselves, START or # accepts.

### Build Output - in /r2r

The "Ready 2 Run" output files will be in `./r2r`, which can be copied to a TNFS server, etc.

This project uses the MekkoGX Makefiles platform, which should automatically download the Fujinet-Lib dependency.


# Server / Api details

Please visit the server page for more information:

https://github.com/FujiNetWIFI/servers/tree/main/fujinet-game-system/battleship#readme
