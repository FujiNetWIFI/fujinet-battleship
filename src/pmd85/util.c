#ifdef __PMD85__

/**
 * @brief   Utility Functions - Tesla PMD 85
 * @license gpl v. 3, see LICENSE for details
 *
 * Time is counted in 50 Hz frames by the frame clock (src/pmd85/timer.asm),
 * started by initGraphics(): the 8253, or with PMD85_SOFT_TIMER the busy
 * waits themselves. pmd_tick() keeps the 8253 clock up to date and does
 * nothing in the soft build.
 */

#include "../misc.h"
#include "pmd85.h"

static uint16_t timerBase;
static bool seeded;

void waitvsync(void)
{
    pmd_wait_frame();
}

void resetTimer(void)
{
    pmd_tick();
    timerBase = pmd_frames;
}

uint16_t getTime(void)
{
    pmd_tick();
    return pmd_frames - timerBase;
}

uint8_t getJiffiesPerSecond(void)
{
    return 50;
}

uint8_t getRandomNumber(uint8_t maxExclusive)
{
    if (!seeded)
    {
        // Seeded at the first request, which comes only after some
        // human-paced input
        seeded = true;
        srand(pmd_frames);
    }
    return (uint8_t)(rand() % maxExclusive);
}

void housekeeping(void)
{
    pmd_tick();
}

void quit(void)
{
    resetGraphics();
    exit(0);
}

#endif /* __PMD85__ */
