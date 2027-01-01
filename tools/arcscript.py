#!/usr/bin/env python3
"""Write a key script for the patched Arculator (see tools/arculator-script.patch).

Usage: arcscript.py OUT STEP...
Each STEP is one of:
  wait:N       wait N polls (10 ms of emulated time each)
  type:TEXT    type TEXT and press Return
  key:NAME:N   hold a key for N polls, or several with + between them
  dump         save the emulator's memory
  exit         stop the emulator
"""
import sys

SC = {chr(97 + i): 4 + i for i in range(26)}
SC.update({str((i + 1) % 10): 30 + i for i in range(10)})
SC.update({"return": 40, "escape": 41, " ": 44, ".": 55, "f12": 69,
           "right": 79, "left": 80, "down": 81, "up": 82, "delete": 42,
           "shift": 225})
SHIFT = 225


def main():
    now = 0
    out = []
    for step in sys.argv[2:]:
        op, _, arg = step.partition(":")
        if op == "wait":
            now += int(arg)
        elif op == "type":
            for ch in list(arg) + ["return"]:
                up = len(ch) == 1 and ch.isupper()
                code = SC[ch.lower()]
                if up:
                    out.append((now, SHIFT, 1))
                    now += 4
                out.append((now, code, 1))
                out.append((now + 6, code, 0))
                now += 12
                if up:
                    out.append((now, SHIFT, 0))
                    now += 4
        elif op == "key":
            name, _, length = arg.rpartition(":")
            codes = [SC[n] for n in name.split("+")]
            out += [(now, code, 1) for code in codes]
            now += int(length)
            out += [(now, code, 0) for code in codes]
            now += 6
        elif op == "dump":
            out.append((now, -1, 0))
            now += 2
        elif op == "exit":
            out.append((now, -2, 0))
        else:
            sys.exit("unknown step: " + step)
    with open(sys.argv[1], "w") as f:
        f.writelines("%d %d %d\n" % line for line in out)


if __name__ == "__main__":
    main()
