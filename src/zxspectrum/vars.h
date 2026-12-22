#ifndef KEYMAP_H
#define KEYMAP_H

// Screen dimensions: the Spectrum's 32x24 cells, drawn as the Adam's board
#define WIDTH 32
#define HEIGHT 24

// Other platform specific constants

#define GAMEOVER_PROMPT_Y HEIGHT - 2

// Icons: glyph indices, as the Adam's (support/zxspectrum/mkart.py)
#define ICON_TEXT_CURSOR 0x74 // the Adam's 0x3A, where the colon is here
#define ICON_PLAYER 0x2A
#define ICON_MARK 0x2B
#define ICON_MARK_ALT 0x20
#define ICON_ACTIVE_PLAYER 0x5B

/**
 * Key codes from src/zxspectrum/input.c: letters and digits as themselves,
 * CAPS SHIFT with 5-8 the Spectrum's own arrow codes, with 0 DELETE, with 1
 * EDIT and with SPACE BREAK. The digits 5-8 alone move too (the cursor
 * joystick's keys), and SYMBOL SHIFT's , . - = as on the Adam; the name
 * screen still types the digits, as it checks only KEY_LEFT_ARROW.
 */

#define KEY_LEFT_ARROW 0x08 // CAPS SHIFT 5
#define KEY_LEFT_ARROW_2 '5'
#define KEY_LEFT_ARROW_3 ','

#define KEY_RIGHT_ARROW 0x09 // CAPS SHIFT 8
#define KEY_RIGHT_ARROW_2 '8'
#define KEY_RIGHT_ARROW_3 '.'

#define KEY_UP_ARROW 0x0B // CAPS SHIFT 7
#define KEY_UP_ARROW_2 '7'
#define KEY_UP_ARROW_3 '-'

#define KEY_DOWN_ARROW 0x0A // CAPS SHIFT 6
#define KEY_DOWN_ARROW_2 '6'
#define KEY_DOWN_ARROW_3 '='

#define KEY_RETURN 0x0D

#define KEY_ESCAPE 0x1B     // BREAK: CAPS SHIFT SPACE
#define KEY_ESCAPE_ALT 0x07 // EDIT: CAPS SHIFT 1

#define KEY_SPACEBAR 0x20
#define KEY_BACKSPACE 0x0C // DELETE: CAPS SHIFT 0

#define ESCAPE "BREAK"
#define ESC "BREAK"

/* readJoystick(): the Kempston's own bits, 000FUDLR */
#define JOY_UP(value) ((value) & 8)
#define JOY_DOWN(value) ((value) & 4)
#define JOY_LEFT(value) ((value) & 2)
#define JOY_RIGHT(value) ((value) & 1)
#define JOY_BTN_1(value) ((value) & 16)
#define JOY_BTN_2(value) ((value) & 32) /* none on a Kempston */

#endif /* KEYMAP_H */
