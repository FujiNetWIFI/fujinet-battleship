# Battleship on the Ohio Scientific Challenger 1P

`src/osic1p` is the client for the C1P (and Superboard II) with the FujiNet card.
It draws with the character ROM's own glyphs: the ROM's ship ($05-$08: bow, two
decks, stern) for a ship along a row, an arrow's head and a mast for one standing
in a column, a dot for the sea, a ring for a miss and a star for a hit. A 630
color board, when the card's CONFIG has color on, colors the screen the way the
CoCo 3 does: the sea blue, the ships grey, hits red, misses cyan, and each board's
name bar red while that player is the one to move (cyan otherwise). The 630
draws a cell's background as a dim version of its color, so text is color 0
(white on black). Without color the mover's name sits between arrows.

One source, two programs, `OSI_LAYOUT=24` (the stock 24x24 screen: two boards over
two, the ship trays in the four columns between them) and `48` (the Series 2's
48x12: the boards in a row, each with a column of ship sizes; with two players, and
while the fleet is placed, a board cell is two columns, as a 48x12 cell is three
times as tall as it is wide). `boot.s` is the disk's track 0: it asks the card for
the layout CONFIG saved and loads that program (24x24 when no card answers). The
Superboard III's 32x28 runs the 24x24 one.

    make osic1p-dist        build/osic1p/fbs.65d       (FUJINET_LIB = fujinet-lib with the osic1p target)
    make osic1p-rig         build/osic1p/fbs-rig.65d   for the private server below

Keys: `,` `.` left and right, `U` `D` up and down (or `-` `=`), RETURN or SPACE to
place, ready and fire, `R` to rotate a ship, ESC for the menu, RUB OUT. The
program loads at $1000 and needs the card's RAM at $2000-$7FFF (an 8K C1P). There
is no lobby on the C1P: Q at the table list puts CONFIG back as drive A and
restarts the ROM, whose D boots it.

The 630's tone generator plays the sounds: the Atari port's pitches, one voice,
and the bangs a divisor jumping about every millisecond. Without a 630 there is
no sound.

## The rig

`rig.sh STEPS OUTDIR` plays a scenario in FujiNet Go OSI's headless runner
(`osi_headless` of ~/Workspace/fujinet-go-osi-desktop: the C1P, the card and the
in-process FujiNet) against a private Battleship server in a network namespace,
never the live server: a disk is refused if it was built for the live one
(`make osic1p-rig` builds it for `http://127.0.0.1:8080/`). `PREFS=N` is CONFIG's
saved screen: 0 24x24, 1 48x12, 2 24x24 in color, 3 48x12 in color.
`scenarios/boot.inc` boots the disk from CONFIG; `shot @/NAME.ppm` in a scenario
writes OUTDIR/NAME.png. Besides the runner's steps a scenario can say
`include FILE`, `fire N` (N shots, each when the aiming cursor is up) and
`endgame TABLE` (the server ends that table's game; the player sees it after
their next shot).

    scenarios/title    the name prompt, the first run's help, the table list
    scenarios/duo      AI - 1 ON 1: ready, the fleet, 12 shots, the end      (real speed: minutes)
    scenarios/quad     AI - 3 BOTS: four boards, 8 shots, the end, the next round
    scenarios/screens  help, the in-game menu, leaving the table, quitting to the ROM
    scenarios/quit     quitting on to CONFIG (needs fujinet-firmware #2839 in the card)

`play.sh [24|48] [color]` plays it in the desktop's window against the same
private server. `boot.s` and `mkdisk.py` come from the card's `client/boot.s` and
`tools/mk65d.py`.
