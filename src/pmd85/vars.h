#ifdef __PMD85__

#ifndef KEYMAP_H
#define KEYMAP_H

/*
  Tesla PMD 85: 288x256 pixels, 48 bytes of 6 pixels per line. A 6x8 cell is
  one byte column by eight lines, so the screen is 48x32 cells. The game uses
  a centred 40x26 window of them (less to draw, and the MS-DOS layout with a
  row more: every board has its name label on top, the bottom ones too); the
  drawing code adds the offset.
*/
#define WIDTH 40
#define HEIGHT 26
#define PMD85_X0 ((48 - WIDTH) / 2)
#define PMD85_Y0 ((32 - HEIGHT) / 2)

#define GAMEOVER_PROMPT_Y HEIGHT - 2

// Icons: symbol codes in src/pmd85/symbols.txt
#define ICON_TEXT_CURSOR 0xDB
#define ICON_PLAYER 0xD9
#define ICON_MARK 0xDA
#define ICON_MARK_ALT 0x80
#define ICON_ACTIVE_PLAYER 0xDC

// C cycles Mono/RGBM/ColorACE; the screen is redrawn in the new colours
#define COLOR_CYCLE_REQUIRES_REDRAW

/**
 * Platform specific key map for common input. Codes from
 * src/pmd85/keyboard.asm: z88dk's, without getk()'s EOL/END swap, plus |<-
 * and ->|. The same map as the fujinet-lobby port.
 */
#define KEY_LEFT_ARROW      0x0C // left arrow
#define KEY_LEFT_ARROW_2    ','
#define KEY_LEFT_ARROW_3    '<'

#define KEY_RIGHT_ARROW     0x09 // right arrow
#define KEY_RIGHT_ARROW_2   '.'
#define KEY_RIGHT_ARROW_3   '>'

#define KEY_UP_ARROW        0x0B // up arrow
#define KEY_UP_ARROW_2      0x8F // |<-
#define KEY_UP_ARROW_3      0x01 // unused placeholder

#define KEY_DOWN_ARROW      0x0A // down arrow (END)
#define KEY_DOWN_ARROW_2    0x90 // ->|
#define KEY_DOWN_ARROW_3    0x02 // unused placeholder

#define KEY_RETURN          0x0D // EOL
#define KEY_ESCAPE          0x1B // K0
#define KEY_ESCAPE_ALT      0x03 // STOP+C
#define KEY_SPACEBAR        0x20
#define KEY_BACKSPACE       0x7F // DEL

/* Keyboard only: readJoystick() always returns 0 */
#define JOY_UP(v) ((v) & 1)
#define JOY_DOWN(v) ((v) & 2)
#define JOY_LEFT(v) ((v) & 4)
#define JOY_RIGHT(v) ((v) & 8)
#define JOY_BTN_1(v) ((v) & 0)
#define JOY_BTN_2(v) ((v) & 0)

// What the shared screens call the keys: ESC is K0 on the PMD 85
#define ESCAPE "K0"
#define ESC "K0"
#define READY_PROMPT_TEXT "press SPACE when ready"
#define MENU_CLOSE_TEXT "press SPACE to close"
// The in-game menu names the colour mode (C redraws the menu)
extern const char *const pmd85ColorText[];
#define MENU_COLOR_TEXT pmd85ColorText[prefs.colorMode - 1]
// Replaces the winner message once SPACE/EOL is pressed at game over, until
// the server starts the next round
#define ENDGAME_CONTINUE_TEXT "next round..."

#endif /* KEYMAP_H */

#endif /* __PMD85__ */
