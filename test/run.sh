#!/bin/sh
# Build and run the tests that compare the port with the original code.
# Needs ref/build.sh, the files in data/ and build/symbols.txt.
set -e
cd "$(dirname "$0")/.."
for t in maths; do
  cc -O2 -Wall -Wextra -Wno-unused-function -Ibuild/Musashi -o build/test-$t \
    test/$t.c src/$t.c build/m68k/*.o -lz 2>&1 | grep -v 'ld: warning' || true
  build/test-$t
done
