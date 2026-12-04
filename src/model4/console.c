#ifdef __TRS80M4__

/*
  buf is what is drawn; flush() sends each row drawn since the last flush
  with @VDCTL function 9 (80 bytes from a buffer straight into video
  memory), so a code goes to the screen as it is, block graphics included,
  and a whole screen takes a few milliseconds.

  Time comes from a task in LS-DOS task slot 8, which the system runs every
  33.33 ms. It is the program's own memory, so the task is taken out again
  before the program leaves (dosExit).

  SVCs may use IX and IY, which are saved around each one.
*/

#include <string.h>
#include "console.h"

#define TASK_SLOT 8 // written as 8 in the asm below

static uint8_t buf[SCR_W * SCR_H];
static uint8_t saved[SCR_W * SCR_H];
static uint8_t dirty[SCR_H];

// sccz80 multiplies through a library call
static const uint16_t rowOff[SCR_H] = {
    0 * SCR_W, 1 * SCR_W, 2 * SCR_W, 3 * SCR_W, 4 * SCR_W,
    5 * SCR_W, 6 * SCR_W, 7 * SCR_W, 8 * SCR_W, 9 * SCR_W,
    10 * SCR_W, 11 * SCR_W, 12 * SCR_W, 13 * SCR_W, 14 * SCR_W,
    15 * SCR_W, 16 * SCR_W, 17 * SCR_W, 18 * SCR_W, 19 * SCR_W,
    20 * SCR_W, 21 * SCR_W, 22 * SCR_W, 23 * SCR_W,
};

// Arguments for the SVC wrappers below, which read them by name
uint8_t m4_row;
uint8_t *m4_rowp;
uint8_t m4_taskOn;
uint16_t m4_ticks;

/*
 * LS-DOS calls
 */

#asm
; The task control block: its first word is the address of the task
m4_tcb:
    defw    m4_task
m4_task:
    push    af
    push    hl
    ld      hl,(_m4_ticks)
    inc     hl
    ld      (_m4_ticks),hl
    pop     hl
    pop     af
    ret
#endasm

// @VDCTL B=9 C=0: row m4_row from the 80 bytes at m4_rowp
static void sendRow(void) __naked
{
#asm
    push    ix
    push    iy
    ld      a,(_m4_row)
    ld      h,a
    ld      de,(_m4_rowp)
    ld      bc,0x0900
    ld      a,15
    rst     0x28
    pop     iy
    pop     ix
    ret
#endasm
}

// @DSP: one byte to the display, for the control codes
static void dsp(uint8_t c) __z88dk_fastcall __naked
{
#asm
    push    ix
    push    iy
    ld      c,l
    ld      a,2
    rst     0x28
    pop     iy
    pop     ix
    ret
#endasm
}

int kbdRead(void) __naked
{
#asm
    push    ix
    push    iy
    ld      a,8         ; @KBD: Z and the key in A, or NZ
    rst     0x28
    pop     iy
    pop     ix
    ld      hl,-1
    ret     nz
    ld      l,a
    ld      h,0
    ret
#endasm
}

// Pulses on the speaker (port 90h, D0): high, then low, each a count (not 0)
// of 26 T-state passes. A tone sounds every pulse, noise the ones a 16-bit
// shift register picks, and a rest none
void click(uint16_t high, uint16_t low, uint16_t pulses, uint8_t kind) __naked
{
#asm
    push    ix
    ld      ix,4
    add     ix,sp       ; (ix+0) kind, +2 pulses, +4 low, +6 high
    ld      c,(ix+2)
    ld      b,(ix+3)
    ld      a,b
    or      c
    jr      z,clickDone
clickPulse:
    ld      a,(ix+0)    ; CLICK_REST and CLICK_TONE are the speaker bit
    cp      2
    jr      nz,clickOut
    ld      hl,(clickSeed)
    srl     h
    rr      l
    jr      nc,clickKeep
    ld      a,h
    xor     0xB4
    ld      h,a
clickKeep:
    ld      (clickSeed),hl
    ld      a,l
    and     1
clickOut:
    out     (0x90),a
    ld      l,(ix+6)
    ld      h,(ix+7)
clickHigh:
    dec     hl
    ld      a,h
    or      l
    jr      nz,clickHigh
    xor     a
    out     (0x90),a
    ld      l,(ix+4)
    ld      h,(ix+5)
clickLow:
    dec     hl
    ld      a,h
    or      l
    jr      nz,clickLow
    dec     bc
    ld      a,b
    or      c
    jr      nz,clickPulse
clickDone:
    pop     ix
    ret
clickSeed:
    defw    0xACE1
#endasm
}

// @CKTSK, then @ADTSK: m4_taskOn = 1 once the task runs
static void taskStart(void) __naked
{
#asm
    push    ix
    push    iy
    ld      c,8         ; TASK_SLOT
    ld      a,28        ; @CKTSK: NZ when the slot is taken
    rst     0x28
    jr      nz,taskBusy
    ld      de,m4_tcb
    ld      c,8         ; TASK_SLOT
    ld      a,29        ; @ADTSK
    rst     0x28
    ld      a,1
    ld      (_m4_taskOn),a
taskBusy:
    pop     iy
    pop     ix
    ret
#endasm
}

static void taskStop(void) __naked
{
#asm
    ld      a,(_m4_taskOn)
    or      a
    ret     z
    xor     a
    ld      (_m4_taskOn),a
    push    ix
    push    iy
    ld      c,8         ; TASK_SLOT
    ld      a,30        ; @RMTSK
    rst     0x28
    pop     iy
    pop     ix
    ret
#endasm
}

uint16_t ticks(void)
{
    // No slot to be had: count the calls instead, so the game still moves on
    if (!m4_taskOn)
        m4_ticks++;
    return m4_ticks;
}

void addTicks(uint8_t n)
{
    m4_ticks += n;
}

/*
 * Screen
 */

void flush(void)
{
    static uint8_t y;

    for (y = 0; y < SCR_H; y++)
    {
        if (!dirty[y])
            continue;
        dirty[y] = 0;
        m4_row = y;
        m4_rowp = buf + rowOff[y];
        sendRow();
    }
}

void termInit(void)
{
    dsp(0x0F); // cursor off
    memset(buf, ' ', sizeof(buf));
    memset(dirty, 1, sizeof(dirty));
    flush();
    taskStart();
}

void termExit(void)
{
    taskStop();
    dsp(0x1C); // home; reverse video off, 80 columns
    dsp(0x1F); // clear to the end of the screen
    dsp(0x0E); // cursor on
}

void dosExit(void)
{
#asm
    EXTERN  ls_exit
    ld      hl,0
    jp      ls_exit
#endasm
}

void put(uint8_t x, uint8_t y, uint8_t code)
{
    if (x >= SCR_W || y >= SCR_H)
        return;

    buf[rowOff[y] + x] = code;
    dirty[y] = 1;
}

void fill(uint8_t x, uint8_t y, uint8_t w, uint8_t code)
{
    if (x >= SCR_W || y >= SCR_H)
        return;
    if (w > SCR_W - x)
        w = SCR_W - x;

    memset(buf + rowOff[y] + x, code, w);
    dirty[y] = 1;
}

void termClear(void)
{
    memset(buf, ' ', sizeof(buf));
    memset(dirty, 1, sizeof(dirty));
}

void termSave(void)
{
    memcpy(saved, buf, sizeof(buf));
}

void termRestore(void)
{
    memcpy(buf, saved, sizeof(buf));
    memset(dirty, 1, sizeof(dirty));
}

#endif /* __TRS80M4__ */
