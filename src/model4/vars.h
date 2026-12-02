#ifdef __TRS80M4__

#ifndef KEYMAP_H
#define KEYMAP_H

// TRS-80 Model 4/4P under LS-DOS 6.3: 80x24. Every board cell is two
// characters wide (src/model4/graphics.c).
#define WIDTH 80
#define HEIGHT 24

#define GAMEOVER_PROMPT_Y HEIGHT - 2

// Icons: video memory codes (src/model4/console.h). 80h-BFh are the 2x3
// block graphics; there is no reverse video alongside them.
#define ICON_TEXT_CURSOR 0xBF // solid block
#define ICON_PLAYER '*'
#define ICON_MARK '>'
#define ICON_MARK_ALT ' '
#define ICON_ACTIVE_PLAYER '*'

// LS-DOS @KBD codes. Left is also backspace (08h), right also tab (09h).
// F1 and F2 are spare up and down keys; SHIFT+Up (1Bh) is ESC, BREAK is
// KEY_ESCAPE_ALT. The left and right _2 codes are unreachable placeholders.
#define KEY_LEFT_ARROW      0x08
#define KEY_LEFT_ARROW_2    0xF1
#define KEY_LEFT_ARROW_3    0x2C // ,

#define KEY_RIGHT_ARROW     0x09
#define KEY_RIGHT_ARROW_2   0xF2
#define KEY_RIGHT_ARROW_3   0x2E // .

#define KEY_UP_ARROW        0x0B
#define KEY_UP_ARROW_2      0x81 // F1
#define KEY_UP_ARROW_3      0x2D // -

#define KEY_DOWN_ARROW      0x0A
#define KEY_DOWN_ARROW_2    0x82 // F2
#define KEY_DOWN_ARROW_3    0x3D // =

#define KEY_RETURN 0x0D
#define KEY_ESCAPE 0x1B     // SHIFT+Up
#define KEY_ESCAPE_ALT 0x80 // BREAK
#define KEY_SPACEBAR 0x20
#define KEY_BACKSPACE 0x08

#define JOY_UP(v) ((v) & 0)
#define JOY_DOWN(v) ((v) & 0)
#define JOY_LEFT(v) ((v) & 0)
#define JOY_RIGHT(v) ((v) & 0)
#define JOY_BTN_1(v) ((v) & 0)
#define JOY_BTN_2(v) ((v) & 0)

// Countdown can reach two digits
#define TIMER_WIDTH 2

// Upper and lower case both show, so the shared screens use their TXT()
// mixed-case text and names keep their capitals.
#define MIXED_CASE

#define ESCAPE "BREAK"
#define ESC "BREAK"
#define READY_PROMPT_TEXT "Press SPACE when ready"
#define ROTATE_PROMPT_TEXT "Press R to rotate"
#define MENU_CLOSE_TEXT "Press SPACE to close"
#define TABLE_STATUS_TEXT "R)efresh   H)elp   N)ame   Q)uit"
#define MENU_QUIT_TEXT "  Q: Quit game"
#define MENU_HELP_TEXT "  H: How to play"
#define MENU_SOUND_ON_TEXT "  S: Sound ON "
#define MENU_SOUND_OFF_TEXT "  S: Sound OFF"

#endif /* KEYMAP_H */

#endif /* __TRS80M4__ */
