#!/usr/bin/env python3
"""Extract the decrypted game program from a PAL Stunt Car Racer disk image.

Usage: extract.py DISK.adf OUT
       extract.py --selftest

Handles the original disk and the Quartex cracked image, as the WHDLoad slave
(StuntCarRacerSlave.s) does. OUT holds copyrighted data: never commit it.
"""
import struct
import sys

GAME_SIZE = 408540
KEYS = (0xC905B365, 0xA0CFF27B, 0x59F3A592)  # d5, d6, d7 in the slave
FIRST_LONG = 0x207C0000
MASK = 0xFFFFFFFF


def next_key(key, d5, d6):
    key = (key << 1) & MASK
    # The slave's branches amount to: add 1 when the two bits differ.
    if (key >> (d5 & 31)) & 1 == (key >> (d6 & 31)) & 1:
        return key
    return (key + 1) & MASK


def decrypt(data, keys=KEYS):
    d5, d6, key = keys
    out = []
    for (word,) in struct.iter_unpack(">I", data):
        key = next_key(key, d5, d6)
        word = (word + key) & MASK
        out.append(word)
        key = (key + word) & MASK
    return struct.pack(">%dI" % len(out), *out)


def encrypt(data, keys=KEYS):
    d5, d6, key = keys
    out = []
    for (word,) in struct.iter_unpack(">I", data):
        key = next_key(key, d5, d6)
        out.append((word - key) & MASK)
        key = (key + word) & MASK
    return struct.pack(">%dI" % len(out), *out)


def extract(disk):
    if disk[0x2C00:0x2C04] == bytes.fromhex("6000007a"):
        game = decrypt(disk[0xE898:0xE898 + GAME_SIZE + 4])[4:]
    else:
        game = disk[0xDC00:0xDC00 + GAME_SIZE]
    if len(game) != GAME_SIZE or struct.unpack(">I", game[:4])[0] != FIRST_LONG:
        raise ValueError("not a supported PAL disk image")
    return game


def selftest():
    game = struct.pack(">I", FIRST_LONG) + bytes(i * 7 & 255 for i in range(GAME_SIZE - 4))
    original = bytearray(901120)
    original[0x2C00:0x2C04] = bytes.fromhex("6000007a")
    original[0xE898:0xE898 + GAME_SIZE + 4] = encrypt(b"\0\0\0\0" + game)
    assert extract(bytes(original)) == game
    cracked = bytearray(901120)
    cracked[0xDC00:0xDC00 + GAME_SIZE] = game
    assert extract(bytes(cracked)) == game
    try:
        extract(bytes(901120))
    except ValueError:
        pass
    else:
        raise AssertionError("blank disk accepted")
    print("ok")


def main():
    if sys.argv[1:] == ["--selftest"]:
        selftest()
        return
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as f:
        disk = f.read()
    try:
        game = extract(disk)
    except ValueError as e:
        sys.exit("%s: %s" % (sys.argv[1], e))
    with open(sys.argv[2], "wb") as f:
        f.write(game)


if __name__ == "__main__":
    main()
