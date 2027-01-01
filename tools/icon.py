#!/usr/bin/env python3
"""Make the application's !Sprites file from the drawings below.

Usage: icon.py OUT

The sprites are for MODE 12, whose pixels are twice as tall as they are wide.
The Filer finds them by name: the application's in lower case, and the same
after "sm" for its small icon.
"""
import struct
import sys

MODE = 12
COLOURS = {  # the desktop's
    "w": 0, "g": 2, "d": 5, "k": 7, "y": 9, "r": 11, "o": 14,
}
SPRITES = {  # "." is transparent
    "!stuntcar": """
..................................
..................................
..............kkkkkkk.............
............kkk.....kk............
..........kkk.wwwk...kk...........
........kkk...wkkk....kk..........
..k.k.krrrr...kwwk.....kk.........
.odododrrrrrrrrrrrrrrrrrrrrr......
yoygdgdrryrrrrrrrrrrrrrrrrrrrrr...
..dkkkkkkdrryyyyyyyyyyrdkkkkkkdr..
.kkkkkkkkkkrrrrrrrrrrrkkkkkkkkkkr.
kkkkgwwgkkkkrrrrrrrrrkkkkgwwgkkkk.
kkkkgwwgkkkkkkkkkkkkkkkkkgwwgkkkk.
.kkkkkkkkkk...........kkkkkkkkkk..
...kkkkkk...............kkkkkk....
wwwwkkkkwwwwkkkkwwwwkkkkwwwwkkkkww
kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk
""",
    "sm!stuntcar": """
......kkkk.......
.....k.wk.k......
.o.krr.kw..k.....
yodrrrrrrrrrrrr..
.kkkkryyyyrkkkkr.
kkwwkkrrrrkkwwkk.
.kkkk......kkkk..
wwkkwwkkwwkkwwkkw
kkkkkkkkkkkkkkkkk
""",
}


def plane(rows, value):
    """Pack rows of pixels, the leftmost in the lowest bits."""
    out = b""
    for row in rows:
        row += "." * (-len(row) % 8)
        for i in range(0, len(row), 8):
            out += struct.pack("<I", sum(value(c) << 4 * k for k, c in enumerate(row[i:i + 8])))
    return out


def sprite(name, drawing):
    rows = drawing.split()
    width = len(rows[0])
    assert all(len(row) == width for row in rows), name
    image = plane(rows, lambda c: 0 if c == "." else COLOURS[c])
    mask = plane(rows, lambda c: 0 if c == "." else 15)
    return struct.pack("<I12s7I", 44 + len(image) + len(mask), name.encode(),
                       (width + 7) // 8 - 1, len(rows) - 1, 0,
                       (width - 1) % 8 * 4 + 3, 44, 44 + len(image),
                       MODE) + image + mask


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    sprites = [sprite(name, drawing) for name, drawing in SPRITES.items()]
    data = b"".join(sprites)
    with open(sys.argv[1], "wb") as f:
        f.write(struct.pack("<3I", len(sprites), 16, 16 + len(data)) + data)


if __name__ == "__main__":
    main()
