#!/bin/sh
# Build the 68000 reference runner as build/ref, fetching Musashi (MIT licence).
set -e
cd "$(dirname "$0")/.."
rev=313ebf1bd9f4d0d93341eb5ce21fd8a119e9dbdd
m=build/Musashi
mkdir -p build/m68k
[ -d $m ] || git clone -q https://github.com/kstenerud/Musashi.git $m
git -C $m checkout -q $rev
cc -O2 -w -o build/m68k/m68kmake $m/m68kmake.c
# Plain setjmp saves the signal mask on macOS, for every call of m68k_execute.
fast="-Dsetjmp=_setjmp -Dlongjmp=_longjmp"
build/m68k/m68kmake build/m68k $m/m68k_in.c > /dev/null
cc -O2 -w $fast -Ibuild/m68k -I$m -c -o build/m68k/ops.o build/m68k/m68kops.c
cc -O2 -w $fast -Ibuild/m68k -I$m -c -o build/m68k/cpu.o $m/m68kcpu.c
mkdir -p build/m68k-hook
cc -O2 -w $fast -DM68K_INSTRUCTION_HOOK=1 -Ibuild/m68k -I$m -c -o build/m68k-hook/cpu.o $m/m68kcpu.c
cc -O2 -w -I$m -c -o build/m68k/dasm.o $m/m68kdasm.c
cc -O2 -w -I$m -c -o build/m68k/softfloat.o $m/softfloat/softfloat.c
cc -O2 -Wall -Wextra -I$m -o build/ref ref/ref.c build/m68k/*.o -lz
cc -O2 -Wall -Wextra -I$m -o build/dis ref/dis.c build/m68k/*.o
