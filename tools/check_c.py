#!/usr/bin/env python3
"""Compare the C functions of the engine with what the Blood code says about them.

    python3 tools/check_c.py

A `bool` in Blood has one byte, and an `int` in C has four. On Linux both can work together by luck. On Windows an argument
comes with old bytes beside it, and `false` can become true. So such an argument must have the same size on both sides, and both sides must have the
same number of arguments. A slice in Blood counts as two: where it starts, and how long it is.

The length of a slice is a `size_t`, which has 32 bits on the web. A `u64` is a `uint64_t`, which has 64 bits everywhere."""
import glob, os, re, sys

os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
SIZES = {"bool": r"\b(bool|_Bool)\b", "u8": r"\b(unsigned char|uint8_t)\b", "i8": r"\b(signed char|int8_t)\b", "u16": r"\b(unsigned short|uint16_t)\b", "i16": r"\b(short|int16_t)\b",
         "u64": r"\b(uint64_t|Uint64)\b", "i64": r"\b(int64_t|Sint64)\b", "length": r"\bsize_t\b"}

# The web has its own version of these.
NOT_WEB = {"native/" + n for n in ("shim.c", "files.c", "android.c", "net.c", "http.c", "play.c", "share.c", "xr.c")}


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
        made.setdefault(m[1], []).append((path, split(m[2]), m[0][:m[0].index(m[1])]))

bad = seen = 0
for path in sorted(glob.glob("src/*.blood")):
    for m in re.finditer(r'fn \w+\(([^)]*)\)([^=\n]*)= "(b2d_\w+)"', open(path, encoding="utf-8").read()):
        args = []
        for a in split(m[1]):
            kind = a.rpartition(": ")[2]
            kind = kind.removeprefix("mut ")
            if "@ptr" in a: args.append("pointer")
            elif kind == "str" or kind.startswith("[") and ";" not in kind: args += ["pointer", "length"]
            else: args.append("pointer" if a.startswith("mut ") or "mut " in a else kind)
        back, name = m[2].partition("->")[2].strip(), m[3]
        for where, c, gives in made.get(name, []):
            seen += 1
            if len(c) != len(args):
                bad += 1; print(f"{where}: {name} has {len(c)} arguments, and {path} gives {len(args)}"); continue
            for kind, a in zip(args, c):
                # An address that Blood keeps in a `u64` can come back as a pointer where both have 64 bits.
                if kind not in SIZES or kind == "u64" and "*" in a and where in NOT_WEB: continue
                if "*" in a or not re.search(SIZES[kind], a): bad += 1; print(f"{where}: {name} takes `{a}`, and {path} gives " + ("the length of a slice" if kind == "length" else f"a `{kind}`"))
            if back in ("u64", "i64") and not re.search(SIZES[back], gives) and not ("*" in gives and where in NOT_WEB): bad += 1; print(f"{where}: {name} gives `{gives.strip()}`, and {path} takes a `{back}`")
print(f"{seen} functions compared, {bad} mistakes")
sys.exit(bad > 0)
