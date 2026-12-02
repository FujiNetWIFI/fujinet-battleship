#ifdef __TRS80M4__

/*
  The clock is console.h's ticks(), 30 a second. waitvsync() paces frames at
  60 a second, as the shared code expects of pause(): one tick per two
  frames.
*/

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include "console.h"
#include "../misc.h"
#include "../platform-specific/graphics.h"
#include "../platform-specific/util.h"

static uint16_t lastTick, timerBase;
static uint8_t framePhase;
static bool seeded;

void waitvsync()
{
    // Send what was drawn, then wait out the rest of the tick
    flush();
    framePhase ^= 1;
    if (framePhase)
        return;
    while (ticks() == lastTick)
        ;
    lastTick = ticks();
}

void resetTimer()
{
    timerBase = ticks();
}

uint16_t getTime()
{
    // Wraps after 36 minutes, longer than any move clock
    return ticks() - timerBase;
}

uint8_t getJiffiesPerSecond()
{
    return 30;
}

uint8_t getRandomNumber(uint8_t maxExclusive)
{
    if (!seeded)
    {
        // The first request comes only after some human-paced input
        seeded = true;
        srand(ticks());
    }
    return (uint8_t)(rand() % maxExclusive);
}

void housekeeping()
{
}

// Back to LS-DOS Ready
void quit()
{
    resetGraphics();
    dosExit();
}

#endif /* __TRS80M4__ */
