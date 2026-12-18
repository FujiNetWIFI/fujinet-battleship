/*
  Platform specific sound functions - ZX Spectrum

  The Adam's cues (src/adam/sound.c, themselves the Atari's), which keep the
  POKEY's (voice, frequency, distortion, volume) interface:
    - an AY-3-8912 (the 128K, +2, +2A, +3; found by reading a register
      back) plays them as the POKEY would: tone period (f + 1) * 3.468 at
      the 128's 1.7734 MHz (63921 / (2 * (f + 1)) Hz, as the POKEY's),
      volume through a table to the AY's steps; any distortion but 10 is
      the AY's noise on that voice, its period from the frequency
    - a 48K has the beeper only: while a sound is on, waitvsync() (and so
      pause()) plays its loudest voice until the next frame's interrupt,
      a square wave or, for noise, a random level, with interrupts left
      on so the frame counter keeps time (src/zxspectrum/beeper.asm)
*/

#include "../misc.h"
#include <arch/z80.h>

// src/zxspectrum/beeper.asm: sound until the frame counter moves on
extern void zx_beep_frame(void);
extern uint16_t zx_beep_delay;
extern uint8_t zx_beep_noise;
#define BEEP_FIXED 76 // T-states a half period besides the delay steps

#define AY_SELECT 0xFFFD
#define AY_WRITE 0xBFFD

static uint8_t ayFound;          // an AY answered
static uint8_t mixerIo;     // the mixer's I/O port bits (6, 7), as found
static uint8_t toneOff, noiseOff;

// round(15 + 20 * log10(v / 15) / 3): the AY's steps are about 3 dB
static const uint8_t ayLevel[16] = {0, 7, 9, 10, 11, 12, 12, 13, 13, 14, 14, 14, 15, 15, 15, 15};

// The beeper's voices: what sound() set last
static uint8_t beepFreq[3], beepNoise[3], beepVol[3];

static void ayw(uint8_t reg, uint8_t value)
{
    z80_outp(AY_SELECT, reg);
    z80_outp(AY_WRITE, value);
}

static uint8_t ayr(uint8_t reg)
{
    z80_outp(AY_SELECT, reg);
    return z80_inp(AY_SELECT);
}

void soundStop()
{
    static uint8_t voice;

    for (voice = 0; voice < 3; voice++)
        beepVol[voice] = 0;
    if (ayFound)
    {
        ayw(8, 0);
        ayw(9, 0);
        ayw(10, 0);
        toneOff = noiseOff = 7;
        ayw(7, mixerIo | 0x3F);
    }
}

static void sound(uint8_t voice, uint8_t frequency, uint8_t distortion, uint8_t volume)
{
    static uint16_t period;
    static uint8_t bit;

    if (prefs.disableSound)
        return;

    if (!ayFound)
    {
        beepFreq[voice] = frequency;
        beepNoise[voice] = distortion != 10;
        beepVol[voice] = volume & 15;
        return;
    }

    bit = 1 << voice;
    if (distortion == 10)
    {
        period = ((uint16_t)frequency + 1) * 111 >> 5;
        ayw(voice * 2, (uint8_t)period);
        ayw(voice * 2 + 1, (uint8_t)(period >> 8));
        toneOff &= ~bit;
        noiseOff |= bit;
    }
    else
    {
        ayw(6, (frequency >> 3) | 1);
        toneOff |= bit;
        noiseOff &= ~bit;
    }
    ayw(7, mixerIo | (noiseOff << 3) | toneOff);
    ayw(8 + voice, ayLevel[volume & 15]);
}

// Every frame from waitvsync(): on the beeper, the loudest voice (the first
// of equals) until the next interrupt; quiet voices (volume 0-1) not at all.
// True if it played, and so has waited for the frame itself.
uint8_t zxSoundFrame(void)
{
    static uint8_t voice, best;
    static uint16_t half;

    if (ayFound)
        return 0;
    best = 0;
    for (voice = 1; voice < 3; voice++)
        if (beepVol[voice] > beepVol[best])
            best = voice;
    if (beepVol[best] < 2)
        return 0;
    // Half a period in T-states at 3.5 MHz: 1750000 / Hz = 54.76 * (f + 1);
    // the loop spends 26 a delay step and BEEP_FIXED besides (beeper.asm)
    half = ((uint16_t)beepFreq[best] + 1) * 219 >> 2;
    zx_beep_delay = half > BEEP_FIXED + 26 ? (half - BEEP_FIXED) / 26 : 1;
    zx_beep_noise = beepNoise[best];
    zx_beep_frame();
    return 1;
}

// A chord that fades: the root at volume 8, the others under it; it holds
// for HOLD frames, falls a step every FADE frames, then REST frames of quiet
static void note(uint8_t root, uint8_t second, uint8_t third, uint8_t hold, uint8_t fade, uint8_t rest)
{
    static uint8_t level;

    if (prefs.disableSound)
        return;

    sound(0, root, 10, 8);
    if (second)
        sound(1, second, 10, 6);
    if (third)
        sound(2, third, 10, 4);

    pause(hold);

    for (level = 7; level < 255; level--)
    {
        sound(0, root, 10, level);
        if (second && level > 1)
            sound(1, second, 10, level - 2);
        if (third && level > 3)
            sound(2, third, 10, level - 4);
        pause(fade);
    }
    soundStop();
    pause(rest);
}

void initSound()
{
    // An AY keeps the last register chosen and gives it back on FFFDh; a 48K
    // floats the bus there
    z80_outp(AY_SELECT, 0);
    z80_outp(AY_WRITE, 0x55);
    if (z80_inp(AY_SELECT) == 0x55)
    {
        z80_outp(AY_WRITE, 0xAA);
        if (z80_inp(AY_SELECT) == 0xAA)
            ayFound = 1;
    }
    if (ayFound)
    {
        mixerIo = ayr(7) & 0xC0;
        ayw(0, 0);
    }
    soundStop();
}

void soundJoinGame()
{
    static uint8_t round;
    for (round = 0; round < 2; round++)
    {
        note(81, 0, 0, 0, 1, 0);
        if (round == 0)
            note(96, 0, 0, 0, 1, 0);
    }
}

void soundMyTurn()
{
    static uint8_t step, round;
    for (round = 0; round < 2; round++)
    {
        sound(0, 81, 10, 5);
        pause(2);
        for (step = 6; step < 255; step--)
        {
            sound(0, 81, 10, step);
            waitvsync();
        }
        waitvsync();
    }
    soundStop();
}

void soundGameDone()
{
    note(128, 204, 64, 6, 2, 0);
    note(96, 153, 193, 25, 2, 3);
    note(76, 128, 153, 6, 2, 0);
    note(96, 153, 193, 25, 2, 3);
}

void soundCursor()
{
    sound(0, 91, 10, 7);
    pause(1);
    sound(0, 91, 10, 3);
    pause(1);
    soundStop();
}

void soundPlaceShip()
{
    sound(0, 96, 10, 5);
    pause(2);
    sound(0, 81, 10, 4);
    pause(2);
    soundStop();
}

void soundTick()
{
    sound(0, 200, 8, 7);
    waitvsync();
    soundStop();
}

void soundSelect()
{
    sound(0, 96, 10, 5);
    pause(2);
    sound(0, 81, 10, 4);
    pause(2);
    soundStop();
}

void soundMiss()
{
    static uint8_t step;
    for (step = 0; step < 10; step++)
    {
        sound(0, 0, 8, 4 - step / 2);
        pause(2);
    }
    soundStop();
}

void soundInvalid()
{
    static uint8_t step;
    for (step = 6; step < 255; step--)
    {
        sound(0, 255 - step * 5, 10, step);
        waitvsync();
    }
    soundStop();
}

void soundAttack()
{
    static uint8_t step;
    for (step = 1; step < 8; step++)
    {
        sound(0, 200 + step, 2, 7 - step);
        pause(2);
    }
    soundStop();
}

void soundHit()
{
    static uint8_t step;
    for (step = 0; step < 10; step++)
    {
        sound(0, 80 + step, 0, 9 - step);
        pause(2);
    }
    soundStop();
}

void soundSink()
{
    static uint8_t step;
    for (step = 0; step < 10; step++)
    {
        sound(0, 50 + step, 0, 9 - step);
        pause(1);
        sound(0, 80 + step, 0, 9 - step);
        pause(1);
    }
    soundStop();
}

void disableKeySounds()
{
}

void enableKeySounds()
{
}
