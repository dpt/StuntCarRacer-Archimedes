#!/usr/bin/env python3
"""Extract the decrypted game program from a PAL Stunt Car Racer disk image.

Usage: extract.py DISK.adf OUT          the whole program
       extract.py --trim DISK.adf Data  the data file for the Archimedes
       extract.py --selftest

DISK.adf may also be a program that this script extracted before.

Handles the original disk and the Quartex cracked image, as the WHDLoad slave
(StuntCarRacerSlave.s) does. OUT holds copyrighted data: never commit it.
"""
import struct
import sys

GAME_SIZE = 408540
KEYS = (0xC905B365, 0xA0CFF27B, 0x59F3A592)  # d5, d6, d7 in the slave
FIRST_LONG = 0x207C0000
MASK = 0xFFFFFFFF

# What the port reads, in whole blocks of ref/layout.txt. The rest is the
# original's code, variables and unused tables. apps/riscos/Data.c describes the
# file.
PARTS = (
    (0x00D78, 0x0D112),  # samples and their table
    (0x0E342, 0x48AA8),  # maths, tracks, fonts and pictures
    (0x4A3A4, 0x4AB4A),  # drivers' faces, statistics page
    (0x4BF9A, 0x4CF46),  # texts, league, special segments
    (0x4D5D0, 0x4E82C),  # menus, opponent's movement, curves
    (0x4FF5C, 0x50E8A),  # messages, results page
    (0x516E0, 0x51E52),  # short names of the tracks
    (0x5289C, 0x528BC),  # dust
    (0x52B9A, 0x52FD8),  # places of the tracks' names
    (0x53ECE, 0x544B4),  # texts about files
    (0x55BEA, 0x55E30),  # opponent's suspension, league texts
    (0x561C2, 0x56DC0),  # order of the tracks, menu items and buttons
    (0x57730, 0x57770),  # drawing order
    (0x5B09E, 0x5B3CA),  # mountains
    (0x5BA6C, 0x63BDC),  # graphics of the race
)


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
    if len(disk) == GAME_SIZE:
        game = disk
    elif disk[0x2C00:0x2C04] == bytes.fromhex("6000007a"):
        game = decrypt(disk[0xE898:0xE898 + GAME_SIZE + 4])[4:]
    else:
        game = disk[0xDC00:0xDC00 + GAME_SIZE]
    if len(game) != GAME_SIZE or struct.unpack(">I", game[:4])[0] != FIRST_LONG:
        raise ValueError("not a supported PAL disk image")
    return game


def trim(game):
    parts = [game[start:end] for start, end in PARTS]
    table = [n for start, end in PARTS for n in (start, end - start)]
    return struct.pack("<4sI%dI" % len(table), b"SCR1", len(PARTS), *table) + b"".join(parts)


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
    assert extract(game) == game
    data = trim(game)
    at = 8 + 8 * len(PARTS)
    for i, (start, end) in enumerate(PARTS):
        assert struct.unpack_from("<2I", data, 8 + 8 * i) == (start, end - start)
        assert data[at:at + end - start] == game[start:end]
        at += end - start
    assert at == len(data)
    print("ok")


def main():
    if sys.argv[1:] == ["--selftest"]:
        selftest()
        return
    args = sys.argv[1:]
    is_trimmed = args[:1] == ["--trim"]
    if is_trimmed:
        args = args[1:]
    if len(args) != 2:
        sys.exit(__doc__)
    with open(args[0], "rb") as f:
        disk = f.read()
    try:
        game = extract(disk)
    except ValueError as e:
        sys.exit("%s: %s" % (args[0], e))
    with open(args[1], "wb") as f:
        f.write(trim(game) if is_trimmed else game)


if __name__ == "__main__":
    main()
