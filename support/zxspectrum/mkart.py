#!/usr/bin/env python3
"""Make src/zxspectrum/charset.c, the ZX Spectrum's glyphs, from the CoCo 3 art.

The Spectrum shows one ink and one paper in each 8x8 cell, the two sharing
BRIGHT. Each glyph is one cell: 8 bitmap bytes and one attribute.

Sources:
  support/coco/charset-16.image  the CoCo 3's 16-colour tiles 0x00-0x70
                               (grit's packed 4bpp copy of charset-16.png, low
                               nibble the left pixel), the indices the Adam's
                               src/adam/graphics.c draws
  support/zxspectrum/namco.fnt the Namco arcade font (96 glyphs from 0x20):
                               the letters, digits and punctuation, as in the
                               Adam, MSX and ColecoVision clients

Glyphs 0x00-0x7F (codes 0x80-0xFF draw glyph code-0x80 in the alt colour):
  0x00-0x70  the CoCo 3 tiles, text slots from the Namco font
  0x71       the rule under headings (drawLine)
  0x72       the badge fill: black
  0x73       the game-over band: solid yellow
  0x74       the text cursor (the CoCo 3's 0x3A, where the Namco colon goes)
  0x75-0x77  the middle row's join, where an upper board's far edge and the
             lower board's meet in one cell (the CoCo 3 has a row for each):
             each edge 2 pixels, a 2-pixel gap between; left, middle, right
  0x78-0x7F  blank

The frame and the badges take their colours from graphics.c's attribute map
(the board's, active or not); the colours are here, as BOARD_ATTRS.

A tile's two colours are its two most common Spectrum colours (black goes
with either brightness), every other pixel taking the nearer of the two;
OVERRIDES below fixes the tiles that rule gets wrong.

    support/zxspectrum/mkart.py [--preview DIR]

--preview (needs Pillow) writes DIR/tiles.png (every glyph at 4x) and
DIR/board4.png, DIR/board2.png, DIR/place.png (the Adam's layouts with
made-up play, at 3x), drawn from the tables written, so they are what the
Spectrum shows.
"""

import argparse
import os
import random
from collections import Counter

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SHEET = os.path.join(REPO, "support", "coco", "charset-16.image")
FONT = os.path.join(REPO, "support", "zxspectrum", "namco.fnt")
OUT = os.path.join(REPO, "src", "zxspectrum", "charset.c")

GLYPHS = 0x80
SHEET_TILES = 0x71

# Spectrum colours: (hue, bright). Hues: 0 black 1 blue 2 red 3 magenta
# 4 green 5 cyan 6 yellow 7 white. Black is (0, 0) in either set.
BLACK = (0, 0)
BLUE, RED, MAGENTA, GREEN, CYAN, YELLOW, WHITE = [(hue, 0) for hue in range(1, 8)]
(BRIGHT_BLUE, BRIGHT_RED, BRIGHT_MAGENTA, BRIGHT_GREEN, BRIGHT_CYAN, BRIGHT_YELLOW,
 BRIGHT_WHITE) = [(hue, 1) for hue in range(1, 8)]

# short names for the tables below
SEA = BRIGHT_BLUE
FIRE = BRIGHT_RED


def rgb(key):
    """FUSE's palette (the Go Spectrum desktop's core): normal C0, bright FF."""
    hue, bright = key
    level = 0xFF if bright else 0xC0
    return ((level if hue & 2 else 0), (level if hue & 4 else 0), (level if hue & 1 else 0))


def attr(ink, paper):
    bright = 1 if (ink[1] or paper[1]) else 0
    return (bright << 6) | (paper[0] << 3) | ink[0]


def distance(one, two):
    return sum((left - right) ** 2 for left, right in zip(one, two))


# The CoCo 3 sheet's palette -> the Spectrum's, the board in the bright set:
# 0 black, 1 dark grey, 2 light grey, 3 white, 4 teal, 5 light blue,
# 6 dark blue, 7 sea, 8 foam, 9 light foam, 10 dark red, 11 red,
# 12 red-orange, 13 orange, 14 yellow, 15 dark green
COCO = {0: BLACK, 1: BLACK, 2: BRIGHT_WHITE, 3: BRIGHT_WHITE, 4: BRIGHT_CYAN,
        5: SEA, 6: SEA, 7: SEA, 8: BRIGHT_CYAN, 9: BRIGHT_CYAN,
        10: FIRE, 11: FIRE, 12: FIRE, 13: BRIGHT_YELLOW, 14: BRIGHT_YELLOW,
        15: BRIGHT_GREEN}

# The Adam's text slots (src/adam/graphics.c): the Namco font's glyphs there,
# and the colon too (the menu's "Q: quit game"): the text cursor it held on
# the Adam moves to 0x74 (ICON_TEXT_CURSOR in src/zxspectrum/vars.h)
TEXT = set([0x20, 0x21, 0x27, 0x2C, 0x2D, 0x2E, 0x2F, 0x3A])
TEXT |= set(range(0x30, 0x3A)) | set(range(0x41, 0x5B))
TEXT_CURSOR_FROM, TEXT_CURSOR = 0x3A, 0x74
TEXT_INK = BRIGHT_WHITE
ALT_INK = BRIGHT_YELLOW

# A board's frame and badge (graphics.c drawPlayerName, as the CoCo 3's
# ROP_ACTIVE/ROP_INACTIVE): the board whose turn it is red, the others dimmed
# to the CoCo 3's teal; the badge a band of the frame's colour, the name on it
# (white on red; black on cyan, as white on the Spectrum's cyan barely reads)
CHROME_ON, CHROME_OFF = BRIGHT_RED, CYAN
BADGE_INK_ON, BADGE_INK_OFF = BRIGHT_WHITE, BLACK
JOIN_LEFT, JOIN_MID, JOIN_RIGHT = 0x75, 0x76, 0x77

# Per-tile fixes: {tile: {"map": {coco: zx}, "ink": zx, "paper": zx}}
#   map    replaces COCO for that tile before the two colours are chosen
#   ink    / paper force the pair (pixels then go to the nearer of the two)
#   clear  pixel columns (0 = left) forced to the paper
OVERRIDES = {}

# The board's frame (edges, the crossings beside the drawers, the far edges'
# arcs, the badges' corners): an orange pipe with a white highlight and grey
# rims there; here a 4-pixel red band on black, the same width every way
FRAME = {"map": {2: BLACK, 3: FIRE, 12: FIRE, 7: BLACK, 1: BLACK},
         "ink": FIRE, "paper": BLACK}
for tile in (0x02, 0x04, 0x22, 0x24, 0x3F, 0x40, 0x60, 0x61,
             0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x5C, 0x5D, 0x5E, 0x5F):
    OVERRIDES[tile] = FRAME
# where a drawer's white rail meets the frame, the rail's end would turn red
for tile, column in ((0x02, 0), (0x04, 0), (0x22, 7), (0x24, 7)):
    OVERRIDES[tile] = dict(FRAME, clear=[column])

# Ships: the grey hull white on the sea; its dark outline, shadow and teal
# windows go into the sea, so the windows show as holes
SHIP = {"map": {1: SEA, 4: SEA, 6: SEA}, "ink": BRIGHT_WHITE, "paper": SEA}
for tile in range(0x12, 0x18):
    OVERRIDES[tile] = SHIP

# A hit: a red fireball on the sea (its core yellow is lost); the second hit
# frame, which the game swaps in while a hit animates, is yellow, so the fire
# still flickers; the drawer's sunk-ship splat is red
HIT = {"map": {1: SEA, 6: SEA, 13: FIRE, 14: FIRE}, "ink": FIRE, "paper": SEA}
OVERRIDES[0x19] = HIT
OVERRIDES[0x1B] = {"map": {1: SEA, 6: SEA, 10: BRIGHT_YELLOW, 11: BRIGHT_YELLOW,
                           12: BRIGHT_YELLOW},
                   "ink": BRIGHT_YELLOW, "paper": SEA}
OVERRIDES[0x1C] = HIT

# The cursor, which blinks between the two glyphs of a cell: on the sea a
# yellow frame then a white one; on a hit yellow then red, frame and fire
# together; on a miss yellow then cyan, frame and rings together
OVERRIDES[0x06] = {"ink": BRIGHT_YELLOW, "paper": SEA}
OVERRIDES[0x07] = {"ink": BRIGHT_WHITE, "paper": SEA}
OVERRIDES[0x08] = {"map": {1: SEA, 6: SEA, 10: BRIGHT_YELLOW, 11: BRIGHT_YELLOW,
                           12: BRIGHT_YELLOW},
                   "ink": BRIGHT_YELLOW, "paper": SEA}
OVERRIDES[0x09] = {"map": {1: SEA, 6: SEA, 3: FIRE, 13: FIRE, 14: FIRE},
                   "ink": FIRE, "paper": SEA}
OVERRIDES[0x0A] = {"map": {6: SEA, 8: BRIGHT_YELLOW, 9: BRIGHT_YELLOW},
                   "ink": BRIGHT_YELLOW, "paper": SEA}
OVERRIDES[0x0B] = {"map": {6: SEA, 3: BRIGHT_CYAN}, "ink": BRIGHT_CYAN, "paper": SEA}

# The inactive badge's first cell: all paper, the band's colour (graphics.c)
OVERRIDES[0x62] = {"map": {4: BLACK}, "ink": BRIGHT_WHITE, "paper": BLACK}

# The clock beside the move timer: its rim and hands in the timer's yellow
OVERRIDES[0x1D] = {"map": {12: BLACK, 1: BLACK, 2: BRIGHT_YELLOW, 3: BRIGHT_YELLOW},
                   "ink": BRIGHT_YELLOW, "paper": BLACK}

# A table's player icon: a white figure, its arms parted by black
OVERRIDES[0x2A] = {"map": {2: BRIGHT_WHITE, 12: BRIGHT_WHITE, 13: BRIGHT_WHITE,
                           5: BRIGHT_WHITE, 8: BRIGHT_WHITE, 6: BLACK},
                   "ink": BRIGHT_WHITE, "paper": BLACK}

# The shell falling into the sea (attack frames 0x63-0x68): a white ball on
# the sea, then the dark splash rings the art has
OVERRIDES[0x63] = {"map": {0: SEA, 1: SEA}, "ink": BRIGHT_WHITE, "paper": SEA}
OVERRIDES[0x64] = {"map": {0: SEA, 1: SEA}, "ink": BRIGHT_WHITE, "paper": SEA}
for tile in range(0x65, 0x69):
    OVERRIDES[tile] = {"map": {1: BLACK, 2: BLACK}, "ink": BLACK, "paper": SEA}


def load_sheet():
    data = open(SHEET, "rb").read()
    return [[[(data[tile * 32 + line * 4 + col // 2] >> (4 if col & 1 else 0)) & 15
              for col in range(8)] for line in range(8)]
            for tile in range(len(data) // 32)]


def reduce_tile(pixels, fix):
    """8x8 CoCo 3 indices -> (8 bitmap bytes, attribute)."""
    cmap = dict(COCO)
    cmap.update(fix.get("map", {}))
    keys = [[cmap[pixel] for pixel in line] for line in pixels]
    ranked = [key for key, uses in Counter(key for line in keys for key in line).most_common()]
    paper = fix.get("paper", ranked[0])
    ink = fix.get("ink")
    if ink is None:
        # the next most common colour that can share the paper's BRIGHT
        others = [key for key in ranked if key != paper]
        fits = [key for key in others if BLACK in (key, paper) or key[1] == paper[1]]
        ink = fits[0] if fits else (others[0][0], paper[1]) if others else paper
    if BLACK not in (ink, paper) and ink[1] != paper[1]:
        raise SystemExit("ink %r and paper %r do not share BRIGHT" % (ink, paper))
    bits = []
    for line in keys:
        byte = 0
        for col, key in enumerate(line):
            if key == ink or (key != paper and
                              distance(rgb(key), rgb(ink)) < distance(rgb(key), rgb(paper))):
                byte |= 0x80 >> col
        for col in fix.get("clear", []):
            byte &= ~(0x80 >> col) & 0xFF
        bits.append(byte)
    return bits, attr(ink, paper)


def build():
    sheet = load_sheet()
    font = open(FONT, "rb").read()
    bits = [[0] * 8 for glyph in range(GLYPHS)]
    attrs = [attr(TEXT_INK, BLACK)] * GLYPHS
    for tile in range(SHEET_TILES):
        if tile in TEXT:
            bits[tile] = list(font[(tile - 0x20) * 8:(tile - 0x20) * 8 + 8])
            attrs[tile] = attr(TEXT_INK, BLACK)
        else:
            bits[tile], attrs[tile] = reduce_tile(sheet[tile], OVERRIDES.get(tile, {}))
    bits[TEXT_CURSOR], attrs[TEXT_CURSOR] = reduce_tile(
        sheet[TEXT_CURSOR_FROM], OVERRIDES.get(TEXT_CURSOR_FROM, {}))
    # The middle row's join: the upper board's edge (0x0C-0x0E) in rows 0-2,
    # the lower board's (0x0F-0x11) in rows 5-7, the bands thinned to 2 rows
    for join, upper, lower in ((JOIN_LEFT, 0x0C, 0x0F), (JOIN_MID, 0x0D, 0x10),
                               (JOIN_RIGHT, 0x0E, 0x11)):
        bits[join] = bits[upper][0:3] + [0, 0] + bits[lower][5:8]
        attrs[join] = attrs[upper]
    # 0x71 the rule, 0x72 the badge fill, 0x73 the game-over band
    bits[0x71] = [0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00]
    attrs[0x71] = attr(ALT_INK, BLACK)
    bits[0x72] = [0] * 8
    attrs[0x72] = attr(TEXT_INK, BLACK)
    bits[0x73] = [0xFF] * 8
    attrs[0x73] = attr(ALT_INK, BLACK)
    return bits, attrs


def write_c(bits, attrs):
    def rows(values, per):
        out = []
        for start in range(0, len(values), per):
            out.append("    " + ", ".join("0x%02X" % value for value in values[start:start + per]) + ",")
        return "\n".join(out)

    flat = [value for glyph in bits for value in glyph]
    with open(OUT, "w") as file:
        file.write("/* GENERATED by support/zxspectrum/mkart.py from the CoCo 3 art and the\n"
                   "   Namco font: tweak its OVERRIDES and run it again, don't edit this. */\n\n"
                   "#include <stdint.h>\n\n"
                   "/* 8 bitmap bytes a glyph, top line first */\n"
                   "const uint8_t glyphBits[%d] = {\n%s\n};\n\n" % (len(flat), rows(flat, 8)))
        file.write("/* one attribute a glyph: BRIGHT, paper, ink */\n"
                   "const uint8_t glyphAttr[%d] = {\n%s\n};\n\n" % (len(attrs), rows(attrs, 8)))
        file.write("/* a board's frame and badge band, the board active or not (graphics.c) */\n"
                   "const uint8_t boardAttr[4] = {\n%s\n};\n" % rows(BOARD_ATTRS, 4))


# frame active, frame inactive, badge active, badge inactive
BOARD_ATTRS = [attr(CHROME_ON, BLACK), attr(CHROME_OFF, BLACK),
               attr(BADGE_INK_ON, CHROME_ON), attr(BADGE_INK_OFF, CHROME_OFF)]

# ---- previews --------------------------------------------------------------

ALT_ATTR = attr(ALT_INK, BLACK)


def glyph_pixels(bits, attrs, code, over=0):
    if code >= 0x80:
        code -= 0x80
        colours = ALT_ATTR
    else:
        colours = attrs[code]
    if over:
        colours = over
    bright = (colours >> 6) & 1
    ink = rgb(((colours & 7), bright if colours & 7 else 0))
    paper = rgb((((colours >> 3) & 7), bright if (colours >> 3) & 7 else 0))
    return [[ink if bits[code][line] & (0x80 >> col) else paper for col in range(8)]
            for line in range(8)]


def picture(bits, attrs, board, scale):
    from PIL import Image
    image = Image.new("RGB", (256, 192))
    pixels = image.load()
    for row in range(24):
        for col in range(32):
            glyph = glyph_pixels(bits, attrs, board.cells[row * 32 + col],
                                 board.colours[row * 32 + col])
            for line in range(8):
                for dot in range(8):
                    pixels[col * 8 + dot, row * 8 + line] = glyph[line][dot]
    return image.resize((256 * scale, 192 * scale), Image.NEAREST)


class Board:
    """graphics.c's drawBoard/drawPlayerName/drawShip/..., the Adam's layout
    with the CoCo 3's colours: the active board's frame and badge red."""
    QUAD_COL = [5, 5, 17, 17]
    QUAD_ROW = [12, 1, 1, 12]
    LEGEND = [(2, 1), (1, 1), (0, 1), (0, 6), (1, 7)]

    def __init__(self, players):
        self.cells = [0x20] * 768
        self.colours = [0] * 768
        self.players = players
        self.field_col = 0 if players > 2 else 5
        self.active = 0
        for player in range(players):
            self.name(player, "", False)
            col, top = self.QUAD_COL[player] + self.field_col, self.QUAD_ROW[player]
            drawer = col + 11 if (player > 1 or (players == 2 and player > 0)) else col - 4
            for row in range(10):
                for cell in range(10):
                    self.cells[(top + row) * 32 + col + cell] = self.water(player, cell, row)
            for row in range(1, 9):
                for cell in range(3):
                    self.cells[(top + row) * 32 + drawer + cell] = 0x18

    @staticmethod
    def water(quadrant, col, row):
        return 0x6B + ((quadrant + ((row << 3) & 0xFF) % 5 + col) % 6)

    def put(self, col, row, code, over=0):
        self.cells[row * 32 + col] = code
        self.colours[row * 32 + col] = over

    def name(self, player, text, active):
        if active:
            self.active |= 1 << player
        else:
            self.active &= ~(1 << player)
        frame = BOARD_ATTRS[0 if active else 1]
        band = BOARD_ATTRS[2 if active else 3]
        col, top = self.QUAD_COL[player] + self.field_col, self.QUAD_ROW[player]
        left = not (player > 1 or (self.players == 2 and player > 0))
        if left:
            inner, outer, drawer, drawer_edge = col - 1, col + 10, col - 4, col - 5
        else:
            outer, inner, drawer, drawer_edge = col - 1, col + 10, col + 11, col + 14
        if player in (1, 2):
            badge, edge_row, edge = top - 1, top + 10, 0x0D
            self.put(col - 1, badge, 0x5C, frame)
            self.put(col + 10, badge, 0x5D, frame)
        else:
            badge, edge_row, edge = top + 10, top - 1, 0x10
            self.put(col - 1, badge, 0x5E, frame)
            self.put(col + 10, badge, 0x5F, frame)
        for row in range(10):
            self.put(outer, top + row, 0x40 if left else 0x3F, frame)
        self.put(inner, top, 0x02 if left else 0x22, frame)
        self.put(inner, top + 9, 0x04 if left else 0x24, frame)
        for row in range(1, 9):
            self.put(inner, top + row, 0x60 if left else 0x61, frame)
        # the far edge: on the middle row, shared with the board above or
        # below when there is one, in red if either is active
        pair = 0x03 if player < 2 else 0x0C
        if edge_row == 11 and (self.players >= 4 or (player < 2 and self.players >= 2)):
            join = BOARD_ATTRS[0 if self.active & pair else 1]
            self.put(col - 1, edge_row, JOIN_LEFT, join)
            self.put(col + 10, edge_row, JOIN_RIGHT, join)
            for cell in range(10):
                self.put(col + cell, edge_row, JOIN_MID, join)
        else:
            self.put(col - 1, edge_row, edge - 1, frame)
            self.put(col + 10, edge_row, edge + 1, frame)
            for cell in range(10):
                self.put(col + cell, edge_row, edge, frame)
        for cell in range(3):
            self.put(drawer + cell, top, 0x28)
            self.put(drawer + cell, top + 9, 0x29)
        for row in range(1, 9):
            self.put(drawer_edge, top + row, 0x05 if left else 0x26)
        corner = 0x01 if left else 0x23
        self.put(drawer_edge, top, corner)
        self.put(drawer_edge, top + 9, corner + 2)
        # the badge: one band of the frame's colour, the name on it
        self.put(col, badge, 0x5B if active else 0x62, band)
        count = 1
        for letter in text.upper()[:9]:
            self.put(col + count, badge, ord(letter), band)
            count += 1
        while count < 10:
            self.put(col + count, badge, 0x72, band)
            count += 1

    def ship(self, quadrant, size, pos):
        vertical = pos > 99
        pos -= 100 if vertical else 0
        col = self.QUAD_COL[quadrant] + self.field_col + pos % 10
        row = self.QUAD_ROW[quadrant] + pos // 10
        code = 0x17 if vertical else 0x12
        for part in range(size):
            self.put(col, row, code)
            if vertical:
                row += 1
                code = 0x15 if part == size - 2 else 0x16
            else:
                col += 1
                code = 0x14 if part == size - 2 else 0x13

    def legend(self, player, index, size, intact):
        col = self.QUAD_COL[player] + self.LEGEND[index][0] + self.field_col
        row = self.QUAD_ROW[player] + self.LEGEND[index][1]
        col += 11 if (player > 1 or (player > 0 and self.field_col > 0)) else -4
        code = 0x17
        for part in range(size):
            self.put(col, row + part, code if intact else 0x1C)
            code = 0x15 if part == size - 2 else 0x16

    def shots(self, quadrant, seed, count):
        dice = random.Random(seed)
        for shot in range(count):
            pos = dice.randrange(100)
            self.put(self.QUAD_COL[quadrant] + self.field_col + pos % 10,
                     self.QUAD_ROW[quadrant] + pos // 10, 0x19 if shot % 3 == 0 else 0x1A)

    def text(self, col, row, text, alt=False):
        """drawText, or drawTextAlt: all but the capitals in the alt colour."""
        for offset, letter in enumerate(text):
            code = ord(letter)
            if alt and not (0x41 <= code <= 0x5A):
                if 0x61 <= code <= 0x7A:
                    code -= 32
                if 0x20 <= code <= 0x5A:
                    code += 0x80
            elif 0x61 <= code <= 0x7A:
                code -= 32
            self.put(col + offset, row, code)


def previews(bits, attrs, out):
    # Pillow for the pictures only: the build (in defoogi) has none
    from PIL import Image, ImageDraw
    os.makedirs(out, exist_ok=True)
    fleet = [5, 4, 3, 3, 2]

    # every glyph, 16 a row, at 4x, with its index
    zoom = 4
    sheet = Image.new("RGB", (16 * (8 * zoom + 6) + 6, 8 * (8 * zoom + 18) + 6), (48, 48, 48))
    draw = ImageDraw.Draw(sheet)
    for code in range(GLYPHS):
        glyph = glyph_pixels(bits, attrs, code)
        image = Image.new("RGB", (8, 8))
        image.putdata([pixel for line in glyph for pixel in line])
        image = image.resize((8 * zoom, 8 * zoom), Image.NEAREST)
        left = 6 + (code % 16) * (8 * zoom + 6)
        top = 6 + (code // 16) * (8 * zoom + 18)
        sheet.paste(image, (left, top + 12))
        draw.text((left, top), "%02X" % code, fill=(220, 220, 220))
    sheet.save(os.path.join(out, "tiles.png"))

    # four players, mid-game, the cursor on player 2's board
    board = Board(4)
    for size, pos in zip(fleet, [11, 104, 166, 87, 155]):
        board.ship(0, size, pos)
    for player in range(4):
        for index, size in enumerate(fleet):
            board.legend(player, index, size,
                         not ((player == 1 and index == 2) or (player == 3 and index == 4)))
    for quadrant in range(4):
        board.shots(quadrant, 7 + quadrant, 14)
    board.put(Board.QUAD_COL[2] + 4, Board.QUAD_ROW[2] + 5, 0x06)
    board.put(Board.QUAD_COL[1] + 7, Board.QUAD_ROW[1] + 3, 0x1B)
    board.put(Board.QUAD_COL[3] + 6, Board.QUAD_ROW[3] + 2, 0x65)
    board.name(0, "YOU", False)
    board.name(1, "ERIC", True)
    board.name(2, "THOM", False)
    board.name(3, "BOT 3", False)
    board.text(9, 23, "pick a target", alt=True)
    board.text(28, 23, "12", alt=True)
    board.put(31, 23, 0x1D)
    board.put(0, 23, 0x1E)
    board.put(1, 23, 0x1F)
    picture(bits, attrs, board, 3).save(os.path.join(out, "board4.png"))

    # two players, the game over band
    board = Board(2)
    for size, pos in zip(fleet, [11, 104, 166, 87, 155]):
        board.ship(0, size, pos)
    for player in range(2):
        for index, size in enumerate(fleet):
            board.legend(player, index, size, not (player == 1 and index < 3))
    for quadrant in range(2):
        board.shots(quadrant, 3 + quadrant, 24)
    board.name(0, "YOU", True)
    board.name(1, "AI BOT", False)
    for col in range(32):
        board.put(col, 22, 0x73)
        board.put(col, 23, 0x20)
    board.text(12, 23, "YOU WON")
    picture(bits, attrs, board, 3).save(os.path.join(out, "board2.png"))

    # one board: placing the fleet
    board = Board(1)
    board.ship(0, 5, 22)
    board.ship(0, 4, 145)
    board.name(0, "YOU", True)
    board.text(8, 23, "press R to rotate", alt=True)
    board.text(5, 22, "place your fleet", alt=True)
    picture(bits, attrs, board, 3).save(os.path.join(out, "place.png"))


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--preview", metavar="DIR", help="write preview pictures to DIR")
    args = parser.parse_args()
    bits, attrs = build()
    write_c(bits, attrs)
    print("wrote", os.path.relpath(OUT, REPO), "(%d glyphs)" % GLYPHS)
    if args.preview:
        previews(bits, attrs, args.preview)
        print("previews in", args.preview)


if __name__ == "__main__":
    main()
