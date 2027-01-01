#!/bin/sh
# Build test-races with fewer random steps and run it on some files in parallel.
# Usage: Tests/one.sh STEPS FILE...
cd "$(dirname "$0")/.."
E=libraries/StuntCarRacer/Engine
steps=$1; shift
rm -f build/test-quick
cc -O2 -g -DSTEPS=$steps $EXTRA -Wall -Wextra -Wno-unused-function -Iinclude -Ilibraries -Ibuild/Musashi -o build/test-quick Tests/Races.c \
  $E/Race.c $E/Scene.c $E/Paint.c $E/Fast.c $E/Picture.c $E/Cockpit.c $E/Opponent.c $E/Position.c $E/Input.c $E/Physics.c $E/Track.c $E/Maths.c \
  build/m68k-hook/cpu.o build/m68k/ops.o build/m68k/dasm.o build/m68k/softfloat.o -lz 2>&1 | grep -v 'ld: warning'
for f; do build/test-quick $f 2>&1 | grep -v ^hunk & done
wait
