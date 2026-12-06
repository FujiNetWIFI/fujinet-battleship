#ifndef PMD85_H
#define PMD85_H

/*
 * The PMD 85 drawing core (src/pmd85/screen.asm) and frame clock
 * (src/pmd85/timer.asm). Coordinates are whole-screen cells, 48x32; the
 * game's 40x26 window starts at (PMD85_X0, PMD85_Y0) (src/pmd85/vars.h).
 */

#include <stdint.h>

void pmd_puts(uint8_t x, uint8_t y, const char *s) __z88dk_callee;
void pmd_putc(uint8_t x, uint8_t y, uint8_t c) __z88dk_callee;
/* pattern: low byte for even lines, high byte for odd lines, colour bits included */
void pmd_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t pattern) __z88dk_callee;
/* flip the pixels, keep the colour bits */
void pmd_invert(uint8_t x, uint8_t y, uint8_t w, uint8_t h) __z88dk_callee;
uint16_t pmd_get_sp(void);

/* XOR masks per line parity: [0] even lines, [1] odd lines */
extern uint8_t pmd_text_masks[2];
extern uint8_t pmd_sym_masks[2];

/* Glyphs for codes 0x20-0xFF but a-z (drawn as A-Z), 8 bytes each, and
   the colour classes of each symbol (codes 0x80-0xFF): src/pmd85/font.asm,
   by support/pmd85/mkfont.py. PMD_SYM_GLYPHS is the first symbol's glyph. */
extern uint8_t pmd_glyphs[];
extern uint16_t pmd_sym_classes[];
#define PMD_SYM_GLYPHS (pmd_glyphs + (0x80 - 0x20 - 26) * 8)

/* Frame clock: the 8253, or busy waits with PMD85_SOFT_TIMER */
void pmd_timer_init(void);
void pmd_tick(void);
void pmd_wait_frame(void);
extern uint16_t pmd_frames;

/* Beeper (src/pmd85/beep.asm): count half-periods of half delay loops
   (24 cycles each), count noise steps of rate loops (the speaker on when
   the noise's mask bits are all 1: 1 half the time, 3, 7, 15 ever sparser
   and quieter), ms of silence */
void pmd_tone(uint16_t half, uint16_t count) __z88dk_callee;
void pmd_noise(uint8_t rate, uint8_t mask, uint16_t count) __z88dk_callee;
void pmd_rest(uint16_t ms) __z88dk_fastcall;

/* Colour attributes (bits 6-7). On a mono PMD 85: */
#define PMD_FULL        0x00
#define PMD_HALF        0x40
#define PMD_BLINK       0x80
#define PMD_BLINK_HALF  0xC0
#define PMD_INVERSE     0x3F

/* Text colour (an attribute for even and for odd lines; ColorACE colours
   take a different one on each) and inversion, for pmd_puts/pmd_putc. */
#define pmd_set_text(even, odd, inv) \
    (pmd_text_masks[0] = (even) | (inv), pmd_text_masks[1] = (odd) | (inv), \
     pmd_sym_masks[0] = pmd_sym_masks[1] = (inv))

#endif /* PMD85_H */
