/*
  Graphics functionality - ZX Spectrum

  The Adam's board (src/adam/graphics.c), drawn on the Spectrum's own bitmap
  and attributes. A 768-byte map holds one glyph code a cell, as the Adam's
  name table does, and src/zxspectrum/screen.asm draws runs of the map, each
  cell a glyph's 8 bitmap bytes and one attribute (one ink, one paper, one
  BRIGHT a cell).
  Codes 0x80-0xFF draw glyph code-0x80 in the alt colour, the Adam's alt
  copies of 0x20-0x5A. The glyphs are made by support/zxspectrum/mkart.py from
  the CoCo 3 art and the Namco font. The map's copy backs saveScreenBuffer().

  Layout and glyph indices follow the Adam's client, itself the CoCo's.
*/

#include "../misc.h"

// src/zxspectrum/screen.asm
extern uint8_t zx_map[768];
extern uint8_t zx_attrs[768]; // 0, or a cell's own colours (a board's frame, badge)
extern uint16_t zx_blit_off, zx_blit_n;
extern void zx_blit(void);
extern void zx_cls(void);
extern void zx_vsync(void);

// src/zxspectrum/charset.c: a board's frame and badge colours, active and not
extern const uint8_t boardAttr[4];
#define FRAME_ON boardAttr[0]
#define FRAME_OFF boardAttr[1]
#define BADGE_ON boardAttr[2]
#define BADGE_OFF boardAttr[3]

// src/zxspectrum/input.c and sound.c: every frame
extern void zxPollKeys(void);
extern uint8_t zxSoundFrame(void);

#define TILE_BLANK 0x20
#define TILE_SEA 0x18
#define TILE_HIT 0x19
#define TILE_MISS 0x1A
#define TILE_HIT2 0x1B
#define TILE_HIT_LEGEND 0x1C
#define TILE_CLOCK 0x1D
#define TILE_CONN_1 0x1E
#define TILE_CONN_2 0x1F
#define TILE_ATTACK_ANIM 0x63 // 6 frames
#define TILE_WATER_BASE 0x6B  // 6 water sparkle variants
#define TILE_RULE 0x71
#define TILE_BADGE_FILL 0x72
#define TILE_BAND 0x73
#define TILE_INACTIVE_MARK 0x62

// Board chrome (CoCo3 glyph vocabulary - the charset-16.png tile indices)
#define CHAR_OUTSIDE_EDGE_LEFT 0x40
#define CHAR_OUTSIDE_EDGE_RIGHT 0x3F
#define CHAR_INSIDE_EDGE_LEFT 0x60
#define CHAR_INSIDE_EDGE_RIGHT 0x61
#define CHAR_CROSS_LEFT_UPPER 0x02
#define CHAR_CROSS_LEFT_LOWER 0x04
#define CHAR_CROSS_RIGHT_UPPER 0x22
#define CHAR_CROSS_RIGHT_LOWER 0x24
// "UPPER" set = field sits below the edge; "LOWER" set = field above it
#define CHAR_FAR_EDGE_UPPER 0x10 // corners 0x0F / 0x11
#define CHAR_FAR_EDGE_LOWER 0x0D // corners 0x0C / 0x0E
#define CHAR_DRAWER_CORNER_LEFT 0x01  // +2 = bottom corner
#define CHAR_DRAWER_CORNER_RIGHT 0x23 // +2 = bottom corner
#define CHAR_DRAWER_EDGE_TOP 0x28
#define CHAR_DRAWER_EDGE_BOTTOM 0x29
#define CHAR_DRAWER_EDGE_LEFT 0x05
#define CHAR_DRAWER_EDGE_RIGHT 0x26
#define CHAR_BULLET 0x5B
// The middle row, where an upper board's far edge and the lower board's meet
// (the CoCo 3 has a row for each): both edges in one glyph
#define JOIN_ROW 11
#define CHAR_JOIN_LEFT 0x75
#define CHAR_JOIN 0x76
#define CHAR_JOIN_RIGHT 0x77
#define FIELDX_1V1 5

#define screen zx_map
static uint8_t screenBak[768], attrsBak[768];

// The boards whose turn it is (bit = board), for the row two boards share
static uint8_t activeMask;

static uint8_t fieldX = 0, playerCount = 0;

/**
 * @brief Top left of each playfield quadrant (char cells)
 */
static const uint8_t quadrantX[4] = {5, 5, 17, 17};
static const uint8_t quadrantY[4] = {12, 1, 1, 12};

/**
 * @brief offset of ships within legend/drawer (x, y in cells)
 */
static const uint8_t legendShipOffset[5][2] = {
    {2, 1},
    {1, 1},
    {0, 1},
    {0, 6},
    {1, 7},
};

#define xyoff(col, row) ((uint16_t)(row)*WIDTH + (col))

// Defined in this file
void drawShipInternal(uint16_t off, uint8_t size, uint8_t delta);

/// @brief Water sparkle variant for a field cell (CoCo3 formula)
static uint8_t waterTile(uint8_t quadrant, uint8_t col, uint8_t row)
{
    return TILE_WATER_BASE + ((quadrant + (((uint8_t)(row << 3)) % 5) + col) % 6);
}

/// @brief Draw a range of the map on the screen
static void blit(uint16_t off, uint16_t count)
{
    if (off >= 768)
        return;
    if (count > 768 - off)
        count = 768 - off;
    if (count == 0)
        return;
    zx_blit_off = off;
    zx_blit_n = count;
    zx_blit();
}

/// @brief Set a single cell in the map and on the screen
static void cell(uint16_t off, uint8_t glyph)
{
    if (off >= 768)
        return;
    screen[off] = glyph;
    zx_attrs[off] = 0;
    zx_blit_off = off;
    zx_blit_n = 1;
    zx_blit();
}

uint8_t cycleNextColor()
{
    return 0;
}

// The next frame's interrupt (the ROM's, IM 1, which counts FRAMES at
// 5C78h): on a 48K with a sound on, the beeper plays up to it; the keyboard
// is read once a frame
void waitvsync()
{
    if (!zxSoundFrame())
        zx_vsync();
    zxPollKeys();
}

void initGraphics()
{
    // Black border, black screen
    zx_cls();
    resetScreen();
}

void resetGraphics()
{
}

void resetScreen()
{
    memset(screen, TILE_BLANK, sizeof(screen));
    memset(zx_attrs, 0, sizeof(zx_attrs));
    blit(0, 768);
}

bool saveScreenBuffer()
{
    memcpy(screenBak, screen, sizeof(screen));
    memcpy(attrsBak, zx_attrs, sizeof(attrsBak));
    return true;
}

void restoreScreenBuffer()
{
    memcpy(screen, screenBak, sizeof(screen));
    memcpy(zx_attrs, attrsBak, sizeof(attrsBak));
    blit(0, 768);
}

void drawText(uint8_t col, uint8_t row, const char *text)
{
    static uint16_t off;
    static uint8_t chr, count;

    if (row >= HEIGHT)
        row = HEIGHT - 1;
    if (col >= WIDTH) // centered text wider than the screen (33-char prompts)
        col = 0;

    off = xyoff(col, row);
    count = 0;
    while ((chr = *text++) && col + count < WIDTH)
    {
        if (chr >= 97 && chr <= 122)
            chr -= 32;
        zx_attrs[off + count] = 0;
        screen[off + count++] = chr;
    }
    blit(off, count);
}

void drawTextAlt(uint8_t col, uint8_t row, const char *text)
{
    static uint16_t off;
    static uint8_t chr, count;

    if (row >= HEIGHT)
        row = HEIGHT - 1;
    if (col >= WIDTH) // centered text wider than the screen (33-char prompts)
        col = 0;

    off = xyoff(col, row);
    count = 0;
    while ((chr = *text++) && col + count < WIDTH)
    {
        if (chr < 65 || chr > 90)
        {
            // Alternate color for anything not originally a capital letter
            if (chr >= 97 && chr <= 122)
                chr -= 32;
            if (chr >= 0x20 && chr <= 0x5A)
                chr += 0x80;
        }
        zx_attrs[off + count] = 0;
        screen[off + count++] = chr;
    }
    blit(off, count);
}

void drawIcon(uint8_t col, uint8_t row, uint8_t icon)
{
    cell(xyoff(col, row), icon);
}

void drawBlank(uint8_t col, uint8_t row)
{
    cell(xyoff(col, row), TILE_BLANK);
}

void drawSpace(uint8_t col, uint8_t row, uint8_t width)
{
    static uint16_t off;
    if (row >= HEIGHT)
        row = HEIGHT - 1;
    off = xyoff(col, row);
    memset(screen + off, TILE_BLANK, width);
    memset(zx_attrs + off, 0, width);
    blit(off, width);
}

void drawLine(uint8_t col, uint8_t row, uint8_t width)
{
    static uint16_t off;
    if (row >= HEIGHT)
        row = HEIGHT - 1;
    off = xyoff(col, row);
    memset(screen + off, TILE_RULE, width);
    memset(zx_attrs + off, 0, width);
    blit(off, width);
}

void drawBox(uint8_t col, uint8_t row, uint8_t width, uint8_t height)
{
    cell(xyoff(col, row), 0x3B);
    cell(xyoff(col + width + 1, row), 0x3C);
    cell(xyoff(col, row + height + 1), 0x3D);
    cell(xyoff(col + width + 1, row + height + 1), 0x3E);
}

void drawClock()
{
    cell(xyoff(WIDTH - 1, HEIGHT - 1), TILE_CLOCK);
}

void drawConnectionIcon(bool show)
{
    cell(xyoff(0, HEIGHT - 1), show ? TILE_CONN_1 : TILE_BLANK);
    cell(xyoff(1, HEIGHT - 1), show ? TILE_CONN_2 : TILE_BLANK);
}

// A cell and its own colours (0: its glyph's), in the map, not yet drawn
static void put(uint16_t off, uint8_t glyph, uint8_t colours)
{
    screen[off] = glyph;
    zx_attrs[off] = colours;
}

// The board's frame and its name badge, as the CoCo 3 draws them: the board
// whose turn it is red, the others dimmed to cyan (src/coco/graphics.c's
// ROP_ACTIVE/ROP_INACTIVE); the badge a band of the frame's colour with the
// name on it. The drawer is the same either way.
void drawPlayerName(uint8_t player, const char *name, bool active)
{
    static uint8_t col, row, badgeRow, edgeRow, innerCol, outerCol, drawX, drawEdge;
    static uint8_t idx, count, chr, left, edge, frame, band;
    static uint16_t off;

    if (active)
        activeMask |= 1 << player;
    else
        activeMask &= ~(1 << player);
    frame = active ? FRAME_ON : FRAME_OFF;
    band = active ? BADGE_ON : BADGE_OFF;

    col = quadrantX[player] + fieldX;
    row = quadrantY[player];
    left = !(player > 1 || (playerCount == 2 && player > 0));

    if (left)
    {
        // Left ship drawer
        innerCol = col - 1;
        outerCol = col + 10;
        drawX = col - 4;
        drawEdge = col - 5;
    }
    else
    {
        // Right ship drawer
        outerCol = col - 1;
        innerCol = col + 10;
        drawX = col + 11;
        drawEdge = col + 14;
    }

    if (player == 1 || player == 2)
    {
        // Upper boards: badge above field, far edge below (field above edge)
        badgeRow = row - 1;
        edgeRow = row + 10;
        edge = CHAR_FAR_EDGE_LOWER;
        put(xyoff(col - 1, badgeRow), 0x5C, frame);
        put(xyoff(col + 10, badgeRow), 0x5D, frame);
    }
    else
    {
        // Lower boards: badge below field, far edge above (field below edge)
        badgeRow = row + 10;
        edgeRow = row - 1;
        edge = CHAR_FAR_EDGE_UPPER;
        put(xyoff(col - 1, badgeRow), 0x5E, frame);
        put(xyoff(col + 10, badgeRow), 0x5F, frame);
    }

    // Outside edge
    for (idx = 0; idx < 10; idx++)
        put(xyoff(outerCol, row + idx), left ? CHAR_OUTSIDE_EDGE_LEFT : CHAR_OUTSIDE_EDGE_RIGHT, frame);

    // Inner edge (adjacent to ships drawer) with drawer cross-sections
    put(xyoff(innerCol, row), left ? CHAR_CROSS_LEFT_UPPER : CHAR_CROSS_RIGHT_UPPER, frame);
    put(xyoff(innerCol, row + 9), left ? CHAR_CROSS_LEFT_LOWER : CHAR_CROSS_RIGHT_LOWER, frame);
    for (idx = 1; idx < 9; idx++)
        put(xyoff(innerCol, row + idx), left ? CHAR_INSIDE_EDGE_LEFT : CHAR_INSIDE_EDGE_RIGHT, frame);

    // Far horizontal edge. On the middle row an upper board and the board
    // below it (boards 1 and 0, 2 and 3) share the cells when both are in
    // the game: both edges, red if either board is active.
    if (edgeRow == JOIN_ROW && (playerCount > 3 || (player < 2 && playerCount > 1)))
    {
        chr = (activeMask & (player < 2 ? 0x03 : 0x0C)) ? FRAME_ON : FRAME_OFF;
        put(xyoff(col - 1, edgeRow), CHAR_JOIN_LEFT, chr);
        put(xyoff(col + 10, edgeRow), CHAR_JOIN_RIGHT, chr);
        for (idx = 0; idx < 10; idx++)
            put(xyoff(col + idx, edgeRow), CHAR_JOIN, chr);
    }
    else
    {
        // The edge glyphs hug the field side of the row; the corners are edge-1/edge+1
        put(xyoff(col - 1, edgeRow), edge - 1, frame);
        put(xyoff(col + 10, edgeRow), edge + 1, frame);
        for (idx = 0; idx < 10; idx++)
            put(xyoff(col + idx, edgeRow), edge, frame);
    }

    // Ship drawer horizontal edges, vertical edge, corners
    for (idx = 0; idx < 3; idx++)
    {
        put(xyoff(drawX + idx, row), CHAR_DRAWER_EDGE_TOP, 0);
        put(xyoff(drawX + idx, row + 9), CHAR_DRAWER_EDGE_BOTTOM, 0);
    }
    for (idx = 1; idx < 9; idx++)
        put(xyoff(drawEdge, row + idx), left ? CHAR_DRAWER_EDGE_LEFT : CHAR_DRAWER_EDGE_RIGHT, 0);
    put(xyoff(drawEdge, row), left ? CHAR_DRAWER_CORNER_LEFT : CHAR_DRAWER_CORNER_RIGHT, 0);
    put(xyoff(drawEdge, row + 9), (left ? CHAR_DRAWER_CORNER_LEFT : CHAR_DRAWER_CORNER_RIGHT) + 2, 0);

    // The badge: the missile (active) or a plain cell, then the name, on the band
    off = xyoff(col, badgeRow);
    put(off, active ? CHAR_BULLET : TILE_INACTIVE_MARK, band);
    count = 1;
    while ((chr = *name++) && count < 10)
    {
        if (chr >= 97 && chr <= 122)
            chr -= 32;
        put(off + count++, chr, band);
    }
    while (count < 10)
        put(off + count++, TILE_BADGE_FILL, band);

    // Push the whole 12-row slice of this board
    blit(xyoff(0, row - 1), 12 * WIDTH);
}

void drawBoard(uint8_t currentPlayerCount)
{
    static uint8_t player, row, col, top, drawX, cellCol;

    playerCount = currentPlayerCount;
    fieldX = playerCount > 2 ? 0 : FIELDX_1V1;

    for (player = 0; player < playerCount; player++)
    {
        col = quadrantX[player] + fieldX;
        top = quadrantY[player];

        // Draw player border
        drawPlayerName(player, "", false);

        if (player > 1 || (playerCount == 2 && player > 0))
            drawX = col + 11;
        else
            drawX = col - 4;

        // Water with sparkle variants
        for (row = 0; row < 10; row++)
            for (cellCol = 0; cellCol < 10; cellCol++)
                screen[xyoff(col + cellCol, top + row)] = waterTile(player, cellCol, row);

        // Flat sea in the ship drawer
        for (row = 1; row < 9; row++)
            memset(screen + xyoff(drawX, top + row), TILE_SEA, 3);
    }

    blit(0, 768);
}

void drawShipInternal(uint16_t off, uint8_t size, uint8_t delta)
{
    static uint8_t idx, glyph;

    glyph = delta ? 0x17 : 0x12;
    for (idx = 0; idx < size; idx++)
    {
        cell(off, glyph);
        if (delta)
        {
            off += WIDTH;
            glyph = (idx == size - 2) ? 0x15 : 0x16;
        }
        else
        {
            off++;
            glyph = (idx == size - 2) ? 0x14 : 0x13;
        }
    }
}

void drawShip(uint8_t quadrant, uint8_t size, uint8_t pos, bool hide)
{
    static uint8_t idx, delta, cellCol, cellRow;
    static uint16_t off;

    delta = 0;
    if (pos > 99)
    {
        delta = 1; // 1=vertical, 0=horizontal
        pos -= 100;
    }

    cellCol = pos % 10;
    cellRow = pos / 10;
    off = xyoff(quadrantX[quadrant] + fieldX + cellCol, quadrantY[quadrant] + cellRow);

    if (hide)
    {
        // Restore the water pattern beneath the ship
        for (idx = 0; idx < size; idx++)
        {
            cell(off, waterTile(quadrant, cellCol, cellRow));
            if (delta)
            {
                off += WIDTH;
                cellRow++;
            }
            else
            {
                off++;
                cellCol++;
            }
        }
        return;
    }

    drawShipInternal(off, size, delta);
}

void drawLegendShip(uint8_t player, uint8_t index, uint8_t size, uint8_t status)
{
    static uint8_t idx, col, row;
    static uint16_t off;

    col = quadrantX[player] + legendShipOffset[index][0] + fieldX;
    row = quadrantY[player] + legendShipOffset[index][1];

    if (player > 1 || (player > 0 && fieldX > 0))
        col += 11;
    else
        col -= 4;

    off = xyoff(col, row);

    if (status)
    {
        drawShipInternal(off, size, 1);
    }
    else
    {
        // Red splats
        for (idx = 0; idx < size; idx++)
        {
            cell(off, TILE_HIT_LEGEND);
            off += WIDTH;
        }
    }
}

void drawGamefield(uint8_t quadrant, uint8_t *field)
{
    static uint8_t col, row;
    static uint16_t off;

    for (row = 0; row < 10; ++row)
    {
        off = xyoff(quadrantX[quadrant] + fieldX, quadrantY[quadrant] + row);
        for (col = 0; col < 10; ++col)
        {
            if (*field)
                screen[off + col] = (*field == 1) ? TILE_HIT : TILE_MISS;
            field++;
        }
        blit(off, 10);
    }
}

void drawGamefieldUpdate(uint8_t quadrant, uint8_t *gamefield, uint8_t attackPos, uint8_t anim)
{
    static uint8_t value;
    static uint16_t off;

    off = xyoff(quadrantX[quadrant] + fieldX + (attackPos % 10), quadrantY[quadrant] + (attackPos / 10));

    // Animate attack only
    if (anim > 9)
    {
        cell(off, TILE_ATTACK_ANIM + anim - 10);
        return;
    }

    value = gamefield[attackPos];
    if (value == FIELD_ATTACK)
        cell(off, anim ? TILE_HIT2 : TILE_HIT);
    else if (value == FIELD_MISS)
        cell(off, TILE_MISS);
}

void drawGamefieldCursor(uint8_t quadrant, uint8_t col, uint8_t row, uint8_t *gamefield, uint8_t blink)
{
    static uint8_t glyph;

    glyph = gamefield[row * 10 + col];
    if (blink)
        glyph = glyph * 2 + 5 + blink; // cursor glyphs 0x06-0x0B
    else if (!glyph)
        glyph = waterTile(quadrant, col, row); // restore the water pattern
    else
        glyph += TILE_SEA; // restore hit/miss

    cell(xyoff(quadrantX[quadrant] + fieldX + col, quadrantY[quadrant] + row), glyph);
}

void drawEndgameMessage(const char *message)
{
    static uint8_t len;

    len = (uint8_t)strlen(message);

    memset(screen + xyoff(0, HEIGHT - 2), TILE_BAND, WIDTH);
    memset(screen + xyoff(0, HEIGHT - 1), TILE_BLANK, WIDTH);
    memset(zx_attrs + xyoff(0, HEIGHT - 2), 0, WIDTH * 2);
    blit(xyoff(0, HEIGHT - 2), WIDTH * 2);
    drawText((WIDTH - len) / 2, HEIGHT - 1, message);
}
