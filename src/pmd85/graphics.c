#ifdef __PMD85__

/**
 * @brief   Graphics - Tesla PMD 85
 * @license gpl v. 3, see LICENSE for details
 *
 * 6x8 glyphs drawn straight into video RAM by src/pmd85/screen.asm, in the
 * centred 40x26 window (src/pmd85/vars.h). Text is codes 0x20-0x7F of
 * src/pmd85/font.txt, coloured as it is drawn; symbols are codes 0x80-0xFF of
 * src/pmd85/symbols.txt, whose rows carry their own colour bits. The layout
 * follows the MS-DOS port (src/msdos/graphics.c), a row taller: the bottom
 * boards have their name label on top too.
 *
 * Colour: every pair of symbol rows and every text colour is one of the
 * classes below, turned into attribute bits by the palette of the colour
 * mode in prefs.colorMode: Mono, RGBM or ColorACE, cycled with C in the
 * menus. ColorACE colours a pair of lines together, so its palette has an
 * attribute for even lines and one for odd lines.
 */

#include "../misc.h"
#include "pmd85.h"

#ifdef PMD85_TEST
void pmd85_test_preinit(void);
void pmd85_test(void);
#endif
#ifdef PMD85_DEMO
void pmd85_demo(void);
#endif

#define SX(x) ((x) + PMD85_X0)
#define SY(y) ((y) + PMD85_Y0)

/* Colour classes, as in symbols.txt (CLASSES in support/pmd85/mkfont.py: W R C S r G M N K h B w A m b) */
#define CLS_WHITE    0
#define CLS_RED      1
#define CLS_CYAN     2
#define CLS_SHIP     3
#define CLS_DIM_RED  4
#define CLS_INACTIVE 5
#define CLS_ACTIVE   6
#define CLS_NETWORK  7
#define CLS_CURSOR   8  // its frames 1 and 2 alike
#define CLS_FLAME    9  // hits on the boards
#define CLS_BOX      10
#define CLS_WATER    11 // the sea's pattern
#define CLS_CAP      12 // the active player's label cap
#define CLS_MISS     13 // misses on the boards
#define CLS_BOMB     14 // an attack falling
#define CLASSES      15

#define COLOR_MODES 3

/* [mode - 1][class]: attributes for even and odd lines */
static const uint8_t palettes[COLOR_MODES][CLASSES][2] = {
    //         white         red           cyan          ship
    //         dim red       inactive      active        network
    //         cursor        flame         box           water
    //         active cap    miss          bomb
    // Mono: the active player half bright, the others full; the active
    // label's cap full, in the other modes the active frame's colour
    {{0x00, 0x00}, {0x00, 0x00}, {0x40, 0x40}, {0x00, 0x00},
     {0x40, 0x40}, {0x00, 0x00}, {0x40, 0x40}, {0x40, 0x40},
     {0x00, 0x00}, {0x00, 0x00}, {0x00, 0x00}, {0x40, 0x40},
     {0x00, 0x00}, {0x00, 0x00}, {0x00, 0x00}},
    // RGBM: green, red, blue, green, red, green, red, magenta, green, red,
    // blue, blue, red, green, green
    {{0x00, 0x00}, {0x40, 0x40}, {0x80, 0x80}, {0x00, 0x00},
     {0x40, 0x40}, {0x00, 0x00}, {0x40, 0x40}, {0xC0, 0xC0},
     {0x00, 0x00}, {0x40, 0x40}, {0x80, 0x80}, {0x80, 0x80},
     {0x40, 0x40}, {0x00, 0x00}, {0x00, 0x00}},
    // ColorACE: white, red, cyan, white, red, cyan, red, magenta, yellow, red,
    // cyan, blue, red, cyan, green
    {{0x00, 0xC0}, {0x40, 0x40}, {0x00, 0x80}, {0x00, 0xC0},
     {0x40, 0x40}, {0x00, 0x80}, {0x40, 0x40}, {0xC0, 0xC0},
     {0x00, 0x40}, {0x40, 0x40}, {0x00, 0x80}, {0x80, 0x80},
     {0x40, 0x40}, {0x00, 0x80}, {0x00, 0x00}},
};

static const uint8_t (*palette)[2];

/* Symbol codes (src/pmd85/symbols.txt). Frame pieces come in pairs, the
   inactive one INACTIVE above the active one. */
#define SYM_BLANK        0x80
#define SYM_FRAME_V_R    0x81  // the right sides
#define SYM_FRAME_H      0x82
#define SYM_FRAME_TL     0x83
#define SYM_FRAME_TR     0x84
#define SYM_FRAME_BL     0x85
#define SYM_FRAME_BR     0x86
#define SYM_FRAME_TEE_R  0x87
#define SYM_FRAME_TEE_L  0x88
#define SYM_FRAME_V_L    0x8C  // the left sides
#define SYM_FRAME_H_B    0x8D  // the bottoms
#define SYM_FRAME_TEE_RB 0x8E  // the tees at the bottoms
#define SYM_FRAME_TEE_LB 0x8F
#define SYM_LABEL_L      0x89  // the right end follows
#define SYM_ACTIVE       0x8B
#define SYM_LABEL_CAP_L  0xE0  // the cap above the label: then the line, the right end
#define INACTIVE         0x10
#define SYM_SHIP_L       0xA0
#define SYM_SHIP_T       0xA3
#define SYM_SEA          0xA8
#define SYM_HIT          0xA9
#define SYM_HIT_FLICKER  0xAA
#define SYM_MISS         0xAB
#define SYM_SPLAT        0xAC
#define SYM_CURSOR_SEA   0xB0
#define SYM_CURSOR_HIT   0xB3
#define SYM_CURSOR_MISS  0xB6
#define SYM_ATTACK       0xC0
#define SYM_CLOCK        0xD0
#define SYM_CONNECTION   0xD1
#define SYM_LINE         0xD3
#define SYM_BOX_TL       0xD4
#define SYM_ENDGAME_BAR  0xD8

/* Top left of each player's field: bottom left, then clockwise */
static const uint8_t quadrant_offset[4][2] = {
    {8, 14},
    {8, 1},
    {21, 1},
    {21, 14},
};

/* Where each ship of the legend sits in its drawer */
static const uint8_t legendShipOffset[5][2] = {
    {2, 0},
    {1, 0},
    {0, 0},
    {0, 5},
    {1, 6},
};

/* The fields move right to the middle with two players or fewer */
static uint8_t fieldX;
static uint8_t playerCount;

static char line[WIDTH + 1];

/* Text colour: a class, and 0 or PMD_INVERSE */
static void textColor(uint8_t cls, uint8_t inv)
{
    pmd_set_text(palette[cls][0], palette[cls][1], inv);
}

/* Write the palette's attribute bits into every symbol row. A symbol's
   classes are a nibble per row pair, rows 0-1 lowest. */
static void applyPalette(void)
{
    static uint8_t *g, code, p;
    static const uint8_t *k;
    static const uint16_t *cls;
    static uint16_t c;

    palette = palettes[prefs.colorMode - 1];
    g = PMD_SYM_GLYPHS;
    cls = pmd_sym_classes;
    code = 0;
    do
    {
        c = *cls++;
        for (p = 0; p < 4; p++)
        {
            k = palette[c & 15];
            *g = (*g & 0x3F) | k[0];
            g++;
            *g = (*g & 0x3F) | k[1];
            g++;
            c >>= 4;
        }
    } while (++code < 0x80);
    textColor(CLS_WHITE, 0);
}

void resetScreen()
{
    // From the cell row above: the top boards' label caps are there
    pmd_fill(SX(0), SY(0) - 1, WIDTH, HEIGHT + 1, 0);
}

/* The in-game menu's colour line per mode (MENU_COLOR_TEXT, vars.h) */
const char *const pmd85ColorText[COLOR_MODES] = {
    "  C: color MONO",
    "  C: color RGBM",
    "  C: color ACE",
};

/* Cycle Mono -> RGBM -> ColorACE. The screen is redrawn after it
   (COLOR_CYCLE_REQUIRES_REDRAW, src/pmd85/vars.h). */
uint8_t cycleNextColor()
{
    if (++prefs.colorMode > COLOR_MODES)
        prefs.colorMode = 1;
    applyPalette();
    return prefs.colorMode;
}

void drawText(uint8_t x, uint8_t y, const char *s)
{
    pmd_puts(SX(x), SY(y), s);
}

/* Capitals in red (half bright in Mono, so they stand out), the rest in
   white */
void drawTextAlt(uint8_t x, uint8_t y, const char *s)
{
    static char c;
    static bool alt;

    x = SX(x);
    y = SY(y);
    alt = false;
    while ((c = *s++))
    {
        if ((c >= 'A' && c <= 'Z') != alt)
        {
            alt = !alt;
            textColor(alt ? CLS_DIM_RED : CLS_WHITE, 0);
        }
        pmd_putc(x++, y, c);
    }
    if (alt)
        textColor(CLS_WHITE, 0);
}

void drawIcon(uint8_t x, uint8_t y, uint8_t icon)
{
    pmd_putc(SX(x), SY(y), icon);
}

void drawBlank(uint8_t x, uint8_t y)
{
    pmd_fill(SX(x), SY(y), 1, 1, 0);
}

void drawSpace(uint8_t x, uint8_t y, uint8_t w)
{
    pmd_fill(SX(x), SY(y), w, 1, 0);
}

/* Fill w cells of a row with a symbol */
static void drawRun(uint8_t x, uint8_t y, uint8_t c, uint8_t w)
{
    memset(line, c, w);
    line[w] = 0;
    pmd_puts(SX(x), SY(y), line);
}

/* Fill h cells of a column with a symbol */
static void drawColumn(uint8_t x, uint8_t y, uint8_t c, uint8_t h)
{
    x = SX(x);
    y = SY(y);
    while (h--)
        pmd_putc(x, y++, c);
}

void drawClock()
{
    drawIcon(WIDTH - 1, HEIGHT - 1, SYM_CLOCK);
}

void drawConnectionIcon(bool show)
{
    if (show)
    {
        drawIcon(0, HEIGHT - 1, SYM_CONNECTION);
        drawIcon(1, HEIGHT - 1, SYM_CONNECTION + 1);
    }
    else
        drawSpace(0, HEIGHT - 1, 2);
}

/* The name label above a board: a bar of inverse text between two rounded
   ends, and a cap in the cell row above it, so the letters (glyph rows 0-6)
   don't touch the black above */
static void drawLabel(uint8_t x, uint8_t y, const char *name, bool active, uint8_t f)
{
    static uint8_t i;

    line[0] = SYM_LABEL_CAP_L + f;
    memset(line + 1, SYM_LABEL_CAP_L + 1 + f, 10);
    line[11] = SYM_LABEL_CAP_L + 2 + f;
    line[12] = 0;
    pmd_puts(SX(x), SY(y) - 1, line);

    drawIcon(x, y, SYM_LABEL_L + f);
    line[0] = ' ';
    for (i = 1; i < 10 && *name; i++)
        line[i] = *name++;
    for (; i < 10; i++)
        line[i] = ' ';
    line[10] = 0;
    textColor(active ? CLS_ACTIVE : CLS_INACTIVE, PMD_INVERSE);
    pmd_puts(SX(x + 1), SY(y), line);
    textColor(CLS_WHITE, 0);
    if (active)
        drawIcon(x + 1, y, SYM_ACTIVE);
    drawIcon(x + 11, y, SYM_LABEL_L + 1 + f);
}

void drawPlayerName(uint8_t player, const char *name, bool active)
{
    uint8_t x = quadrant_offset[player][0] - 1 + fieldX;
    uint8_t y = quadrant_offset[player][1] - 1;
    uint8_t f = active ? 0 : INACTIVE;

    // The name label on top (for the top boards its cap is in the cell row
    // above the drawing area), the frame's bottom edge below
    drawLabel(x, y, name, active, f);
    drawIcon(x, y + 11, SYM_FRAME_BL + f);
    drawRun(x + 1, y + 11, SYM_FRAME_H_B + f, 10);
    drawIcon(x + 11, y + 11, SYM_FRAME_BR + f);

    // The sides, and the legend's drawer on the outer one
    if (player > 1 || (playerCount == 2 && player > 0))
    {
        drawColumn(x, y + 1, SYM_FRAME_V_L + f, 10);
        drawIcon(x + 11, y + 1, SYM_FRAME_TEE_R + f);
        drawColumn(x + 11, y + 2, SYM_FRAME_V_R + f, 8);
        drawIcon(x + 11, y + 10, SYM_FRAME_TEE_RB + f);
        drawRun(x + 12, y + 1, SYM_FRAME_H + f, 3);
        drawRun(x + 12, y + 10, SYM_FRAME_H_B + f, 3);
        drawIcon(x + 15, y + 1, SYM_FRAME_TR + f);
        drawColumn(x + 15, y + 2, SYM_FRAME_V_R + f, 8);
        drawIcon(x + 15, y + 10, SYM_FRAME_BR + f);
    }
    else
    {
        drawColumn(x + 11, y + 1, SYM_FRAME_V_R + f, 10);
        drawIcon(x, y + 1, SYM_FRAME_TEE_L + f);
        drawColumn(x, y + 2, SYM_FRAME_V_L + f, 8);
        drawIcon(x, y + 10, SYM_FRAME_TEE_LB + f);
        drawRun(x - 3, y + 1, SYM_FRAME_H + f, 3);
        drawRun(x - 3, y + 10, SYM_FRAME_H_B + f, 3);
        drawIcon(x - 4, y + 1, SYM_FRAME_TL + f);
        drawColumn(x - 4, y + 2, SYM_FRAME_V_L + f, 8);
        drawIcon(x - 4, y + 10, SYM_FRAME_BL + f);
    }
}

void drawBoard(uint8_t currentPlayerCount)
{
    static uint8_t i, iy, x, y;

    playerCount = currentPlayerCount;
    fieldX = playerCount > 2 ? 0 : 7;

    for (i = 0; i < playerCount; i++)
    {
        drawPlayerName(i, "", false);

        // The sea
        x = quadrant_offset[i][0] + fieldX;
        y = quadrant_offset[i][1];
        for (iy = 0; iy < 10; iy++)
            drawRun(x, y + iy, SYM_SEA, 10);
    }
}

void drawLine(uint8_t x, uint8_t y, uint8_t w)
{
    drawRun(x, y, SYM_LINE, w);
}

/* A ship from its end pieces and middles, across or down */
static void drawShipInternal(uint8_t x, uint8_t y, uint8_t size, bool vertical)
{
    static uint8_t i;

    if (vertical)
    {
        drawIcon(x, y++, SYM_SHIP_T);
        for (i = 2; i < size; i++)
            drawIcon(x, y++, SYM_SHIP_T + 1);
        drawIcon(x, y, SYM_SHIP_T + 2);
    }
    else
    {
        line[0] = SYM_SHIP_L;
        memset(line + 1, SYM_SHIP_L + 1, size - 2);
        line[size - 1] = SYM_SHIP_L + 2;
        line[size] = 0;
        pmd_puts(SX(x), SY(y), line);
    }
}

void drawShip(uint8_t quadrant, uint8_t size, uint8_t pos, bool hide)
{
    uint8_t x, y;
    bool vertical = false;

    if (pos > 99)
    {
        vertical = true;
        pos -= 100;
    }
    x = pos % 10 + fieldX + quadrant_offset[quadrant][0];
    y = pos / 10 + quadrant_offset[quadrant][1];

    if (hide)
    {
        if (vertical)
            drawColumn(x, y, SYM_SEA, size);
        else
            drawRun(x, y, SYM_SEA, size);
    }
    else
        drawShipInternal(x, y, size, vertical);
}

void drawLegendShip(uint8_t player, uint8_t index, uint8_t size, uint8_t status)
{
    uint8_t x = quadrant_offset[player][0] + fieldX + legendShipOffset[index][0];
    uint8_t y = quadrant_offset[player][1] + legendShipOffset[index][1] + 1;

    if (player > 1 || (player > 0 && fieldX > 0))
        x += 11;
    else
        x -= 4;

    if (status)
        drawShipInternal(x, y, size, true);
    else
        drawColumn(x, y, SYM_SPLAT, size);
}

void drawGamefield(uint8_t quadrant, uint8_t *field)
{
    static uint8_t ix, iy, x, y;

    x = quadrant_offset[quadrant][0] + fieldX;
    y = quadrant_offset[quadrant][1];
    for (iy = 0; iy < 10; iy++)
    {
        for (ix = 0; ix < 10; ix++)
        {
            if (*field)
                drawIcon(x + ix, y + iy, *field == FIELD_ATTACK ? SYM_HIT : SYM_MISS);
            field++;
        }
    }
}

void drawGamefieldUpdate(uint8_t quadrant, uint8_t *gamefield, uint8_t attackPos, uint8_t anim)
{
    uint8_t x = quadrant_offset[quadrant][0] + fieldX + attackPos % 10;
    uint8_t y = quadrant_offset[quadrant][1] + attackPos / 10;
    uint8_t c = gamefield[attackPos];

    // The attack falling
    if (anim > 9)
    {
        drawIcon(x, y, SYM_ATTACK + anim - 10);
        return;
    }

    if (c == FIELD_ATTACK)
        drawIcon(x, y, anim ? SYM_HIT_FLICKER : SYM_HIT);
    else if (c == FIELD_MISS)
        drawIcon(x, y, SYM_MISS);
}

void drawGamefieldCursor(uint8_t quadrant, uint8_t x, uint8_t y, uint8_t *gamefield, uint8_t blink)
{
    uint8_t c;

    switch (gamefield[y * 10 + x])
    {
    case FIELD_ATTACK:
        c = SYM_CURSOR_HIT;
        break;
    case FIELD_MISS:
        c = SYM_CURSOR_MISS;
        break;
    default:
        c = SYM_CURSOR_SEA;
        break;
    }
    drawIcon(quadrant_offset[quadrant][0] + fieldX + x, quadrant_offset[quadrant][1] + y, c + blink);
}

void drawEndgameMessage(const char *message)
{
    drawRun(0, HEIGHT - 2, SYM_ENDGAME_BAR, WIDTH);
    drawSpace(0, HEIGHT - 1, WIDTH);
    drawText(WIDTH / 2 - strlen(message) / 2, HEIGHT - 1, message);
}

/* The corners only, as on the MS-DOS port */
void drawBox(uint8_t x, uint8_t y, uint8_t w, uint8_t h)
{
    drawIcon(x, y, SYM_BOX_TL);
    drawIcon(x + w + 1, y, SYM_BOX_TL + 1);
    drawIcon(x, y + h + 1, SYM_BOX_TL + 2);
    drawIcon(x + w + 1, y + h + 1, SYM_BOX_TL + 3);
}

/* Copying 16K of video RAM costs too much of the 32K: the screens redraw. */
bool saveScreenBuffer()
{
    return false;
}

void restoreScreenBuffer() {}

void initGraphics()
{
#ifdef PMD85_TEST
    pmd85_test_preinit();
#endif
    pmd_timer_init();
    if (prefs.colorMode == 0 || prefs.colorMode > COLOR_MODES)
        prefs.colorMode = 1;
    applyPalette();
    pmd_fill(0, 0, 48, 32, 0);
#ifdef PMD85_TEST
    pmd85_test(); // never returns
#endif
#ifdef PMD85_DEMO
    pmd85_demo(); // never returns
#endif
}

void resetGraphics()
{
    pmd_fill(0, 0, 48, 32, 0);
}

#endif /* __PMD85__ */
