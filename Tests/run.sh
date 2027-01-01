#!/bin/sh
# Build and run the tests that compare the port with the original code.
# Needs ref/build.sh, the files in data/, build/symbols.txt and, for the
# races, the recorded races in build/scripts and build/runs.
set -e
cd "$(dirname "$0")/.."
E=libraries/StuntCarRacer/Engine
core="build/m68k/ops.o build/m68k/dasm.o build/m68k/softfloat.o"

cap() { echo "$1" | awk '{ print toupper(substr($0, 1, 1)) substr($0, 2) }'; }

# compile TEST CPU SOURCE...
compile() {
  t=$1; cpu=$2; shift 2
  rm -f build/test-$t          # so that a failure to compile is noticed
  cc -O2 -Iinclude -Ilibraries -Wall -Wextra -Wno-unused-function -Ibuild/Musashi -o build/test-$t \
    Tests/$(cap $t).c "$@" ${cpu:+$cpu $core} -lz 2>&1 | grep -v 'ld: warning' || true
}
compile maths build/m68k/cpu.o $E/Maths.c &
compile races build/m68k-hook/cpu.o $E/Race.c $E/Scene.c $E/Paint.c $E/Fast.c $E/Picture.c $E/Cockpit.c $E/Opponent.c $E/Position.c $E/Input.c $E/Physics.c $E/Track.c $E/Maths.c &
compile track build/m68k/cpu.o $E/Track.c $E/Maths.c &
compile panel build/m68k/cpu.o $E/Panel.c $E/Fast.c $E/Picture.c $E/Race.c $E/Input.c $E/Opponent.c $E/Position.c $E/Physics.c $E/Track.c $E/Maths.c &
compile preview build/m68k/cpu.o $E/*.c &
compile league build/m68k/cpu.o $E/*.c &
compile screens build/m68k/cpu.o $E/*.c &
compile menu "" $E/*.c &
compile sound "" $E/*.c &
compile game build/m68k-hook/cpu.o $E/*.c &
wait

# Several games can exist at once, so only what they share may be outside
# scrstate_t: tables that do not change once made.
for f in $E/*.c; do
  cc -Iinclude -Ilibraries -c -o build/shared.o $f
  nm -m build/shared.o | grep -E '__data|__bss|\(common\)|__common' | grep -v 'ltmp' | sed 's/.* _//'
done | sort > build/shared.txt
printf '%s\n' angle_table background font game_data graphics magnitude_table runs sheet sine_table spread |
  diff - build/shared.txt || { echo "variables outside scrstate_t"; exit 1; }

# One process for each race; each prints one line, or its differences.
pids=
build/test-maths & pids="$pids $!"
build/test-track & pids="$pids $!"
build/test-preview build/runs/track11/track11.mem & pids="$pids $!"
build/test-league build/runs/league/league.mem & pids="$pids $!"
build/test-screens build/runs/league/league.mem & pids="$pids $!"
build/test-menu & pids="$pids $!"
build/test-sound & pids="$pids $!"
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
