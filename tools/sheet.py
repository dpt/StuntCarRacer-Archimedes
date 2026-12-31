#!/usr/bin/env python3
"""Join same-sized RGB PNGs (as written by ref) into one sheet.

Usage: sheet.py OUT.png COLUMNS IN.png...
"""
import struct
import sys
import zlib


def read(path):
    d = open(path, "rb").read()
    w, h = struct.unpack(">II", d[16:24])
    p, z = 8, b""
    while p < len(d):
        n = struct.unpack(">I", d[p:p + 4])[0]
        if d[p + 4:p + 8] == b"IDAT":
            z += d[p + 8:p + 8 + n]
        p += 12 + n
    raw = zlib.decompress(z)
    row = 1 + w * 3
    assert len(raw) == row * h and not any(raw[::row]), path
    return w, h, [raw[y * row + 1:(y + 1) * row] for y in range(h)]


def main():
    out, cols, images = sys.argv[1], int(sys.argv[2]), [read(p) for p in sys.argv[3:]]
    w, h, _ = images[0]
    raw = b""
    for i in range(0, len(images), cols):
        line = images[i:i + cols]
        for y in range(h):
            raw += b"\0" + b"".join(im[2][y] for im in line) + bytes(w * 3 * (cols - len(line)))
    rows = len(raw) // (1 + w * cols * 3)

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    with open(out, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n"
                + chunk(b"IHDR", struct.pack(">IIBBBBB", w * cols, rows, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


if __name__ == "__main__":
    main()
