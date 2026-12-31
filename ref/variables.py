#!/usr/bin/env python3
"""List the variables that routines use: variables.py SOURCE.s ROUTINE...

Prints offset in the game data (or hunk:offset), name, operand sizes and the
distance to the next name. A size of 'l' beside 'w' usually means that one
name covers several variables.
"""
import re
import sys


def main():
    lines = open(sys.argv[1], encoding='latin-1').read().split('\n')
    where, starts = {}, {}
    for i, line in enumerate(lines):
        m = re.match(r'(\w+)\s+equ\s+gameData\+\$(\w+)', line)
        if m:
            where[m[1]] = int(m[2], 16)
        m = re.match(r'(\w+):', line)
        if m:
            starts[m[1]] = i
    data = next(i for i, line in enumerate(lines) if 'section OriginalData' in line)
    uses = {}
    for routine in sys.argv[2:]:
        i = starts[routine]
        end = min([v for k, v in starts.items()
                   if v > i and not re.match('lb[A-Z][0-9A-F]+$', k)])
        for line in lines[i:end]:
            m = re.match(r'(?:[\w.]+:)?\s+([\w.]+)\s+(.*)', line.split(';')[0])
            if not m:
                continue
            for name in re.findall(r'[A-Za-z_]\w+', m[2]):
                if name in where or starts.get(name, 0) > data:
                    uses.setdefault(name, set()).add(m[1].lower()[-1])
    offsets = sorted(set(where.values()))
    for name in sorted(uses, key=lambda n: where.get(n, 1 << 30)):
        at = where.get(name)
        gap = min([o - at for o in offsets if o > at] or [0]) if at is not None else 0
        print('%05x' % at if at is not None else '  -  ', name, ''.join(sorted(uses[name])), gap)


main()
