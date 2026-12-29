#!/usr/bin/env python3
"""Compare the C functions of the engine with what the Blood code says about them.

    python3 tools/check_c.py

A `bool` in Blood has one byte, and an `int` in C has four. On Linux both can work together by luck. On Windows an argument
comes with old bytes beside it, and `false` can become true. So such an argument must have the same size on both sides, and both sides must have the
same number of arguments. A slice in Blood counts as two: where it starts, and how long it is."""
import glob, os, re, sys

os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
SMALL = {"bool": r"\b(bool|_Bool)\b", "u8": r"\b(unsigned char|uint8_t)\b", "i8": r"\b(signed char|int8_t)\b", "u16": r"\b(unsigned short|uint16_t)\b", "i16": r"\b(short|int16_t)\b"}


def split(text):
    parts, depth, now = [], 0, ""
    for c in text:
        depth += (c in "[(<") - (c in "])>")
        if c == "," and depth == 0: parts.append(now); now = ""
        else: now += c
    return [p.strip() for p in parts + [now] if p.strip() not in ("", "void")]


made = {}
for path in sorted(glob.glob("native/*.c") + glob.glob("native/web/*.c")):
    for m in re.finditer(r"^[A-Za-z_][\w \*]*?\b(b2d_\w+)\(([^)]*)\)\s*\{", open(path, encoding="utf-8").read(), re.M):
        made.setdefault(m[1], []).append((path, split(m[2])))

bad = seen = 0
for path in sorted(glob.glob("src/*.blood")):
    for m in re.finditer(r'fn \w+\(([^)]*)\)[^=\n]*= "(b2d_\w+)"', open(path, encoding="utf-8").read()):
        args = []
        for a in split(m[1]):
            kind = a.rpartition(": ")[2]
            if "@ptr" in a: args.append("pointer")
            elif kind == "str" or kind.startswith("[") and ";" not in kind: args += ["pointer", "u64"]
            else: args.append(kind)
        for where, c in made.get(m[2], []):
            seen += 1
            if len(c) != len(args):
                bad += 1; print(f"{where}: {m[2]} has {len(c)} arguments, and {path} gives {len(args)}"); continue
            for kind, a in zip(args, c):
                if kind in SMALL and ("*" in a or not re.search(SMALL[kind], a)): bad += 1; print(f"{where}: {m[2]} takes `{a}`, and {path} gives a `{kind}`")
print(f"{seen} functions compared, {bad} mistakes")
sys.exit(bad > 0)
