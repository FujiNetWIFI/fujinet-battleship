#!/usr/bin/env python3
"""Turn src/pmd85/font.txt and symbols.txt into src/pmd85/font.asm.

font.txt holds the text glyphs, codes 0x20-0x7F but a-z, which are drawn
with the glyphs of A-Z (text is capitals only). A glyph is a header line

    @ 41 A

(the code in hex, then an optional name) followed by eight rows of six
columns, '#' for a lit pixel and '.' for a dark one, leftmost column first.
Lines starting with ';' or empty lines are ignored.

symbols.txt holds the symbols, codes 0x80-0xFF, in the same form except that
a lit pixel is the letter of its colour class (CLASSES below), or F for a
frame colour, and a header can name several codes:

    @ 81/91 frame_v     F is M (the active player) at 0x81 and G (the
                        others) at 0x91
    @ A8,B0 sea         the same glyph at 0xA8 and 0xB0

A row can have one class only, and so can each pair of rows (0-1, 2-3, 4-5,
6-7), which ColorACE colours together; a dark row takes its pair's class.

A PMD 85 video byte holds six pixels in bits 0-5 with bit 0 the leftmost, and
bits 6-7 are the colour attribute. The glyph rows are written that way, with
bits 6-7 clear: text gets its colour and inversion as it is drawn
(src/pmd85/screen.asm), symbols get theirs from _pmd_sym_classes when the
game picks a colour mode (src/pmd85/graphics.c). That table has a 16-bit
word per symbol, a nibble per row pair (rows 0-1 in bits 0-3): the class,
its index in CLASSES, which is the index into the palettes in graphics.c.
Codes missing between 0x20 and 0xFF are blank glyphs. The table leaves out
a-z, so the glyph of code c is at _pmd_glyphs + (c - 0x20) * 8 below 0x61
and at _pmd_glyphs + (c - 0x20 - 26) * 8 from 0x7B on (src/pmd85/screen.asm).
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.normpath(os.path.join(HERE, "..", "..", "src", "pmd85"))
FONT = os.path.join(SRC, "font.txt")
SYMBOLS = os.path.join(SRC, "symbols.txt")
DST = os.path.join(SRC, "font.asm")

FIRST = 0x20
FIRST_SYMBOL = 0x80
LOWER_FIRST, LOWER_LAST = 0x61, 0x7A  # not in the table: drawn as A-Z
LAST = 0xFF
ROWS = 8
COLS = 6
# The order of the palettes in src/pmd85/graphics.c
CLASSES = "WRCSrGMNKhBwAmb"
FRAME_ACTIVE, FRAME_INACTIVE = "M", "G"


def parse(path, symbols):
    """Return {code: rows}, rows being 8 strings of 6 pixel letters."""
    glyphs = {}
    codes = None
    rows = []
    header_line = 0

    def finish():
        if len(rows) != ROWS:
            sys.exit(f"{path}:{header_line}: {len(rows)} rows, not {ROWS}")
        frame = any("F" in r for r in rows)
        if frame != (codes[0] == "pair"):
            sys.exit(f"{path}:{header_line}: F pixels need a <code>/<code> header, and only they")
        if codes[0] == "pair":
            glyphs[codes[1]] = [r.replace("F", FRAME_ACTIVE) for r in rows]
            glyphs[codes[2]] = [r.replace("F", FRAME_INACTIVE) for r in rows]
        else:
            for c in codes[1:]:
                glyphs[c] = list(rows)

    with open(path) as f:
        for n, raw in enumerate(f, 1):
            line = raw.rstrip("\n")
            if not line.strip() or line.startswith(";"):
                continue
            if line.startswith("@"):
                if codes is not None:
                    finish()
                m = re.match(r"@\s*(\S+)", line)
                spec = m.group(1) if m else ""
                try:
                    if "/" in spec:
                        a, b = spec.split("/")
                        codes = ["pair", int(a, 16), int(b, 16)]
                    else:
                        codes = ["list"] + [int(c, 16) for c in spec.split(",")]
                except ValueError:
                    sys.exit(f"{path}:{n}: bad glyph header: {line!r}")
                lo, hi = (FIRST_SYMBOL, LAST) if symbols else (FIRST, FIRST_SYMBOL - 1)
                for c in codes[1:]:
                    if not lo <= c <= hi:
                        sys.exit(f"{path}:{n}: code {c:#04x} is outside {lo:#04x}-{hi:#04x}")
                    if LOWER_FIRST <= c <= LOWER_LAST:
                        sys.exit(f"{path}:{n}: no glyphs for a-z: they are drawn as A-Z")
                    if c in glyphs:
                        sys.exit(f"{path}:{n}: code {c:#04x} defined twice")
                rows = []
                header_line = n
                continue
            if codes is None:
                sys.exit(f"{path}:{n}: pixel row before any '@' header")
            row = line.strip()
            allowed = set("." + CLASSES + "F") if symbols else set("#.")
            if len(row) != COLS or set(row) - allowed:
                sys.exit(f"{path}:{n}: row must be {COLS} of {''.join(sorted(allowed))}: {row!r}")
            rows.append(row)
    if codes is not None:
        finish()
    return glyphs


def classes(code, rows):
    """The class index of each row, checked: one per row and per row pair."""
    cls = []
    for r, row in enumerate(rows):
        lit = set(row) - {"."}
        if len(lit) > 1:
            sys.exit(f"symbol {code:#04x} row {r}: more than one colour: {row!r}")
        cls.append(CLASSES.index(lit.pop()) if lit else None)
    for p in range(0, ROWS, 2):
        a, b = cls[p], cls[p + 1]
        if a is not None and b is not None and a != b:
            sys.exit(f"symbol {code:#04x} rows {p}-{p + 1}: two colours in a ColorACE row pair")
        k = a if a is not None else b if b is not None else 0
        cls[p] = cls[p + 1] = k
    return cls


def pixels(row):
    return sum(1 << i for i, c in enumerate(row) if c != ".")


def main():
    glyphs = parse(FONT, False)
    glyphs.update(parse(SYMBOLS, True))
    out = [
        "; Generated by support/pmd85/mkfont.py from src/pmd85/font.txt and",
        "; symbols.txt -- edit those.",
        ";",
        f"; 6x8 glyphs, 8 bytes each, for codes {FIRST:#04x}-{LAST:#04x} but a-z. Bits 0-5 are the",
        "; pixels (bit 0 leftmost), bits 6-7 the colour: clear here, set for the",
        "; symbols from _pmd_sym_classes when the game picks a colour mode.",
        "",
        "    SECTION data_user",
        "",
        "    PUBLIC  _pmd_glyphs",
        "    PUBLIC  _pmd_sym_classes",
        "",
        "_pmd_glyphs:",
    ]
    for code in range(FIRST, LAST + 1):
        if LOWER_FIRST <= code <= LOWER_LAST:
            continue
        rows = glyphs.get(code, ["." * COLS] * ROWS)
        out.append("    defb    " + ", ".join(f"${pixels(r):02X}" for r in rows) + f"  ; {code:02X}")
    out += ["", "; Colour class per symbol row pair, a nibble each, rows 0-1 lowest", "",
            "_pmd_sym_classes:"]
    for code in range(FIRST_SYMBOL, LAST + 1):
        rows = glyphs.get(code, ["." * COLS] * ROWS)
        word = sum(k << (2 * p) for p, k in enumerate(classes(code, rows)) if p % 2 == 0)
        out.append(f"    defw    ${word:04X}  ; {code:02X}")
    out.append("")
    text = "\n".join(out)
    try:
        with open(DST) as f:
            if f.read() == text:
                return
    except FileNotFoundError:
        pass
    with open(DST, "w") as f:
        f.write(text)


if __name__ == "__main__":
    main()
