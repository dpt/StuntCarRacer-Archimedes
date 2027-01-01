#!/usr/bin/env python3
"""Extract the decrypted game program from a PAL Stunt Car Racer disk image.

Usage: extract.py DISK.adf OUT          the whole program
       extract.py --trim DISK.adf Data  the data file for the Archimedes
       extract.py --selftest

DISK.adf may also be a program that this script extracted before.

Handles the original disk and the Quartex cracked image, as the WHDLoad slave
(StuntCarRacerSlave.s) does. The title picture, which the
disk's loader shows, follows the program. OUT holds copyrighted data: never
commit it.
"""
import struct
import sys

GAME_SIZE = 408540
KEYS = (0xC905B365, 0xA0CFF27B, 0x59F3A592)  # d5, d6, d7 in the slave
FIRST_LONG = 0x207C0000
TITLE_SIZE = 32 + 32000  # palette of 16 words, then the picture
TITLE_KEYS = (30, 20, 0x5AF83C30)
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
    if len(disk) in (GAME_SIZE, GAME_SIZE + TITLE_SIZE):
        game = disk[:GAME_SIZE]
        title = disk[GAME_SIZE:]
    elif disk[0x2C00:0x2C04] == bytes.fromhex("6000007a"):
        game = decrypt(disk[0xE898:0xE898 + GAME_SIZE + 4])[4:]
        title = decrypt(disk[0x4618:0x4618 + TITLE_SIZE], TITLE_KEYS)
    else:
        game = disk[0xDC00:0xDC00 + GAME_SIZE]
        title = disk[0x397C:0x397C + TITLE_SIZE]
    if len(game) != GAME_SIZE or struct.unpack(">I", game[:4])[0] != FIRST_LONG:
        raise ValueError("not a supported PAL disk image")
    return game + title if is_title(title) else game


def is_title(title):
    """Other cracked disks may have something else in its place."""
    if len(title) != TITLE_SIZE:
        return False
    palette = struct.unpack(">16H", title[:32])
    return any(palette) and not any(c & ~0x777 for c in palette)


def trim(game):
    places = PARTS
    if len(game) > GAME_SIZE:
        places += ((GAME_SIZE, len(game)),)
    parts = [game[start:end] for start, end in places]
    table = [n for start, end in places for n in (start, end - start)]
    return struct.pack("<4sI%dI" % len(table), b"SCR1", len(places), *table) + b"".join(parts)


def selftest():
    game = struct.pack(">I", FIRST_LONG) + bytes(i * 7 & 255 for i in range(GAME_SIZE - 4))
    original = bytearray(901120)
    original[0x2C00:0x2C04] = bytes.fromhex("6000007a")
    original[0xE898:0xE898 + GAME_SIZE + 4] = encrypt(b"\0\0\0\0" + game)
    assert extract(bytes(original)) == game
    title = struct.pack(">16H", *(i * 0x111 & 0x777 for i in range(16)))
    title += bytes(i * 5 & 255 for i in range(32000))
    original[0x4618:0x4618 + TITLE_SIZE] = encrypt(title, TITLE_KEYS)
    assert extract(bytes(original)) == game + title
    cracked = bytearray(901120)
    cracked[0xDC00:0xDC00 + GAME_SIZE] = game
    assert extract(bytes(cracked)) == game
    cracked[0x397C:0x397C + TITLE_SIZE] = title
    assert extract(bytes(cracked)) == game + title
    assert extract(game + title) == game + title
    assert trim(game + title).endswith(title)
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
