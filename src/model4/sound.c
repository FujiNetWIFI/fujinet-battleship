#ifdef __TRS80M4__

/*
  Sound - the 4's speaker through LS-DOS @SOUND: one tone a call, pitch 0
  (highest) to 7 and length 0-31. Interrupts are off while it plays, so the
  sounds are kept short; the clock (console.h's ticks()) stops meanwhile, and
  so does LS-DOS's keyboard scan: a key pressed and let go during a tone is
  lost. The sounds made while the player is moving the cursor -- its click
  and the countdown's tick -- are click() instead, a few milliseconds on the
  speaker with interrupts on.
*/

#include <stdint.h>
#include "console.h"
#include "../misc.h"

#define TONE(pitch, len) (((len) << 3) | (pitch))

static bool keySounds = true;

static void play(uint8_t code)
{
    if (!prefs.disableSound)
        beep(code);
}

void initSound() {}
void soundStop() {}

void disableKeySounds()
{
    keySounds = false;
}

void enableKeySounds()
{
    keySounds = true;
}

// click(): cycles << 8 | half a cycle in 13-T-state passes (80 is ~1.9 kHz)
static void tick(uint16_t cyclesAndDelay)
{
    if (!prefs.disableSound)
        click(cyclesAndDelay);
}

void soundCursor()
{
    if (keySounds)
        tick(12 << 8 | 80);
}

void soundSelect()
{
    play(TONE(2, 1));
}

void soundTick()
{
    tick(10 << 8 | 50);
}

void soundInvalid()
{
    play(TONE(7, 2));
}

void soundPlaceShip()
{
    play(TONE(4, 1));
    play(TONE(2, 1));
}

void soundJoinGame()
{
    play(TONE(4, 2));
    play(TONE(2, 2));
    play(TONE(0, 3));
}

void soundMyTurn()
{
    play(TONE(3, 2));
    play(TONE(1, 3));
}

void soundAttack()
{
    play(TONE(1, 1));
    play(TONE(3, 1));
    play(TONE(5, 1));
}

void soundMiss()
{
    play(TONE(6, 3));
}

void soundHit()
{
    play(TONE(7, 1));
    play(TONE(5, 1));
    play(TONE(7, 2));
}

void soundSink()
{
    play(TONE(4, 2));
    play(TONE(5, 2));
    play(TONE(6, 2));
    play(TONE(7, 4));
}

void soundGameDone()
{
    play(TONE(0, 2));
    play(TONE(2, 2));
    play(TONE(4, 2));
    play(TONE(1, 5));
}

#endif /* __TRS80M4__ */
