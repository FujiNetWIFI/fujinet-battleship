#ifdef __PMD85__

/**
 * @brief   Sound - Tesla PMD 85
 * @license gpl v. 3, see LICENSE for details
 *
 * The beeper (src/pmd85/beep.asm): square-wave tones and noise on the
 * speaker line, blocking, as on the other platforms. The sounds follow the
 * MS-DOS port (src/msdos/sound.c), pitches in Hz and lengths in 20 ms
 * frames; misses and attacks are noise. All of them are below, to tune by
 * ear. Silent when sound is off in the menu (prefs.disableSound).
 */

#include "../misc.h"
#include "pmd85.h"

/* A delay loop is 24 cycles at ~1750 effective cycles a ms (src/pmd85/
   timer.asm): 1750000 / 48 loops a second for a half-period, less ~8 loops
   of the tone loop's own overhead. Noise steps cost ~200 cycles more. */
#define HALF_PERIOD_HZ  36458u
#define TONE_OVERHEAD   8
#define LOWEST_HZ       30          // beep.asm keeps the clock to here
#define FRAME_CYCLES    35000u      // 20 ms
#define NOISE_OVERHEAD  200

/* A tone of hz for frames, then rest frames of silence */
static void beep(uint16_t hz, uint8_t frames, uint8_t rest)
{
    if (prefs.disableSound)
        return;
    if (hz < LOWEST_HZ)
        hz = LOWEST_HZ;
    pmd_tone(HALF_PERIOD_HZ / hz - TONE_OVERHEAD, hz * frames / 25);
    if (rest)
        pmd_rest(rest * 20);
}

/* Noise loudness: how often the speaker is on (beep.asm's mask) */
#define LOUD    1                   // half the time
#define SOFT    7                   // a quarter
#define QUIET  15                   // a sixteenth: sparse clicks

/* Noise for frames, then rest frames of silence: rate 1 hisses, higher
   rumbles */
static void noise(uint8_t rate, uint8_t level, uint8_t frames, uint8_t rest)
{
    if (prefs.disableSound)
        return;
    pmd_noise(rate, level, frames * (FRAME_CYCLES / (rate * 24 + NOISE_OVERHEAD)));
    if (rest)
        pmd_rest(rest * 20);
}

void initSound() {}

void soundJoinGame()
{
    beep(430, 5, 8);
    beep(340, 5, 0);
    beep(500, 5, 0);
}

void soundMyTurn()
{
    beep(430, 4, 2);
    beep(430, 4, 2);
}

void soundGameDone()
{
    beep(311, 10, 0);
    beep(330, 20, 0);
    beep(392, 10, 0);
    beep(415, 20, 0);
}

void soundCursor()
{
    beep(300, 1, 0);
}

void soundPlaceShip()
{
    beep(300, 3, 1);
    beep(350, 3, 0);
}

void soundTick()
{
    beep(100, 1, 0);
}

void soundSelect()
{
    beep(350, 2, 1);
    beep(250, 2, 0);
    beep(150, 2, 0);
}

void soundInvalid()
{
    beep(150, 2, 2);
    beep(150, 2, 0);
}

/* A shot: a rumble slowing down */
void soundAttack()
{
    uint8_t rate;

    for (rate = 8; rate <= 40; rate += 8)
        noise(rate, LOUD, 2, 0);
}

/* A splash: a hiss, then a fizz, quiet */
void soundMiss()
{
    noise(2, QUIET, 3, 0);
    noise(6, QUIET, 4, 0);
}

/* A burst, then a falling tone */
void soundHit()
{
    uint8_t hz;

    noise(4, LOUD, 2, 0);
    for (hz = 80; hz >= 40; hz -= 10)
        beep(hz, 2, 0);
}

/* A longer fall */
void soundSink()
{
    uint8_t hz;

    for (hz = 120; hz >= 60; hz -= 10)
        beep(hz, 2, 0);
}

/* Sounds block, and there is no key click */
void soundStop() {}
void disableKeySounds() {}
void enableKeySounds() {}

#endif /* __PMD85__ */
