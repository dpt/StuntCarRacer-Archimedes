#!/usr/bin/env python3
"""Recover label addresses by walking the source beside the assembled code.

Usage: symbols.py SOURCE.s DIS.txt > symbols.txt

There is no assembler for this source on the Mac. Each source instruction is
matched with the disassembly at the current address; its size moves the walk
on. A mismatch stops the program, so finishing means that the source and the
slave agree. Output lines: HUNK OFFSET LABEL.
"""
import re
import sys

ALIASES = {"blo": "bcs", "bhs": "bcc", "dbra": "dbf", "movea": "move", "adda": "add",
           "suba": "sub", "cmpa": "cmp", "addi": "add", "subi": "sub", "cmpi": "cmp",
           "andi": "and", "ori": "or", "eori": "eor", "addq": "add", "subq": "sub",
           "moveq": "move", "cmpm": "cmp", "bsr": "jsr", "jmp": "bra"}
UNITS = {"b": 1, "w": 2, "l": 4}


def norm(op):
    op = op.lower().split(".")[0]
    return ALIASES.get(op, op)


def lines(path):
    """Yield (number, label, op, args) with conditional assembly resolved."""
    defs, stack = {"WHDLOAD": 1, "NTSC": 0}, [True]
    for n, raw in enumerate(open(path, encoding="latin-1"), 1):
        if raw.startswith("*"):
            continue
        text = re.sub(r";(?=(?:[^\"]*\"[^\"]*\")*[^\"]*$).*", "", raw.rstrip("\n")).rstrip()
        m = re.match(r"^(?:([.\w]+):?)?(?:\s+(\S+)(?:\s+(.*))?)?$", text)
        if not m:
            if text.strip():
                sys.exit("line %d: cannot parse %r" % (n, text))
            continue
        label, op, args = m.groups()
        low = (op or "").lower()
        if low in ("ifeq", "ifne", "ifd", "ifnd"):
            name = args.split()[0]
            value = defs.get(name)
            stack.append(stack[-1] and {"ifeq": value == 0, "ifne": bool(value),
                                        "ifd": value is not None, "ifnd": value is None}[low])
        elif low == "else":
            stack[-1] = stack[-2] and not stack[-1]
        elif low in ("endc", "endif"):
            stack.pop()
        elif stack[-1]:
            yield n, label, op, args or ""


def number(s):
    s = s.strip()
    return int(s[1:], 16) if s.startswith("$") else int(s)


def product(s):
    v = 1
    for part in s.split("*"):
        v *= number(part)
    return v


def count(args):
    n = 0
    for item in re.findall(r'"[^"]*"|[^,]+', args):
        n += len(item) - 2 if item.startswith('"') else 1
    return n


def main():
    dis = {}
    for line in open(sys.argv[2]):
        a, size, op = line.split(None, 3)[:3]
        dis[int(a, 16)] = (int(size), op)
    hunk, at, scope, matched = -1, 0, "", 0
    out = []
    for n, label, op, args in lines(sys.argv[1]):
        low = (op or "").lower()
        if low == "equ":
            continue
        if low == "section" or (label or "").lower() == "section":
            hunk, at = hunk + 1, 0
            continue
        if low == "even":
            at += at & 1
        if hunk < 0:
            continue
        if low and low != "even" and not re.match(r"d[cs]\.", low) and at & 1:
            at += 1
        if label:
            if label.startswith("."):
                name = scope + label
            else:
                name = scope = label
            out.append((hunk, at, name))
        if not low or low == "even":
            continue
        m = re.match(r"(dc|ds)\.([bwl])$", low)
        if m:
            unit = UNITS[m.group(2)]
            if unit > 1 and at & 1:
                at += 1
                if label:
                    out[-1] = (hunk, at, out[-1][2])
            at += unit * (count(args) if m.group(1) == "dc" else product(args))
        elif hunk == 0:
            size, found = dis[at]
            if norm(low) != norm(found):
                sys.exit("line %d at %x: source has %s, slave has %s" % (n, at, op, found))
            at += size
            matched += 1
        else:
            sys.exit("line %d: unexpected %s" % (n, op))
    for h, a, name in out:
        print("%d %05x %s" % (h, a, name))
    print("%d instructions matched" % matched, file=sys.stderr)


if __name__ == "__main__":
    main()
