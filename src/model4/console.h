#ifndef M4_CONSOLE_H
#define M4_CONSOLE_H

/*
  The Model 4 screen, drawn by video memory codes into a back buffer and sent
  a changed row at a time through LS-DOS (src/model4/console.c). Codes are
  the 4P's character generator: 20h-7Fh ASCII, 80h-BFh the 2x3 block
  graphics (80h plus a bit per block, below).
*/

#include <stdint.h>
#include <stdbool.h>

#define SCR_W 80
#define SCR_H 24

// Block graphics: a cell is two blocks wide and three high
#define BLK      0x80
#define BLK_TL   0x01
#define BLK_TR   0x02
#define BLK_ML   0x04
#define BLK_MR   0x08
#define BLK_BL   0x10
#define BLK_BR   0x20

#define G_HLINE  (BLK | BLK_ML | BLK_MR)                 // across the middle
#define G_VLINE  (BLK | BLK_TL | BLK_ML | BLK_BL)        // down the left half
#define G_VLINE_R (BLK | BLK_TR | BLK_MR | BLK_BR)       // down the right half
#define G_FULL   (BLK | 0x3F)

void termInit(void);
void termExit(void);
void put(uint8_t x, uint8_t y, uint8_t code);
void fill(uint8_t x, uint8_t y, uint8_t w, uint8_t code);
void termClear(void);

/// @brief Send the screen whatever rows were drawn since the last flush
void flush(void);

void termSave(void);

/// @brief Put back the copy termSave() took (sent at the next flush)
void termRestore(void);

/// @brief The key waiting at the keyboard, or -1 when none is
int kbdRead(void);

/// @brief 30 a second, from an LS-DOS task slot; stopped during FujiNet calls
uint16_t ticks(void);

/// @brief Count ticks missed with interrupts off; call before turning them on
void addTicks(uint8_t n);

enum
{
    CLICK_REST,
    CLICK_TONE,
    CLICK_NOISE
};

/// @brief Speaker pulses: high then low (neither 0), in 26 T-state passes; kind is a CLICK_ value
void click(uint16_t high, uint16_t low, uint16_t pulses, uint8_t kind);

/// @brief Leave for LS-DOS Ready (does not return)
void dosExit(void);

#endif /* M4_CONSOLE_H */
