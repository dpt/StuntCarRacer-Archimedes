#!/bin/sh
# Build test-races with fewer random steps and run it on some files in parallel.
# Usage: test/one.sh STEPS FILE...
cd "$(dirname "$0")/.."
steps=$1; shift
rm -f build/test-quick
cc -O2 -g -DSTEPS=$steps $EXTRA -Wall -Wextra -Wno-unused-function -Ibuild/Musashi -o build/test-quick test/races.c \
  src/race.c src/scene.c src/paint.c src/picture.c src/cockpit.c src/opponent.c src/position.c src/input.c src/physics.c src/track.c src/maths.c \
  build/m68k-hook/cpu.o build/m68k/ops.o build/m68k/dasm.o build/m68k/softfloat.o -lz 2>&1 | grep -v 'ld: warning'
for f; do build/test-quick $f 2>&1 | grep -v ^hunk & done
wait
