#ifdef __TRS80M4__

/*
  Sound - the Atari port's sounds on the 4's one-bit speaker, through
  console.h's click(). Tones are square waves at one loudness, noise fades by
  pulse width, and the Atari's three voices are cut to the first. Interrupts
  are off while a sound plays: LS-DOS's 60 Hz interrupt would stretch one
  cycle in five.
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

// click()'s passes in a second: a 4 MHz guess until initSound() measures it
static uint32_t passesPerSecond = 4000000UL / 30;

static bool keySounds = true;

// The pitch of what plays next: click()'s passes between pulses, and the
// pulses in a sixtieth of a second
static uint16_t period, pulsesPerFrame;

static void pitch(uint16_t hz)
{
    period = passesPerSecond / hz;
    pulsesPerFrame = hz / 60;
}

// A square wave for frames sixtieths of a second
static void tone(uint8_t frames)
{
    if (!prefs.disableSound && frames)
        click(period / 2, period - period / 2, pulsesPerFrame * frames, CLICK_TONE);
}

static void rest(uint8_t frames)
{
    if (!prefs.disableSound)
        click(period / 2, period - period / 2, pulsesPerFrame * frames, CLICK_REST);
}

// Noise at a loudness of 1 to 8, the pulse's width in sixteenths of the period
static void hiss(uint8_t loudness, uint8_t frames)
{
    uint16_t high = (period * loudness) >> 4;

    if (prefs.disableSound)
        return;

    if (!high)
        high = 1;
    click(high, period - high, pulsesPerFrame * frames, CLICK_NOISE);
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

    intrinsic_di();
    pitch(F4);
    tone(2);
    intrinsic_ei();
}

void soundSelect()
{
    intrinsic_di();
    pitch(E4);
    tone(2);
    pitch(G4);
    tone(2);
    intrinsic_ei();
}

void soundPlaceShip()
{
    soundSelect();
}

void soundTick()
{
    intrinsic_di();
    pitch(320);
    hiss(7, 1);
    intrinsic_ei();
}

void soundInvalid()
{
    uint8_t i;

    intrinsic_di();
    for (i = 6; i; i--)
    {
        pitch(125 + i * 3);
        tone(1);
    }
    intrinsic_ei();
}

void soundJoinGame()
{
    intrinsic_di();
    note(G4, 0, 1, 0);
    note(E4, 0, 1, 0);
    note(G4, 0, 1, 0);
    intrinsic_ei();
}

void soundMyTurn()
{
    uint8_t i;

    intrinsic_di();
    pitch(G4);
    for (i = 0; i < 2; i++)
    {
        tone(5);
        rest(5);
    }
    intrinsic_ei();
}

void soundAttack()
{
    uint8_t i;

    intrinsic_di();
    pitch(316);
    for (i = 1; i < 7; i++)
        hiss(7 - i, 2);
    intrinsic_ei();
}

void soundMiss()
{
    uint8_t i;

    intrinsic_di();
    pitch(6000);
    for (i = 0; i < 8; i++)
        hiss(2 * (4 - i / 2), 2);
    intrinsic_ei();
}

void soundHit()
{
    uint8_t i;

    intrinsic_di();
    for (i = 0; i < 10; i++)
        boom(790, i, 2);
    intrinsic_ei();
}

void soundSink()
{
    uint8_t i;

    intrinsic_di();
    for (i = 0; i < 10; i++)
    {
        boom(1250, i, 1);
        boom(790, i, 1);
    }
    intrinsic_ei();
}

void soundGameDone()
{
    intrinsic_di();
    note(B3, 6, 2, 0);
    note(E4, 25, 2, 3);
    note(GS4, 6, 2, 0);
    note(E4, 25, 2, 3);
    intrinsic_ei();
}

#endif /* __TRS80M4__ */
