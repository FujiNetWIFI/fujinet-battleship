#!/usr/bin/env bash
# rig.sh STEPS OUTDIR -- a scenario on the C1P disk in FujiNet Go OSI's headless
# runner (osi_headless: the emulated C1P with the FujiNet card and the
# in-process FujiNet) against a private Battleship server, in a network
# namespace: never the production server, which isn't even reachable from it.
#
# The runner boots CONFIG from the card, which mounts the disk from the SD
# folder; scenarios/boot.inc does that and STEPS go on from the game's start.
# In STEPS, "shot @/NAME.ppm" writes OUTDIR/NAME.png, and three lines are this
# script's, not the runner's:
#   include FILE   the steps of scenarios/FILE
#   myturn [duo]   wait for the aiming cursor
#   fire N [duo]   N shots, each when the aiming cursor (a +; [] in 48x12's
#                  two-column cells, so "duo" for a two-player game) is up:
#                  one to the right, a row down every tenth, RETURN
#   endgame TABLE [duo]  the player fires once more, and in the next player's
#                  turn the server ends TABLE's game, the player winning
#                  (/debugEndGame); then the result (all end in "!") is up.
#                  Not in the player's own turn: the client asks the server
#                  nothing while it waits for a shot, and the server takes a
#                  shot after the end and goes on to the next round.
#
# Env:
#   DISK    the disk (default build/osic1p/fbs-rig.65d: make osic1p-rig), built
#           for http://127.0.0.1:8080/
#   PREFS   CONFIG's saved screen settings: 0 24x24 (default), 1 48x12, 2 24x24 in
#           color, 3 48x12 in color (the 630 board is always there)
#   TMO     seconds before the runner is stopped (default 900)
#   SERVER  the server's source (default ~/Workspace/servers/fujinet-game-system/
#           battleship)
#   OSI     the desktop's tree (default ~/Workspace/fujinet-go-osi-desktop, built
#           in build-gnome)
#   RUNNER  another runner of the same steps (default the desktop's osi_headless)
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
STEPS=$(realpath -m "$1")
OUT=$(realpath -m "$2")
DISK=$(realpath -m "${DISK:-$HERE/build/osic1p/fbs-rig.65d}")
SERVER=${SERVER:-$HOME/Workspace/servers/fujinet-game-system/battleship}
OSI=${OSI:-$HOME/Workspace/fujinet-go-osi-desktop}
RUNNER=${RUNNER:-$OSI/build-gnome/core/tests/osi_headless}
[ -f "$DISK" ] && [ -f "$STEPS" ] && [ -x "$RUNNER" ] || {
    echo "rig.sh: need $DISK, $STEPS, $RUNNER" >&2; exit 2; }
# The disk has to talk to this rig's server, never the live one
if grep -aq "carr-designs.com" "$DISK"; then
    echo "rig.sh: $DISK plays the live server (make osic1p-rig)" >&2; exit 2
fi
rm -rf "$OUT"; mkdir -p "$OUT"
cp "$DISK" "$OUT/fbs.65d"
# The boot steps, then the scenario's, with shots written to OUTDIR and the
# two macros expanded
cat "$HERE/support/osic1p/scenarios/boot.inc" "$STEPS" |
awk -v dir="$HERE/support/osic1p/scenarios" '$1 == "include" {
        while ((getline line < (dir "/" $2)) > 0) print line; next } { print }' |
sed "s|@/|$OUT/|g" | awk -v out="$OUT" -v prefs="${PREFS:-0}" '
    $1 == "fire" || $1 == "endgame" || $1 == "myturn" {
        # the aiming cursor: a +, or [] in a two-column cell (48x12, two players)
        mark = ((($1 == "myturn" ? $2 : $3) == "duo") && prefs % 2 == 1) ? "[]" : "+"
    }
    $1 == "fire" {
        for (shot = 0; shot < $2; shot++) {
            print "wait \"" mark "\" 180"
            print "sleep 0.5"
            if (shot % 10 == 9) print "type D"
            print "type ."
            print "sleep 0.3"
            print "type \\r"
            print "sleep 3"
        }
        next
    }
    $1 == "myturn" { print "wait \"" mark "\" " ($2 ~ /^[0-9]+$/ ? $2 : 180); next }
    $1 == "endgame" {
        print "wait \"" mark "\" 180"
        print "sleep 0.5"
        print "type ."
        print "sleep 0.3"
        print "type \\r"
        print "sleep 2"
        print "shot " out "/endgame-" $2 ".req"
        print "wait \"!\" 60"
        next
    }
    { print }' > "$OUT/steps"
( cd "$SERVER" && go build -o "$OUT/bsserver" . )
FNLIB=$OSI/tools/fujinet/work/out/libfujinet.so
export OUT RUNNER FNLIB TMO="${TMO:-900}" PREFS="${PREFS:-0}"
unshare -rn bash -c '
    ip link set lo up
    ( cd "$OUT" && PORT=8080 exec ./bsserver ) > "$OUT/server.log" 2>&1 &
    # endgame: the steps leave a file, this ends that table'"'"'s game
    ( while sleep 0.5; do
        for req in "$OUT"/endgame-*.req; do
            [ -e "$req" ] || continue
            table=${req##*/endgame-}; table=${table%.req}
            curl -s "http://127.0.0.1:8080/debugEndGame/0?table=$table&player=zed" > /dev/null || true
            mv "$req" "$req.done"
        done
      done ) &
    trap "kill -9 \$(jobs -p) 2>/dev/null; true" EXIT
    for i in $(seq 80); do ss -ltn | grep -q ":8080 " && break; sleep 0.25; done
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s KILL "$TMO" \
        "$RUNNER" --fujinet-lib "$FNLIB" --set card_prefs="$PREFS" --set enable_gamepad=0 --import "$OUT/fbs.65d" \
        --steps "$OUT/steps" > "$OUT/stdout.txt" 2>&1; echo "exit $?" >> "$OUT/stdout.txt"
'
for f in "$OUT"/*.ppm; do
    [ -e "$f" ] || continue
    # 384x192 frames, shown 4:3
    magick "$f" -filter point -resize 768x576! "${f%.ppm}.png" && rm -f "$f"
done
grep -E "^(PASS|FAIL)|exit [0-9]" "$OUT/stdout.txt" | tail -n 3
