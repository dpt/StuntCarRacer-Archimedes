#!/usr/bin/env python3
"""Write the reference scripts: practice on all eight tracks, plus the league.

Usage: scenarios.py OUTDIR
"""
import os
import random
import sys


class Script:
    def __init__(self):
        self.lines = ["speed 8", "wait 400"]

    def add(self, *lines):
        self.lines += lines

    def joy(self, d, hold=8, after=30):
        self.add("joy " + d, "wait %d" % hold, "joy", "wait %d" % after)

    def key(self, code, after=30):
        self.add("down %x" % code, "wait 6", "up %x" % code, "wait %d" % after)

    def start(self):
        self.joy("f", after=60)         # single player league
        self.key(0x33)                  # name "c"
        self.key(0x44, after=150)       # Return
        self.joy("f", after=200)        # leave the drivers' page

    def drive(self, seconds, seed):
        """Full throttle with short random steering; the same every time."""
        rnd = random.Random(seed)
        for i in range(seconds * 2):
            self.add("joy uf" + rnd.choice(["", "", "", "l", "r"]), "wait 25")
            if i % 10 == 9:
                self.add("shot %s-%02d" % (self.name, i // 10))
        self.add("joy", "wait 100", "mem " + self.name)


def scripts():
    for division in range(4):
        for track in range(2):
            s = Script()
            s.name = "track%d%d" % (4 - division, track + 1)
            s.start()
            s.joy("f", after=100)       # Practise
            for _ in range(division):
                s.joy("u")
            s.joy("f", after=100)
            for _ in range(track):
                s.joy("d")
            s.joy("f", after=300)
            s.add("shot %s-preview" % s.name)
            s.joy("r", hold=40)         # rotate the preview
            s.joy("f", after=250)
            s.drive(50, division * 2 + track)
            yield s
    s = Script()
    s.name = "league"
    s.start()
    s.joy("d")
    s.joy("f", after=250)
    for i in range(5):
        s.add("shot league-menu%d" % i)
        s.joy("f", after=300)
    s.drive(60, 99)
    yield s
    s = Script()
    s.name = "menus"
    s.start()
    s.joy("u")
    s.joy("f", after=250)               # Hall of Fame
    s.add("shot menus-0")
    s.joy("f", after=250)
    s.joy("d")
    s.joy("d")
    s.add("shot menus-1")
    s.joy("f", after=250)               # Load/Save/Replay
    s.add("shot menus-2")
    s.joy("f", after=250)
    s.add("shot menus-3")
    yield s


def main():
    for s in scripts():
        with open(os.path.join(sys.argv[1], s.name + ".txt"), "w") as f:
            f.write("\n".join(s.lines) + "\n")


if __name__ == "__main__":
    main()
