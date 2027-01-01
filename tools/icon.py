#!/usr/bin/env python3
"""Make the application's sprite files from the drawings below.

Usage: icon.py MODE OUT

MODE 12 makes !Sprites, whose pixels are twice as tall as they are wide. MODE 20
makes !Sprites22, which *IconSprites prefers when the desktop's pixels are
square. The Filer finds the sprites by name: the application's in lower case,
and the same after "sm" for its small icon.
"""
import struct
import sys

# Each digit is one of the desktop's colours, in hexadecimal; "." is transparent.
SPRITES = {
    12: {
        "!stuntcar": """
..................................
..................................
..............7777777.............
............777.....77............
..........777.0007...77...........
........777...0777....77..........
..7.7.7bbbb...7007.....77.........
.e5e5e5bbbbbbbbbbbbbbbbbbbbb......
9e92525bb9bbbbbbbbbbbbbbbbbbbbb...
..57777775bb9999999999b57777775b..
.7777777777bbbbbbbbbbb7777777777b.
777720027777bbbbbbbbb777720027777.
777720027777777777777777720027777.
.7777777777...........7777777777..
...777777...............777777....
0000777700007777000077770000777700
7777777777777777777777777777777777
""",
        "sm!stuntcar": """
......7777.......
.....7.07.7......
.e.7bb.70..7.....
9e5bbbbbbbbbbbb..
.7777b9999b7777b.
770077bbbb770077.
.7777......7777..
00770077007700770
77777777777777777
""",
    },
    20: {
        "!stuntcar": """
99e88888f888f8f8f8adddddddddddddbb
9e8888888888888a8addddddd000bbbb44
e88888f88f88f8addddddd000333344444
88888888888f8fadddd000333333334444
8888f8f8f8f8aadd000333333333333344
88888f8f8fffadbb333333333333333334
f8f8f8f8fffbbb33333333333333333333
8f8f8ffffbb33333333333333333333333
f888fffbb3bbbbb3333333333333333333
8ffffbb4333bbbbbbbbb33333333333333
ff000444bbbbbbbbbbbbe3333333333333
f004444444bbbbbbbbbeee333333333333
0444444bbbbbbbbbbbbbeeee3333333333
444444444bbbbbbbbbeeeeeee333333333
44444444bbbbbbbbbbbbbeeeee33333333
444777774bbbbbbbbbbbeeeeeeee333333
4444777777bbbbbbbbbbbeee7777e33333
4447777777bbbbbbbbbeeeeeee77777733
4477777777bbbbbbbbbbbeeee777777733
44477777774777bbbbb77777e477777733
447777777744447744bb77777777777733
4444447777444444447777777774777743
4444444444444444444477777774444444
4444494444412144444712177774944444
444944e72a17771aaaa17771a27e449444
09449742a2213122222213122a24794490
71940e72a217771dddd177712a27e04917
0179742422214122222214122242479710
719097242dd565dddddd565dd242790917
01e0e24bbbbbbbbbbbbbbbbbbbb42e0e10
71222bb666666656466666666666bbb217
722bb6688872656666667676888866bbb7
2bb66888274666666676666777888866bb
b668888475666668888777667678888866
""",
        "sm!stuntcar": """
9e88f8fffaddddddb
e88f88faddd003344
88ffffad003333334
ffffffb3333333333
f8ffbbbb333333333
f004bbbbbbe333333
0444bbbbbbee33333
4444bbbbbbbee3333
44777bbbbbbe77e33
47777bbbbbbee7773
477774474b7777773
44444444447777444
444e2171aa77a7494
7907a171dd7722e41
79922d6ddd55d4701
722b6665466666bb1
2b68246667667886b
""",
    },
}


def plane(rows, value):
    """Pack rows of pixels, the leftmost in the lowest bits."""
    out = b""
    for row in rows:
        row += "." * (-len(row) % 8)
        for i in range(0, len(row), 8):
            out += struct.pack("<I", sum(value(c) << 4 * k for k, c in enumerate(row[i:i + 8])))
    return out


def sprite(mode, name, drawing):
    rows = drawing.split()
    width = len(rows[0])
    assert all(len(row) == width for row in rows), name
    image = plane(rows, lambda c: 0 if c == "." else int(c, 16))
    mask = plane(rows, lambda c: 0 if c == "." else 15) if "." in drawing else b""
    return struct.pack("<I12s7I", 44 + len(image) + len(mask), name.encode(),
                       (width + 7) // 8 - 1, len(rows) - 1, 0,
                       (width - 1) % 8 * 4 + 3, 44,
                       44 + len(image) if mask else 44,
                       mode) + image + mask


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    mode = int(sys.argv[1])
    sprites = [sprite(mode, name, drawing) for name, drawing in SPRITES[mode].items()]
    data = b"".join(sprites)
    with open(sys.argv[2], "wb") as f:
        f.write(struct.pack("<3I", len(sprites), 16, 16 + len(data)) + data)


if __name__ == "__main__":
    main()
