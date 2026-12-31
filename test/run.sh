#!/bin/sh
# Build and run the tests that compare the port with the original code.
# Needs ref/build.sh, the files in data/, build/symbols.txt and, for the
# races, the recorded races in build/scripts and build/runs.
set -e
cd "$(dirname "$0")/.."
core="build/m68k/ops.o build/m68k/dasm.o build/m68k/softfloat.o"

# compile TEST CPU SOURCE...
compile() {
  t=$1; cpu=$2; shift 2
  rm -f build/test-$t          # so that a failure to compile is noticed
  cc -O2 -Wall -Wextra -Wno-unused-function -Ibuild/Musashi -o build/test-$t \
    test/$t.c "$@" $cpu $core -lz 2>&1 | grep -v 'ld: warning' || true
}
compile maths build/m68k/cpu.o src/maths.c &
compile races build/m68k-hook/cpu.o src/race.c src/scene.c src/paint.c src/picture.c src/cockpit.c src/opponent.c src/position.c src/input.c src/physics.c src/track.c src/maths.c &
compile track build/m68k/cpu.o src/track.c src/maths.c &
compile panel build/m68k/cpu.o src/panel.c src/picture.c src/race.c src/input.c src/opponent.c src/position.c src/physics.c src/track.c src/maths.c &
compile preview build/m68k/cpu.o src/*.c &

compile game build/m68k-hook/cpu.o src/*.c &
wait

# Several games can exist at once, so only what they share may be outside
# game_state: tables that do not change once made.
for f in src/*.c; do
  cc -c -o build/shared.o $f
  nm -m build/shared.o | grep -E '__data|__bss|\(common\)|__common' | grep -v 'ltmp' | sed 's/.* _//'
done | sort > build/shared.txt
printf '%s\n' angle_table background font game_data graphics magnitude_table sheet sine_table spread |
  diff - build/shared.txt || { echo "variables outside game_state"; exit 1; }

# One process for each race; each prints one line, or its differences.
pids=
build/test-maths & pids="$pids $!"
build/test-track & pids="$pids $!"
build/test-preview build/runs/track11/track11.mem & pids="$pids $!"
seed=0
for f in build/runs/track*/*.mem; do    # with and without an opponent, in both leagues
  build/test-game $f $((seed % 4)) & pids="$pids $!"
  seed=$((seed + 1))
done
for f in build/scripts/*.txt build/runs/track*/*.mem; do
  case $f in *title*|*menu*) continue;; esac
  build/test-races $f & pids="$pids $!"
  case $f in *.mem) build/test-panel $f & pids="$pids $!";; esac
done
failed=0
for p in $pids; do wait $p || failed=1; done
[ $failed = 0 ] && echo "all tests passed" || { echo "TESTS FAILED"; exit 1; }
