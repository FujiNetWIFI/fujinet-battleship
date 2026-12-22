# Battleship on the ZX Spectrum

`src/zxspectrum` is the client for a ZX Spectrum (48K, 128K, +2, +2A, +3) with the FujiNet
card. It draws the Adam's 32x24 board on the Spectrum's own bitmap: a 768-byte map holds a
glyph a cell, and `src/zxspectrum/screen.asm` draws runs of it, each glyph 8 bitmap bytes
and one attribute (one ink, one paper, one BRIGHT). A second map can give a cell colours of
its own: a board's frame and name badge are red while it is that player's turn and cyan
otherwise, as the CoCo 3 dims the boards that aren't playing. The text is the Namco font.

    make zxspectrum         r2r/zxspectrum/fbs.tap: put it in slot 1 and boot it from CONFIG

The tape is a BASIC loader and the program at 8000h (code and data to about E5D5h,
variables to about F911h, the stack from FF58h down). The FujiNet card boots only 16K
cartridges until it loads tapes; FujiNet Go ZX Spectrum boots the tape from CONFIG's
slot 1. The 128K and later play the sounds on the AY (found by reading a register back); a
48K plays the loudest voice on the beeper through each frame's wait.

Keys: CAPS SHIFT 5-8 (or 5-8 alone) move, ENTER or SPACE fire, R rotates or refreshes,
BREAK or EDIT opens the menu, DELETE in the name. A Kempston joystick works too. Q in the
table list boots the game lobby (`/zx-spectrum/lobby.rom` from the host slot that has
apps.irata.online, as CONFIG's L does); with no such slot, or no answer, the card resets
into CONFIG.

## The glyphs

`mkart.py` makes `src/zxspectrum/charset.c` from the CoCo 3's tile sheet
(`support/coco/charset-16.image`, the packed copy of `charset-16.png`) and the Namco font
(`namco.fnt`, 96 glyphs from 20h). Each tile keeps its two most common Spectrum colours;
its `OVERRIDES` table fixes the ones that rule gets wrong (the frame, ships, hits, the
cursor), and `BOARD_ATTRS` holds the boards' red and cyan. The Makefile runs it before every
build. With Pillow it draws previews too:

    support/zxspectrum/mkart.py --preview build/zxspectrum/preview

## The rig

The rig runs the tape on the FujiNet Go Spectrum desktop's core (FUSE, the card's own
firmware and the in-process FujiNet, in real time), never against the live server: a
private Battleship server runs in a network namespace with the probe. The tape is the
release's own; the probe sets the prefs appkey's debug flag, so the game plays on
`http://127.0.0.1:8080/` (`src/main.c`'s `localServer`).

    (cd ~/Workspace/fujinet-go-spectrum-desktop && cmake --build build-tests --target zx_headless)
    support/zxspectrum/build.sh                     build/zxspectrum/zxprobe
    make zxspectrum
    support/zxspectrum/zxprobe.sh OUT support/zxspectrum/steps/SCENARIO.steps

`zxprobe.sh` builds the server (`SERVER`, default
`~/Workspace/servers/fujinet-game-system/battleship`) and runs it on port 8080 in
`unshare -rn`. `OUT` gets `probe.txt` (the log, PASS or FAIL last), `server.log`, the
pictures as PNG and any recordings as WAV. Env: `MODEL` (48k 128k plus2 plus2a plus3),
`NAME` (`-` for none), `HELP=1` (the help not seen yet), `TMO`, `NETNS=0` (no namespace and
no server: the quit scenario).

    steps/tables     CONFIG boots the tape: the table list
    steps/name       NAME=- HELP=1: typing, DELETE, then the first run's help
    steps/duo        AI - 1 ON 1: join, ready, place the fleet, fire until the game ends
    steps/quad       AI - 3 BOTS: four boards, 12 turns, the server ends the game
                     (/debugEndGame), on into the next round
    steps/timing     the answer to a key (KEYTIME), redraws (DRAWTIME)
    steps/sound      the cues through a game, recorded to sound.wav
    steps/joystick   the Kempston alone, through a turn
    steps/model      MODEL=...: a game on that model
    steps/quit       NETNS=0: Q in the table list boots the lobby from irata

The steps' verbs are listed at the top of `zxprobe.c`; `fire` and `shots` read the game's
state out of `_clientState` (by the map) to fire on cells not fired on yet.

## Playing it

In FujiNet Go ZX Spectrum, put `r2r/zxspectrum/fbs.tap` on its SD, mount it in CONFIG's
slot 1 and boot it. It plays on the production server.
