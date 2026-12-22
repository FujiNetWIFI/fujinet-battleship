#!/usr/bin/env bash
# build.sh [rig] -- the C1P disk: both layouts of the program and the boot track.
#
#   support/osic1p/build.sh          the real thing: build/osic1p/fbs.65d
#   support/osic1p/build.sh rig      build/osic1p/fbs-rig.65d, for the private server
#                                    of support/osic1p/rig.sh
#
# The layouts are separate programs of one source (OSI_LAYOUT), so each is built
# from scratch (build/osic1p/fbs24.bin, fbs48.bin); boot.s picks one at boot from
# the layout CONFIG saved on the card. FUJINET_LIB is the fujinet-lib with the
# osic1p target. Needs cc65 (cl65, ca65, ld65).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
FUJINET_LIB=${FUJINET_LIB:-$HOME/Workspace/fnlib-osic1p}
BS_PORT=${BS_PORT:-8080}
cd "$REPO"
RIG=() DISK=fbs
if [ "${1:-}" = rig ]; then
    RIG=(ENDPOINT=http://127.0.0.1:$BS_PORT/) DISK=fbs-rig
fi
mkdir -p build/osic1p
for layout in 24 48; do
    rm -rf build/fbs/osic1p r2r/osic1p
    make FUJINET_LIB="$FUJINET_LIB" PLATFORMS=osic1p OSI_LAYOUT=$layout "${RIG[@]}" \
        osic1p > build/osic1p/make-$layout.log 2>&1 || { tail -20 build/osic1p/make-$layout.log; exit 1; }
    cp r2r/osic1p/fbs.bin build/osic1p/fbs$layout.bin
    grep -E "^BSS " build/osic1p-$layout.map | awk -v l=$layout '{print "layout " l ": ends at $" $3}'
done

ca65 -I support/osic1p -o build/osic1p/boot.o support/osic1p/boot.s
ld65 -C support/osic1p/boot.cfg -S 0x0E00 -o build/osic1p/boot.bin build/osic1p/boot.o
python3 -I support/osic1p/mkdisk.py build/osic1p/boot.bin build/osic1p/fbs24.bin \
    build/osic1p/fbs48.bin build/osic1p/$DISK.65d
