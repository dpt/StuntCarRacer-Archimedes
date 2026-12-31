#!/usr/bin/env python3
"""Describe how the 68000 program uses each labelled block of its data.

Usage: layout.py SOURCE.s ACCESS.bin... > ref/layout.txt

SOURCE.s is StuntCarRacer.s; each ACCESS.bin comes from build/ref. The output
has offsets, labels and access widths only, so it holds no game data.

Columns: offset, size, label, access. Access letters: r = read, w = written,
with the width in bits. "unused" means that no recorded run touched the block.
"""
import re
import sys

SIZE = 408540
WAYS = [(1, "r8"), (2, "r16"), (4, "r32"), (8, "w8"), (16, "w16"), (32, "w32")]


def main():
    source = open(sys.argv[1], encoding="latin-1").read()
    labels = {}
    for m in re.finditer(r"^(\w+)\s+equ\s+gameData(?:\+\$([0-9a-fA-F]+))?\s*(?:;.*)?$", source, re.M):
        labels.setdefault(int(m.group(2) or "0", 16), m.group(1))
    use = bytearray(SIZE)
    for path in sys.argv[2:]:
        data = open(path, "rb").read()
        assert len(data) == SIZE, path
        for i, b in enumerate(data):
            use[i] |= b
    starts = sorted(o for o in labels if o < SIZE)
    if starts[0]:
        starts.insert(0, 0)
        labels[0] = "start"
    for a, b in zip(starts, starts[1:] + [SIZE]):
        bits = 0
        for v in use[a:b]:
            bits |= v
        touched = sum(1 for v in use[a:b] if v)
        ways = " ".join(n for bit, n in WAYS if bits & bit) or "unused"
        print("%05x %6d %-40s %s%s" % (a, b - a, labels[a], ways,
              "" if touched in (0, b - a) else " (%d bytes)" % touched))


if __name__ == "__main__":
    main()
