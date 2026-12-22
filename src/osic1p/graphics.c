#ifdef BUILD_OSIC1P

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <conio.h>
#include "vid.h"
#include "../platform-specific/graphics.h"
#include "../misc.h"
#include "../gamelogic.h"

/*
  The boards, drawn with the character ROM's own glyphs: its ship ($05 the
  bow, $06 and $07 decks, $08 the stern) lies along a row; one standing in a
  column is an arrow's head and a mast ($10, $95). Water is a dot, a miss is
  a ring, a hit a star. A 630 colors the sea blue, the ships grey, hits red,
  misses cyan, and the player's name bar red while they are the one to move
  (cyan otherwise), the way the CoCo 3 draws them; without one, the mover's
  name is between arrows.

  24x24: two boards over two, the ship trays in the four columns between
  them, each board's name on the row above it. With two players or fewer the
  boards stack in the middle with the trays on their right.

  48x12: the boards in a row under their names, each with a one-column tray
  of ship sizes. A cell there is three times as tall as it is wide, so with
  two players or fewer a board cell is two columns.
*/

extern uint16_t port_ticks(void);

#define STATUS_Y (HEIGHT - 1)

// Glyphs
#define G_WATER 0x2E      // .
#define G_MISS 0x6F       // o
#define G_HIT 0x2A        // *
#define G_HIT2 0xBC       // X
#define G_BOW 0x05
#define G_DECK 0x06
#define G_DECK2 0x07
#define G_STERN 0x08
#define G_PROW 0x10       // the top of a ship in a column
#define G_MAST 0x95       // and the rest of it
#define G_CURSOR 0xDB     // a big +
#define G_CURSOR2 0x2B    // a small +
#define G_CLOCK 0xE2      // a ring
#define G_NO_LINK 0x21    // !
// Two-column cells (48x12, two players)
#define G_RING_L 0xE0     // ( ) a ring across the two
#define G_RING_R 0xE1
#define G_OVAL_L 0xE3     // a wider one
#define G_OVAL_R 0xE4
#define G_MAST_L 0x93     // the right and left edges: a mast across the two
#define G_MAST_R 0x92

// Colors
#define K_TEXT C_PLAIN
#define K_ALT C_YELLOW
#define K_SEA C_BLUE
#define K_SHIP C_WHITE
#define K_HIT C_RED
#define K_MISS C_CYAN
#define K_CURSOR C_YELLOW
#define K_ACTIVE C_RED
#define K_IDLE C_CYAN

// The attack: the shell's ring closing on the cell, then the burst
static const uint8_t attackGlyph[6] = {0xE2, G_MISS, G_WATER, G_HIT, G_HIT2, G_HIT};
static const uint8_t attackColor[6] = {K_CURSOR, K_CURSOR, K_CURSOR, K_CURSOR, K_HIT, K_HIT};

// The tray of a board's ships, for each ship: its column (0 next to the
// board, 1 beyond) and its first row (24x24, the ships stand in columns)
static const uint8_t trayCol[5] = {0, 0, 1, 1, 1};
static const uint8_t trayRow[5] = {0, 6, 0, 4, 8};

// The layout drawBoard() last set
static uint8_t playerCount, cellW;
static uint8_t boardX[4], boardY[4], trayX[4];
static int8_t trayDir[4]; // the tray's second column, from its first
static uint8_t nameX[4], nameW[4];

static void layout(uint8_t count)
{
    static uint8_t idx;

    playerCount = count;
#if OSI_LAYOUT == 48
    if (count > 2)
    {
        cellW = 1;
        for (idx = 0; idx < 4; idx++)
        {
            boardX[idx] = idx * 12;
            boardY[idx] = 1;
            trayX[idx] = boardX[idx] + 10;
            nameX[idx] = boardX[idx];
            nameW[idx] = 11;
        }
    }
    else
    {
        cellW = 2;
        for (idx = 0; idx < 2; idx++)
        {
            boardX[idx] = count == 1 ? 14 : 2 + idx * 23;
            boardY[idx] = 1;
            trayX[idx] = boardX[idx] + 20;
            nameX[idx] = boardX[idx];
            nameW[idx] = 21;
        }
    }
#else
    cellW = 1;
    for (idx = 0; idx < 4; idx++)
    {
        // 0 bottom left, then clockwise
        boardY[idx] = (idx == 0 || idx == 3) ? 12 : 1;
        if (count > 2 && idx > 1)
        {
            boardX[idx] = 14;
            trayX[idx] = 13;
            trayDir[idx] = -1;
        }
        else
        {
            boardX[idx] = count > 2 ? 0 : 6;
            trayX[idx] = boardX[idx] + 10;
            trayDir[idx] = 1;
        }
        nameX[idx] = boardX[idx];
        nameW[idx] = 10;
    }
#endif
}

// A cell of a board: one glyph, or the two of a two-column cell
static void cell2(uint8_t quadrant, uint8_t cellCol, uint8_t cellRow, uint8_t left, uint8_t right, uint8_t color)
{
    static uint8_t col;

    col = boardX[quadrant] + cellCol * cellW;
    vid_put(col, boardY[quadrant] + cellRow, left, color);
    if (cellW == 2)
        vid_put(col + 1, boardY[quadrant] + cellRow, right, color);
}

static void water(uint8_t quadrant, uint8_t cellCol, uint8_t cellRow)
{
    cell2(quadrant, cellCol, cellRow, G_WATER, ' ', K_SEA);
}

static void hitCell(uint8_t quadrant, uint8_t cellCol, uint8_t cellRow, uint8_t alt)
{
    cell2(quadrant, cellCol, cellRow, alt ? G_HIT2 : G_HIT, alt ? G_HIT2 : G_HIT, K_HIT);
}

static void missCell(uint8_t quadrant, uint8_t cellCol, uint8_t cellRow)
{
    if (cellW == 2)
        cell2(quadrant, cellCol, cellRow, G_RING_L, G_RING_R, K_MISS);
    else
        cell2(quadrant, cellCol, cellRow, G_MISS, 0, K_MISS);
}

// What the server says is in a cell, or the sea
static void fieldCell(uint8_t quadrant, uint8_t cellCol, uint8_t cellRow, uint8_t value)
{
    if (value == FIELD_ATTACK)
        hitCell(quadrant, cellCol, cellRow, 0);
    else if (value == FIELD_MISS)
        missCell(quadrant, cellCol, cellRow);
    else
        water(quadrant, cellCol, cellRow);
}

uint8_t cycleNextColor()
{
    if (prefs.colorMode)
    {
        prefs.colorMode = prefs.colorMode == 1 ? 2 : 1;
        vid_set_color(prefs.colorMode == 1);
    }
    return prefs.colorMode;
}

void initGraphics()
{
    vid_init();
    vid_direct(true);
    // prefs.colorMode: 0 no color to be had, 1 color, 2 a 630 shown in mono
    if (!vid_color_ok)
        prefs.colorMode = 0;
    else if (prefs.colorMode != 2)
        prefs.colorMode = 1;
    vid_set_color(prefs.colorMode == 1);
    layout(1);
}

void resetGraphics()
{
    vid_exit();
}

void resetScreen()
{
    static uint8_t row;

    for (row = 0; row < HEIGHT; row++)
        vid_fill(0, row, WIDTH, ' ', K_TEXT);
}

bool saveScreenBuffer()
{
    vid_save();
    return true;
}

void restoreScreenBuffer()
{
    vid_restore();
}

void drawText(uint8_t col, uint8_t row, const char *text)
{
    vid_text(col, row, text, K_TEXT);
}

// Capitals in words of capitals (a capital before a lower case letter starts
// an ordinary word) are yellow on the 630
void drawTextAlt(uint8_t col, uint8_t row, const char *text)
{
    static uint8_t chr;

    while ((chr = (uint8_t)*text++))
    {
        if (chr >= 'A' && chr <= 'Z' && !(*text >= 'a' && *text <= 'z'))
            vid_put(col, row, chr, K_ALT);
        else
            vid_put(col, row, vid_cell(chr), K_TEXT);
        col++;
    }
}

void drawIcon(uint8_t col, uint8_t row, uint8_t icon)
{
    vid_put(col, row, icon, K_TEXT);
}

void drawBlank(uint8_t col, uint8_t row)
{
    vid_put(col, row, ' ', K_TEXT);
}

void drawSpace(uint8_t col, uint8_t row, uint8_t width)
{
    vid_fill(col, row, width, ' ', K_TEXT);
}

void drawLine(uint8_t col, uint8_t row, uint8_t width)
{
    vid_fill(col, row, width, G_RULE, K_TEXT);
}

void drawBox(uint8_t col, uint8_t row, uint8_t width, uint8_t height)
{
    static uint8_t idx;

    vid_put(col, row, G_TL, K_TEXT);
    vid_fill(col + 1, row, width, G_TOP, K_TEXT);
    vid_put(col + width + 1, row, G_TR, K_TEXT);
    for (idx = 1; idx <= height; idx++)
    {
        vid_put(col, row + idx, G_LEFT, K_TEXT);
        vid_put(col + width + 1, row + idx, G_RIGHT, K_TEXT);
    }
    vid_put(col, row + height + 1, G_BL, K_TEXT);
    vid_fill(col + 1, row + height + 1, width, G_BOTTOM, K_TEXT);
    vid_put(col + width + 1, row + height + 1, G_BR, K_TEXT);
}

void drawClock()
{
    vid_put(WIDTH - 1, STATUS_Y, G_CLOCK, K_CURSOR);
}

void drawConnectionIcon(bool show)
{
    vid_put(0, STATUS_Y, show ? G_NO_LINK : ' ', show ? K_HIT : K_TEXT);
}

// The name bar over a board: red for the player to move, cyan for the rest,
// and without color the mover's name between arrows
void drawPlayerName(uint8_t player, const char *name, bool active)
{
    static uint8_t col, row, width, len, color;

    col = nameX[player];
    row = boardY[player] - 1;
    width = nameW[player];
    color = active ? K_ACTIVE : K_IDLE;
    vid_fill(col, row, width, ' ', color);
    len = (uint8_t)strlen(name);
    if (len > width - 2)
        len = width - 2;
    col += (width - len) / 2;
    if (active && !vid_color_on && len)
    {
        vid_put(col - 1, row, '>', color);
        vid_put(col + len, row, '<', color);
    }
    while (len--)
        vid_put(col++, row, vid_cell((uint8_t)*name++), color);
}

void drawBoard(uint8_t currentPlayerCount)
{
    static uint8_t idx, cellCol, cellRow;

    layout(currentPlayerCount);
    for (idx = 0; idx < playerCount; idx++)
    {
        // The names come later; while the fleet is placed there are none
        if (playerCount > 1)
            drawPlayerName(idx, "", false);
        for (cellRow = 0; cellRow < 10; cellRow++)
            for (cellCol = 0; cellCol < 10; cellCol++)
                water(idx, cellCol, cellRow);
    }
}

// The j-th of a ship's count glyphs along a row: the bow, the decks, the
// stern. One glyph a cell, the last deck is the one with its mast aft; two a
// cell, the decks alternate.
static uint8_t shipGlyph(uint8_t glyph, uint8_t count)
{
    static uint8_t deck, decks;

    if (!glyph)
        return G_BOW;
    if (glyph == count - 1)
        return G_STERN;
    deck = glyph - 1;
    decks = count - 2;
    return ((decks >= 2 && deck == decks - 1) || (cellW == 2 && (deck & 1))) ? G_DECK2 : G_DECK;
}

void drawShip(uint8_t quadrant, uint8_t size, uint8_t pos, bool hide)
{
    static uint8_t idx, cellCol, cellRow, vertical, count;

    vertical = pos > 99;
    if (vertical)
        pos -= 100;
    cellCol = pos % 10;
    cellRow = pos / 10;
    count = size * cellW;

    for (idx = 0; idx < size; idx++)
    {
        if (hide)
            water(quadrant, cellCol, cellRow);
        else if (!vertical)
            cell2(quadrant, cellCol, cellRow, shipGlyph(idx * cellW, count), shipGlyph(idx * cellW + 1, count), K_SHIP);
        else if (cellW == 2)
            cell2(quadrant, cellCol, cellRow, G_MAST_L, G_MAST_R, K_SHIP);
        else
            cell2(quadrant, cellCol, cellRow, idx ? G_MAST : G_PROW, 0, K_SHIP);
        if (vertical)
            cellRow++;
        else
            cellCol++;
    }
}

void drawLegendShip(uint8_t player, uint8_t index, uint8_t size, uint8_t status)
{
    static uint8_t idx, col, row;

#if OSI_LAYOUT == 48
    // One column: the ship's size, a star once it is sunk
    col = trayX[player];
    row = boardY[player] + index * 2;
    (void)idx;
    if (status)
        vid_put(col, row, '0' + size, K_SHIP);
    else
        vid_put(col, row, G_HIT, K_HIT);
#else
    // The ship standing in its column, stars once it is sunk
    col = trayX[player];
    if (trayCol[index])
        col += trayDir[player];
    row = boardY[player] + trayRow[index];
    for (idx = 0; idx < size; idx++)
    {
        if (status)
            vid_put(col, row + idx, idx ? G_MAST : G_PROW, K_TEXT);
        else
            vid_put(col, row + idx, G_HIT, K_HIT);
    }
#endif
}

void drawGamefield(uint8_t quadrant, uint8_t *field)
{
    static uint8_t cellCol, cellRow;

    for (cellRow = 0; cellRow < 10; cellRow++)
        for (cellCol = 0; cellCol < 10; cellCol++)
        {
            if (*field)
                fieldCell(quadrant, cellCol, cellRow, *field);
            field++;
        }
}

void drawGamefieldUpdate(uint8_t quadrant, uint8_t *gamefield, uint8_t attackPos, uint8_t anim)
{
    static uint8_t cellCol, cellRow, value;

    cellCol = attackPos % 10;
    cellRow = attackPos / 10;
    if (anim > 9)
    {
        anim -= 10;
        if (cellW == 2)
            cell2(quadrant, cellCol, cellRow, anim ? attackGlyph[anim] : G_OVAL_L, anim ? ' ' : G_OVAL_R, attackColor[anim]);
        else
            cell2(quadrant, cellCol, cellRow, attackGlyph[anim], 0, attackColor[anim]);
        return;
    }
    value = gamefield[attackPos];
    if (value == FIELD_ATTACK)
        hitCell(quadrant, cellCol, cellRow, anim);
    else if (value == FIELD_MISS)
        missCell(quadrant, cellCol, cellRow);
}

void drawGamefieldCursor(uint8_t quadrant, uint8_t col, uint8_t row, uint8_t *gamefield, uint8_t blink)
{
    if (!blink)
    {
        fieldCell(quadrant, col, row, gamefield[row * 10 + col]);
        return;
    }
    if (cellW == 2)
    {
        if (blink == 1)
            cell2(quadrant, col, row, '[', ']', K_CURSOR);
        else
            cell2(quadrant, col, row, G_OVAL_L, G_OVAL_R, K_CURSOR);
    }
    else
        cell2(quadrant, col, row, blink == 1 ? G_CURSOR : G_CURSOR2, 0, K_CURSOR);
}

// The result, on the bottom rows: 24x24 has two for it
void drawEndgameMessage(const char *message)
{
#if OSI_LAYOUT == 48
    centerTextWide(STATUS_Y, message);
#else
    centerTextWide(STATUS_Y - 1, message);
#endif
}

// The C1P has no vertical sync: frames are 1000/60 ms of the card's clock.
// Its keyboard is a matrix nothing scans but the program, so the wait for
// the frame looks the whole time: a tap is seen however short, and cc65's
// kbhit() keeps the key it finds for the next cgetc() (and repeats a held one
// as the ROM does).
void waitvsync()
{
    static uint16_t last;
    static uint8_t phase, len;

    vid_flush();
    len = phase == 2 ? 16 : 17;
    do
        kbhit();
    while ((uint16_t)(port_ticks() - last) < len);
    last = port_ticks();
    phase = phase == 2 ? 0 : phase + 1;
}

#endif /* BUILD_OSIC1P */
