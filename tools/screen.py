#!/usr/bin/env python3
"""Turn 4bpp Archimedes screen memory into a greyscale PNG.

Usage: screen.py DUMP OFFSET_HEX WIDTH HEIGHT OUT.png
"""
import struct
import sys
import zlib


def chunk(tag, data):
    crc = zlib.crc32(tag + data)
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)


def main():
    dump, offset, width, height, out = sys.argv[1:]
    offset, width, height = int(offset, 16), int(width), int(height)
    with open(dump, "rb") as f:
        f.seek(offset)
        mem = f.read(width // 2 * height)
    if len(mem) != width // 2 * height:
        sys.exit("dump too short")
    rows = b""
    for y in range(height):
        row = mem[y * width // 2:(y + 1) * width // 2]
        # The leftmost pixel is the low nibble.
        rows += b"\0" + bytes(p * 17 for b in row for p in (b & 15, b >> 4))
    with open(out, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n"
                + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 0, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


if __name__ == "__main__":
    main()
