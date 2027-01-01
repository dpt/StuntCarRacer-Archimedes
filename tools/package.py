#!/usr/bin/env python3
"""Put the Archimedes application in a zip file, without the game's data.

Usage: package.py OUT.zip

Each entry carries its RISC OS file type in the "ARC0" extra field that
SparkFS and Info-ZIP use, so unpack the file on RISC OS.
"""
import struct
import sys
import zipfile

APP = "build/!StuntCar/"
FILES = (  # name in the zip file, source, file type
    ("ReadMe", "apps/riscos/ReadMe", 0xFFF),
    ("Licence", "LICENSE", 0xFFF),
    ("extract.py", "tools/extract.py", 0xFFF),
    ("!StuntCar/!Help", APP + "!Help,fff", 0xFFF),
    ("!StuntCar/!Boot", APP + "!Boot,feb", 0xFEB),
    ("!StuntCar/!Sprites", APP + "!Sprites,ff9", 0xFF9),
    ("!StuntCar/!Sprites22", APP + "!Sprites22,ff9", 0xFF9),
    ("!StuntCar/!Run", APP + "!Run,feb", 0xFEB),
    ("!StuntCar/!RunImage", APP + "!RunImage,ff8", 0xFF8),
)
DATE = (2027, 1, 1, 0, 0, 0)  # the same files always give the same zip file
# The same moment in centiseconds since 1900.
STAMP = ((127 * 365 + 31) * 86400) * 100


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with zipfile.ZipFile(sys.argv[1], "w", zipfile.ZIP_DEFLATED) as out:
        for name, source, kind in FILES:
            info = zipfile.ZipInfo(name, DATE)
            info.compress_type = zipfile.ZIP_DEFLATED
            load = 0xFFF00000 | kind << 8 | STAMP >> 32
            info.extra = struct.pack("<HH4sIIII", 0x4341, 20, b"ARC0", load,
                                     STAMP & 0xFFFFFFFF, 0x33, 0)
            with open(source, "rb") as f:
                out.writestr(info, f.read())


if __name__ == "__main__":
    main()
