#ifdef __TRS80M4__

/*
  Sound - the Atari port's sounds on the 4's one-bit speaker, through
  console.h's click(). Tones are square waves at one loudness, noise fades by
  pulse width, and the Atari's three voices are cut to the first. Interrupts
  are off for each tone or burst of noise (LS-DOS's 60 Hz interrupt would
  stretch one cycle in five) and ticks() is given back what it missed. The
  cursor's click and the countdown's tick leave them on, so the keyboard is
  still scanned while the player moves.
  LS-DOS's @SOUND is not used: with SYSTEM (FAST) its shortest tone is a third
  of a second.
*/

#include <stdint.h>
#include <intrinsic.h>
#include "console.h"
#include "../misc.h"

enum
{
    B3 = 247,
    E4 = 330,
    F4 = 349,
    G4 = 392,
    GS4 = 415
};

// What a pulse of click() takes outside its two waits, in passes
enum
{
    HIGH_EXTRA = 2,
    LOW_EXTRA = 4,
    NOISE_EXTRA = 3
};

// click()'s passes in a second: a 4 MHz guess until initSound() measures it
static uint32_t passesPerSecond = 4000000UL / 26;

static bool keySounds = true;
static bool interruptsOn;

// The pitch of what plays next, and click()'s passes in one pulse of it
static uint16_t freq, period;

// Sixtieths of a second played with interrupts off, less those ticks() got
static uint8_t missed;

static void pitch(uint16_t hz)
{
    freq = hz;
    period = passesPerSecond / hz;
}

// frames sixtieths of a second of pulses, high for width sixteenths of each
static void play(uint8_t width, uint8_t frames, uint8_t kind)
{
    uint16_t high = (period * width) >> 4;
    uint16_t low = period - high;
    uint16_t pulses = (uint32_t)freq * frames / 60;
    uint8_t lowExtra = kind == CLICK_NOISE ? LOW_EXTRA + NOISE_EXTRA : LOW_EXTRA;

    if (prefs.disableSound || !pulses)
        return;

    high = high > HIGH_EXTRA ? high - HIGH_EXTRA : 1;
    low = low > lowExtra ? low - lowExtra : 1;

    if (interruptsOn || kind == CLICK_REST)
    {
        click(high, low, pulses, kind);
        return;
    }

    intrinsic_di();
    click(high, low, pulses, kind);

    // The interrupt left pending counts one sixtieth itself
    missed += frames - 1;
    addTicks(missed >> 1);
    missed &= 1;
    intrinsic_ei();
}

static void tone(uint8_t frames)
{
    play(8, frames, CLICK_TONE);
}

static void rest(uint8_t frames)
{
    play(8, frames, CLICK_REST);
}

// Noise at a loudness of 1 to 8
static void hiss(uint8_t loudness, uint8_t frames)
{
    play(loudness, frames, CLICK_NOISE);
}

// The Atari holds a note, then fades it in eight steps of fade frames. The
// speaker has one loudness for a tone: the second half of the fade is silence
static void note(uint16_t hz, uint8_t hold, uint8_t fade, uint8_t gap)
{
    pitch(hz);
    tone(hold + 4 * fade);
    rest(4 * fade + gap);
}

// One of ten steps of a rumble that falls and fades
static void boom(uint16_t hz, uint8_t step, uint8_t frames)
{
    pitch(hz - step * 8);
    if (step < 9)
        hiss(step ? 9 - step : 8, frames);
    else
        rest(frames);
}

void initSound()
{
    uint16_t start, chunks = 0;

    start = ticks();
    while (ticks() == start)
        ;
    start = ticks();

    // Half a second of 1024-pass rests
    while ((uint16_t)(ticks() - start) < 15)
    {
        click(512, 512, 1, CLICK_REST);
        chunks++;
    }

    // Twice that, and the twentieth interrupts took. Out of range: no clock
    if (chunks > 20 && chunks < 100)
        passesPerSecond = chunks * 2150UL;
}

void soundStop() {}

void disableKeySounds()
{
    keySounds = false;
}

void enableKeySounds()
{
    keySounds = true;
}

void soundCursor()
{
    if (!keySounds)
        return;

    interruptsOn = true;
    pitch(F4);
    tone(2);
    interruptsOn = false;
}

void soundSelect()
{
    pitch(E4);
    tone(2);
    pitch(G4);
    tone(2);
}

void soundPlaceShip()
{
    soundSelect();
}

void soundTick()
{
    interruptsOn = true;
    pitch(320);
    hiss(7, 1);
    interruptsOn = false;
}

void soundInvalid()
{
    uint8_t i;

    for (i = 6; i; i--)
    {
        pitch(125 + i * 3);
        tone(1);
    }
}

void soundJoinGame()
{
    note(G4, 0, 1, 0);
    note(E4, 0, 1, 0);
    note(G4, 0, 1, 0);
}

void soundMyTurn()
{
    uint8_t i;

    pitch(G4);
    for (i = 0; i < 2; i++)
    {
        tone(5);
        rest(5);
    }
}

void soundAttack()
{
    uint8_t i;

    pitch(316);
    for (i = 1; i < 7; i++)
        hiss(7 - i, 2);
}

void soundMiss()
{
    uint8_t i;

    pitch(6000);
    for (i = 0; i < 8; i++)
        hiss(2 * (4 - i / 2), 2);
}

void soundHit()
{
    uint8_t i;

    for (i = 0; i < 10; i++)
        boom(790, i, 2);
}

void soundSink()
{
    uint8_t i;

    for (i = 0; i < 10; i++)
    {
        boom(1250, i, 1);
        boom(790, i, 1);
    }
}

void soundGameDone()
{
    note(B3, 6, 2, 0);
    note(E4, 25, 2, 3);
    note(GS4, 6, 2, 0);
    note(E4, 25, 2, 3);
}

#endif /* __TRS80M4__ */
