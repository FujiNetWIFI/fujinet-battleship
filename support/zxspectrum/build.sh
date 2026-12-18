#!/usr/bin/env bash
# build.sh -- support/zxspectrum/zxprobe against the FujiNet Go Spectrum
# desktop's core (DESKTOP, default ~/Workspace/fujinet-go-spectrum-desktop;
# BUILD, default its build-tests: `cmake --build build-tests --target
# zx_headless` there first).
set -euo pipefail
cd "$(dirname "$0")"
D=${DESKTOP:-$HOME/Workspace/fujinet-go-spectrum-desktop}
B=${BUILD:-$D/build-tests}
mkdir -p ../../build/zxspectrum
gcc -O2 -std=gnu11 -Wall -Wno-unused-result -I"$D/core/include" zxprobe.c \
    "$B/core/libzx_session.a" "$B/core/libzx_core.a" "$B/core/libfuse_core.a" \
    "$B/core/libzx_libspectrum.a" -lz -lglib-2.0 -lm \
    $(pkg-config --libs sdl3 2>/dev/null || echo -lSDL3) -ldl -lpthread \
    -o ../../build/zxspectrum/zxprobe
echo "built $(realpath ../../build/zxspectrum/zxprobe)"
