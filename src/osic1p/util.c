#ifdef BUILD_OSIC1P

#include <stdint.h>
#include <stdlib.h>
#include <fujinet-fuji.h>
#include "../platform-specific/graphics.h"
#include "../platform-specific/util.h"

extern uint16_t port_ticks(void);

// The card's clock counts milliseconds and wraps at 65.5 s; the game's timer
// counts 60ths of a second since the last resetTimer(), up to the 250 s a
// player alone with the bots has to move, so the milliseconds add up here
// (the move loop asks every few frames)
static uint16_t lastTicks;
static unsigned long elapsedMs;
static bool seeded;

void resetTimer()
{
    lastTicks = port_ticks();
    elapsedMs = 0;
}

uint16_t getTime()
{
    static uint16_t now;

    now = port_ticks();
    elapsedMs += (uint16_t)(now - lastTicks);
    lastTicks = now;
    return (uint16_t)(elapsedMs * 3 / 50);
}

// There is no lobby on the C1P: the card puts CONFIG back as drive A and the
// ROM starts over, to its D/C/W/M prompt, where D boots it
void quit()
{
    resetGraphics();
    fuji_set_boot_mode(FUJI_BOOT_MODE_CONFIG);
    __asm__("jmp $FF00");
}

void housekeeping()
{
}

uint8_t getJiffiesPerSecond()
{
    return 60;
}

// Seeded from the card's clock the first time: when the first ship is placed
uint8_t getRandomNumber(uint8_t maxExclusive)
{
    if (!seeded)
    {
        seeded = true;
        srand(port_ticks());
    }
    return (uint8_t)(rand() % maxExclusive);
}

#endif /* BUILD_OSIC1P */
