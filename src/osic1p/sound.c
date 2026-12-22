#ifdef BUILD_OSIC1P

#include <stdint.h>
#include <stdlib.h>
#include <conio.h>
#include "vid.h"
#include "../platform-specific/sound.h"
#include "../platform-specific/graphics.h"
#include "../misc.h"

// The only sound is the 630 board's tone generator: a divisor at $F7C0 and
// its enable bit in $F7E0, a square wave of 49152 Hz over the divisor. With no
// 630 there is none, and the calls return at once. The pitches are the Atari
// port's (POKEY's AUDF n is 63921 / (2 (n + 1)) Hz, so a divisor of about
// 1.54 (n + 1)); one voice and no volume, so a chord is its root and a fade
// is a shorter note, and the bangs are the divisor jumping about.
#define TONE_DIVISOR (*(volatile uint8_t *)0xF7C0)
#define TONE_CONTROL (*(volatile uint8_t *)0xF7E0)
#define TONE_ON 0x02

extern uint16_t port_ticks(void);

#define P_CURSOR 141 // AUDF 91
#define P_LOW 149    // 96
#define P_HIGH 126   // 81
#define P_DONE1 198  // 128
#define P_DONE2 149  // 96
#define P_DONE3 118  // 76
#define P_TICK 250   // 200 (as low as the 630 goes)
#define P_BAD 255

static bool quiet(void)
{
    return !vid_board || prefs.disableSound;
}

static void tone(uint8_t divisor, uint8_t frames)
{
    if (quiet())
        return;
    TONE_DIVISOR = divisor;
    TONE_CONTROL = TONE_ON;
    pause(frames);
    TONE_CONTROL = 0;
}

static void rest(uint8_t frames)
{
    if (!quiet())
        pause(frames);
}

// A bang: for so many frames the divisor jumps every millisecond, from low
// up to 63 above it (the higher low, the deeper)
static void rumble(uint8_t low, uint8_t frames)
{
    static uint16_t start, last;

    if (quiet())
        return;
    TONE_CONTROL = TONE_ON;
    while (frames--)
    {
        start = last = port_ticks();
        while ((uint16_t)(last - start) < 17)
        {
            if (port_ticks() != last)
            {
                last = port_ticks();
                TONE_DIVISOR = low - (uint8_t)(rand() & 63);
            }
        }
        kbhit();
    }
    TONE_CONTROL = 0;
}

void initSound()
{
    if (vid_board)
        TONE_CONTROL = 0;
}

void soundStop()
{
    if (vid_board)
        TONE_CONTROL = 0;
}

void disableKeySounds()
{
}

void enableKeySounds()
{
}

void soundJoinGame()
{
    tone(P_HIGH, 6);
    tone(P_LOW, 6);
    tone(P_HIGH, 10);
}

void soundMyTurn()
{
    tone(P_HIGH, 6);
    rest(2);
    tone(P_HIGH, 6);
}

void soundGameDone()
{
    tone(P_DONE1, 10);
    tone(P_DONE2, 28);
    rest(3);
    tone(P_DONE3, 10);
    tone(P_DONE2, 28);
}

void soundCursor()
{
    tone(P_CURSOR, 1);
}

void soundSelect()
{
    tone(P_LOW, 2);
    tone(P_HIGH, 2);
}

void soundPlaceShip()
{
    tone(P_LOW, 2);
    tone(P_HIGH, 2);
}

void soundTick()
{
    tone(P_TICK, 1);
}

void soundInvalid()
{
    tone(P_BAD, 6);
}

// The shell going up: a falling whistle
void soundAttack()
{
    static uint8_t step;

    for (step = 0; step < 7; step++)
        tone(60 + step * 12, 2);
}

void soundMiss()
{
    rumble(120, 10);
}

void soundHit()
{
    rumble(255, 18);
}

void soundSink()
{
    static uint8_t step;

    for (step = 0; step < 6; step++)
    {
        rumble(255, 2);
        tone(P_DONE1 + step * 8, 2);
    }
}

#endif /* BUILD_OSIC1P */
