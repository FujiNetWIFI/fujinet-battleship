/*
  Input handling - ZX Spectrum

  The eight half-rows of five keys, scanned straight from the ULA (fujinet-
  config's src/zxspectrum/kbd.c and the Hold'em client do the same). CAPS
  SHIFT gives the Spectrum's own codes for the arrows, DELETE, EDIT and BREAK
  (src/zxspectrum/vars.h); SYMBOL SHIFT the symbols printed in red. A key
  with a shift down, and ENTER, is taken at once; any other once it has read
  the same across a frame (CAPS SHIFT and 0 may reach the scan a moment
  apart, and the 0 alone must not be typed, nor SPACE fire for BREAK); then the
  arrows and DELETE repeat while held, as a keyboard with its own repeat does
  on the other clients, and other keys wait to be let go. waitvsync() scans
  every frame, so a tap isn't missed while the program is busy.

  A Kempston joystick (the FujiNet card has one) is read if it answers; it is
  looked at every frame too, so a tap while the game pauses isn't lost.
*/

#include "../misc.h"

// src/zxspectrum/screen.asm: IN from a 16-bit port
extern uint8_t __FASTCALL__ zx_port(uint16_t port);

#define KEMPSTON_PORT 0x001F
#define SAMPLES 2000

// The low byte of the ROM's frame counter (its IM 1 interrupt counts it)
#define FRAMES_LOW (*(volatile uint8_t *)0x5C78)

// Frames before a held arrow repeats, and between repeats
#define REPEAT_DELAY 20
#define REPEAT_EVERY 4

// Half-row by half-row (FEFE first), bit 0 up: unshifted, CAPS SHIFT and
// SYMBOL SHIFT. 0 is a shift key itself, or nothing.
static const char plain[41] =
    "\0zxcv" "asdfg" "qwert" "12345" "09876" "poiuy" "\rlkjh" " \0mnb";
static const char capital[41] =
    "\0ZXCV" "ASDFG" "QWERT" "\x07\0\0\0\x08" "\x0C\0\x09\x0B\x0A" "POIUY" "\rLKJH" "\x1B\0MNB";
static const char symbol[41] =
    "\0:`?/" "~|\\{}" "<>><>" "!@#$%" "_)('&" "\";`][" "\r=+-^" " \0.,*";

static uint8_t joyState; // 0 not looked yet, 1 none, 2 a Kempston
static bool shiftDown;   // CAPS SHIFT or SYMBOL SHIFT, at the last scan

static uint8_t halfRow(uint8_t row)
{
    return zx_port(((uint16_t)(uint8_t)~(1 << row) << 8) | 0xFE);
}

// The key down now, if any; the last one found when several are
static uint8_t scanKeys(void)
{
    static uint8_t key, row, bits, col, idx;
    static bool capsDown, symDown;

    key = 0;
    capsDown = !(halfRow(0) & 0x01);
    symDown = !(halfRow(7) & 0x02);
    shiftDown = capsDown || symDown;
    for (row = 0, idx = 0; row < 8; row++)
    {
        bits = halfRow(row);
        for (col = 0; col < 5; col++, idx++, bits >>= 1)
            if (!(bits & 1) && plain[idx])
                key = (uint8_t)(symDown ? symbol[idx] : capsDown ? capital[idx] : plain[idx]);
    }
    return key;
}

static bool repeats(uint8_t key)
{
    return (key >= KEY_LEFT_ARROW && key <= KEY_BACKSPACE) ||
           (key >= '5' && key <= '8');
}

static uint8_t candidate, since, lastKey, pendingKey, heldFrom, wait;
static uint8_t joySeen; // the Kempston's bits seen since the game last read it

static uint8_t readKempston(void)
{
    static uint8_t value;

    value = zx_port(KEMPSTON_PORT);
    return value & 0xE0 ? 0 : value & 0x1F;
}

// Every frame (waitvsync()), and whenever a key is asked for
void zxPollKeys(void)
{
    static uint8_t key;

    // A tap of the stick while the game pauses counts when it next looks
    if (joyState == 2)
        joySeen |= readKempston();

    key = scanKeys();
    if (key != candidate)
    {
        candidate = key;
        since = FRAMES_LOW;
        if (!key)
        {
            lastKey = 0;
            return;
        }
        // A key with a shift already down, or ENTER, is whole now; a bare
        // one may yet turn out to be half of CAPS SHIFT 0 or CAPS SHIFT SPACE
        if (!shiftDown && key != KEY_RETURN)
            return;
    }
    else if (!key || FRAMES_LOW == since)
        return;
    if (key != lastKey)
    {
        lastKey = key;
        pendingKey = key;
        heldFrom = FRAMES_LOW;
        wait = REPEAT_DELAY;
        return;
    }
    if (repeats(key) && (uint8_t)(FRAMES_LOW - heldFrom) >= wait)
    {
        pendingKey = key;
        heldFrom = FRAMES_LOW;
        wait = REPEAT_EVERY;
    }
}

uint8_t kbhit(void)
{
    zxPollKeys();
    return pendingKey != 0;
}

unsigned char cgetc(void)
{
    static uint8_t key;

    while (!kbhit())
        ;
    key = pendingKey;
    pendingKey = 0;
    return key;
}

// A Kempston answers with 000FUDLR; with none, the bus floats (FFh in the
// border, screen bytes otherwise), so a frame's worth of reads tells
static void findJoystick(void)
{
    static uint16_t count;

    joyState = 2;
    for (count = 0; count < SAMPLES; count++)
    {
        if (zx_port(KEMPSTON_PORT) & 0xE0)
        {
            joyState = 1;
            break;
        }
    }
}

// The stick now, and anything it did since the last look (zxPollKeys())
uint8_t readJoystick(void)
{
    static uint8_t value;

    if (!joyState)
        findJoystick();
    if (joyState != 2)
        return 0;
    value = readKempston() | joySeen;
    joySeen = 0;
    return value;
}
