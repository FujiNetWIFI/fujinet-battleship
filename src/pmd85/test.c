#if defined(__PMD85__) && defined(PMD85_TEST)

/**
 * @brief   Drawing and timer test screen - Tesla PMD 85
 * @license gpl v. 3, see LICENSE for details
 *
 * Built with `make pmd85 PMD85_TEST=1`: initGraphics() runs this instead of
 * returning to the game. It times the drawing core, then checks the frame
 * clock (src/pmd85/timer.asm) in phases: against a calibrated busy wait, and
 * with ticks between keyboard port accesses and drawing. In the test build
 * pmd_tick() counts "anomalies", reads that step further than
 * pmd_tick_limit since the last one, and logs the first 8 as raw
 * last>now MSB pairs. Then it runs a clock and shows key codes until reset.
 *
 * Probes read counter 1 eight times, 22 cycles apart: in MSB-only mode the
 * values are equal (or step by 1 once); if the chip returns the LSB they
 * step by ~22. Taken before pmd_timer_init(), after it, and once a second.
 * R re-runs pmd_timer_init().
 *
 * With PMD85_SOFT_TIMER there is no 8253 to measure with: the screen only
 * runs a clock on pmd_wait_frame(), to check its calibration by stopwatch.
 */

#include "../misc.h"
#include "pmd85.h"

#define WX(x) ((x) + PMD85_X0)
#define WY(y) ((y) + PMD85_Y0)

char *pmd85_itoa(int num, char *s, int radix); /* src/pmd85/itoa.c */

static char buf[12];

static void at(uint8_t x, uint8_t y, const char *s)
{
    pmd_puts(WX(x), WY(y), s);
}

/* n right-aligned in w characters (w < sizeof(buf)) */
static const char *num(uint16_t n, uint8_t w, uint8_t radix, char pad)
{
    static char t[8];
    static uint8_t len, i;

    pmd85_itoa(n, t, radix);
    len = strlen(t);
    for (i = 0; i + len < w; i++)
        buf[i] = pad;
    strcpy(buf + i, t);
    return buf;
}

/* Checkerboard around the window, so its edges show, and the title */
static void header(void)
{
    pmd_fill(0, 0, 48, PMD85_Y0, 0x2A15);
    pmd_fill(0, WY(HEIGHT), 48, 32 - WY(HEIGHT), 0x2A15);
    pmd_fill(0, WY(0), PMD85_X0, HEIGHT, 0x2A15);
    pmd_fill(WX(WIDTH), WY(0), 48 - WX(WIDTH), HEIGHT, 0x2A15);

    pmd_set_text(PMD_FULL, PMD_FULL, PMD_INVERSE);
    at(0, 0, " PMD 85 TIMER TEST - FUJI BATTLESHIP    ");
    pmd_set_text(PMD_FULL, PMD_FULL, 0);
}

#ifdef PMD85_SOFT_TIMER

void pmd85_test_preinit(void)
{
}

/* n (0-99) as two digits, with the game's itoa */
static const char *two(uint8_t n)
{
    buf[0] = '0';
    itoa(n, buf + (n < 10), 10);
    return buf;
}

void pmd85_test(void)
{
    static uint8_t f, sec, min;

    header();
    at(0, 2, "SOFT TIMER: BUSY WAITS, NO 8253");
    at(0, 4, "TIME");
    at(0, 7, "START STOPWATCH WHEN TIME SHOWS 00:01");
    at(0, 8, "THEN COMPARE AFTER A FEW MINUTES");

    // 50 waits a second; drawing the time once a second is lost time
    sec = min = 0;
    for (;;)
    {
        for (f = 0; f < 50; f++)
            pmd_wait_frame();
        if (++sec == 60)
        {
            sec = 0;
            if (++min == 100)
                min = 0;
        }
        at(8, 4, two(min));
        at(10, 4, ":");
        at(11, 4, two(sec));
    }
}

#else /* the 8253 */

extern uint8_t pmd_tick_limit;
extern uint16_t pmd_tick_anom;
extern uint8_t pmd_tick_logn;
extern uint8_t pmd_tick_log[16];

/* frames from the last mark, after a tick */
static uint16_t mark;

static void start(void)
{
    pmd_tick();
    mark = pmd_frames;
}

static uint16_t elapsed(void)
{
    pmd_tick();
    return pmd_frames - mark;
}

/* One 50 Hz frame of busy waiting, calibrated with video slowdown on
 * hardware and in the emulator (1458 x 24 cycles, within 1%). */
static void oneJiffy(void)
{
    __asm
        ld   bc, 1458
    test_jiffy_loop:
        dec  bc
        ld   a, b
        or   c
        jp   nz, test_jiffy_loop
    __endasm;
}

static void outF4(void)
{
    __asm
        xor  a
        out  (0xF4), a
    __endasm;
}

static void inF5(void)
{
    __asm
        in   a, (0xF5)
    __endasm;
}

/* Eight back-to-back reads of counter 1 (in 10 + ld 7 + inc 5 cycles) */
uint8_t pmd_probe[8];
static uint8_t probePre[8], probeInit[8];

static void probeT1(void)
{
    __asm
        ld   hl, _pmd_probe
        in   a, (0x5D)
        ld   (hl), a
        inc  hl
        in   a, (0x5D)
        ld   (hl), a
        inc  hl
        in   a, (0x5D)
        ld   (hl), a
        inc  hl
        in   a, (0x5D)
        ld   (hl), a
        inc  hl
        in   a, (0x5D)
        ld   (hl), a
        inc  hl
        in   a, (0x5D)
        ld   (hl), a
        inc  hl
        in   a, (0x5D)
        ld   (hl), a
        inc  hl
        in   a, (0x5D)
        ld   (hl), a
    __endasm;
}

/* Called by initGraphics() just before pmd_timer_init() */
void pmd85_test_preinit(void)
{
    probeT1();
    memcpy(probePre, pmd_probe, 8);
}

static void showProbe(uint8_t y, const char *label, const uint8_t *p)
{
    static uint8_t i;

    at(0, y, label);
    for (i = 0; i < 8; i++)
        at(11 + i * 3, y, num(p[i], 2, 16, '0'));
    at(36, y, num((uint8_t)(p[0] - p[7]), 3, 10, ' '));
}

enum { P_JIFFY, P_TICK, P_KBHIT, P_OUTF4, P_INF5, P_PUTS };

/* Run phase p for n rounds of (action, tick) and print frames counted and
 * anomalies on row y. limit: steps between ticks above which a read counts
 * as an anomaly. */
static void phase(uint8_t y, const char *label, uint8_t p, uint16_t n, uint8_t limit)
{
    static uint16_t i, f;

    at(0, y, label);
    pmd_tick_anom = 0;
    pmd_tick_limit = 0;
    start();
    pmd_tick_limit = limit;
    for (i = 0; i < n; i++)
    {
        switch (p)
        {
        case P_JIFFY:
            oneJiffy();
            break;
        case P_KBHIT:
            kbhit();
            break;
        case P_OUTF4:
            outF4();
            break;
        case P_INF5:
            inF5();
            break;
        case P_PUTS:
            pmd_puts(WX(36), WY(y), "ABCD");
            break;
        }
        pmd_tick();
    }
    pmd_tick_limit = 0;
    f = elapsed();
    at(18, y, num(f, 5, 10, ' '));
    at(25, y, num(pmd_tick_anom, 5, 10, ' '));
}

void pmd85_test(void)
{
    static uint8_t i, y, k, sec, min;
    static uint16_t tText, tFill, tInvert, lastSec, bad;
    static const char line[] = "THE QUICK BROWN FOX JUMPS OVER 012345678"; // 40

    probeT1();
    memcpy(probeInit, pmd_probe, 8);

    // Benchmarks over the whole 40x26 window: 1000 cells each. Row by row,
    // ticking in between (pmd_puts doesn't tick; a row is ~12 ms).
    start();
    for (y = 0; y < HEIGHT; y++)
    {
        pmd_puts(WX(0), WY(y), line);
        pmd_tick();
    }
    tText = elapsed() * 20;

    start();
    pmd_invert(WX(0), WY(0), WIDTH, HEIGHT);
    tInvert = elapsed() * 20;

    start();
    pmd_fill(WX(0), WY(0), WIDTH, HEIGHT, 0);
    tFill = elapsed() * 20;

    header();

    at(0, 2, "MS/1000: TEXT");
    at(13, 2, num(tText, 5, 10, ' '));
    at(19, 2, "INV");
    at(22, 2, num(tInvert, 4, 10, ' '));
    at(27, 2, "FILL");
    at(31, 2, num(tFill, 4, 10, ' '));

    at(0, 4, "PHASE");
    at(18, 4, "FRAMES");
    at(25, 4, " ANOM");

    // 250 x 20 ms: 250 frames if the clock is right; 20 ms is 160 steps,
    // so a read stepping more than 200 is an anomaly.
    phase(5, "JIFFY X250  =250", P_JIFFY, 250, 200);
    // The rest tick far more often than once a step: any read more than
    // 32 steps (4 ms) on is an anomaly.
    phase(6, "TICK X20000", P_TICK, 20000, 32);
    phase(7, "KBHIT X3000", P_KBHIT, 3000, 32);
    phase(8, "OUT F4 X10000", P_OUTF4, 10000, 32);
    phase(9, "IN F5 X10000", P_INF5, 10000, 32);
    phase(10, "PUTS X2000", P_PUTS, 2000, 32);

    at(0, 12, "FIRST ANOMALIES, LAST>NOW (MSB):");
    for (i = 0; i < pmd_tick_logn; i++)
    {
        y = 13 + i / 4;
        at((i % 4) * 9, y, num(pmd_tick_log[i * 2], 2, 16, '0'));
        at((i % 4) * 9 + 2, y, ">");
        at((i % 4) * 9 + 3, y, num(pmd_tick_log[i * 2 + 1], 2, 16, '0'));
    }
    if (pmd_tick_logn == 0)
        at(0, 13, "NONE");

    at(0, 15, "COUNTER 1 PROBE, 8 READS:          DIFF");
    showProbe(16, "PRE-INIT", probePre);
    showProbe(17, "POST-INIT", probeInit);

    at(0, 19, "TIME");
    at(14, 19, "FRAMES");
    at(0, 20, "KEY");
    at(14, 20, "ANOM");
    at(14, 21, "BAD");
    at(0, 23, "STOPWATCH FROM 00:01   R: RE-INIT 8253");

    // Clock and keys, forever, counting anomalies over 32 steps (not
    // while drawing) and seconds whose live probe isn't MSB-like
    sec = min = 0;
    bad = 0;
    pmd_tick_anom = 0;
    pmd_tick_limit = 32;
    pmd_tick();
    lastSec = pmd_frames;
    k = 0;
    for (;;)
    {
        pmd_tick();
        if ((uint16_t)(pmd_frames - lastSec) >= 50)
        {
            lastSec += 50;
            if (++sec == 60)
            {
                sec = 0;
                min++;
            }
            probeT1();
            if ((uint8_t)(pmd_probe[0] - pmd_probe[7]) > 2)
                bad++;
            pmd_tick_limit = 0;
            showProbe(18, "LIVE", pmd_probe);
            at(5, 19, num(min, 2, 10, '0'));
            at(7, 19, ":");
            at(8, 19, num(sec, 2, 10, '0'));
            at(21, 19, num(pmd_frames, 5, 10, ' '));
            at(19, 20, num(pmd_tick_anom, 5, 10, ' '));
            at(19, 21, num(bad, 5, 10, ' '));
            pmd_tick();
            pmd_tick_limit = 32;
        }
        if (kbhit())
        {
            k = cgetc();
            pmd_tick_limit = 0;
            at(4, 20, num(k, 2, 16, '0'));
            at(7, 20, num(k, 3, 10, ' '));
            if (k == 'R' || k == 'r')
            {
                pmd_timer_init(); // frames restart from 0
                lastSec = pmd_frames;
            }
            pmd_tick();
            pmd_tick_limit = 32;
        }
    }
}

#endif /* PMD85_SOFT_TIMER */

#endif /* __PMD85__ && PMD85_TEST */
