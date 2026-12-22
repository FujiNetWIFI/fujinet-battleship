#ifdef BUILD_OSIC1P

#ifndef KEYMAP_H
#define KEYMAP_H

// The Ohio Scientific Challenger 1P (and Superboard II) with the FujiNet card.
// One source, two programs: OSI_LAYOUT picks the screen the 600 board is set
// to. Both are 576 cells, so the back buffer is the same size.
//
//   24  the stock 24x24 screen (32-byte rows): the four boards two over two,
//       the ship trays in the four columns between them, the names above
//       each board. Also what the Briel Superboard III's 32x28 screen runs.
//   48  the C1P Series 2's 64x16 screen, of which 48x12 shows: the boards in
//       a row, each with a one-column tray, the names above them. A cell is
//       three times as tall as it is wide, so with two players (and while
//       placing the fleet) a board cell is two columns.
//
// The character set is a ROM of 256 glyphs, no inverse video and nothing to
// redefine: it has a ship (bow, two decks and stern, $05-$08), lower case and
// line pieces (src/osic1p/graphics.c). A 630 color board, when there is one,
// colors each cell.
#ifndef OSI_LAYOUT
#define OSI_LAYOUT 24
#endif

#define MIXED_CASE

#if OSI_LAYOUT == 48

#define WIDTH 48
#define HEIGHT 12

// Twelve rows: the screens' rows (src/screens.c, src/gamelogic.c)
#define NAME_PROMPT_ROW 5
#define NAME_BOX_ROW 7
#define TABLE_TITLE_ROW 3
#define TABLE_TOP 6
#define TABLE_STEP 1
#define TABLE_MSG_ROW 8
#define TABLE_HELLO_ROW 255 // no room for the greeting
#define JOIN_ROW 4
#define LEAVING_ROW 5
#define MENU_STEP 1
#define LOBBY_TOP 3
#define LOBBY_PROMPT_ROW 9
#define LOBBY_MENU_ROW 10
// While the fleet is placed the board fills rows 1-10: the texts go above
// and below it
#define PLACE_TEXT_ROW 0
#define PLACE_HINT_ROW 11
#define HELP_SHORT

#else /* 24 */

#define WIDTH 24
#define HEIGHT 24

// 24 columns: the table list, the help and the server's longer prompts
#define TABLE_W 20
#define TABLE_STATUS_TEXT "Refresh Help Name Quit"
#define TABLE_REFRESH_TEXT "Refreshing games.." // inside the list's 20 columns
#define HELP_NARROW
#define WRAP_WIDE_TEXT

#endif /* OSI_LAYOUT */

#define READY_PROMPT_TEXT "Press SPACE when ready"
#define ROTATE_PROMPT_TEXT "Press R to rotate"
#define MENU_CLOSE_TEXT "Press SPACE to close"
#define ESCAPE "ESC"
#define ESC "ESC"

// The countdown reaches 20: two digits and the clock
#define TIMER_WIDTH 1

// Glyphs of the character ROM
#define ICON_TEXT_CURSOR 0xA1   // a solid cell
#define ICON_PLAYER 0x06        // a ship: a table with people at it
#define ICON_MARK 0x12          // an arrow
#define ICON_MARK_ALT 0x20
#define ICON_ACTIVE_PLAYER 0x12

// The keyboard has no arrows: , and . go sideways, U and D up and down (- and
// = also). The unused codes are placeholders -- readCommonInput() switches on
// all twelve.
#define KEY_LEFT_ARROW      ','
#define KEY_LEFT_ARROW_2    '<'
#define KEY_LEFT_ARROW_3    0xF1

#define KEY_RIGHT_ARROW     '.'
#define KEY_RIGHT_ARROW_2   '>'
#define KEY_RIGHT_ARROW_3   0xF2

#define KEY_UP_ARROW        'U'
#define KEY_UP_ARROW_2      'u'
#define KEY_UP_ARROW_3      '-'

#define KEY_DOWN_ARROW      'D'
#define KEY_DOWN_ARROW_2    'd'
#define KEY_DOWN_ARROW_3    '='

#define KEY_RETURN       0x0D
#define KEY_ESCAPE       0x1B
#define KEY_ESCAPE_ALT   0x03 // CTRL-C
#define KEY_SPACEBAR     0x20
#define KEY_BACKSPACE    0x5F // RUB OUT

// Keyboard only: readJoystick() always returns 0
#define JOY_UP(joy) ((joy) & 1)
#define JOY_DOWN(joy) ((joy) & 2)
#define JOY_LEFT(joy) ((joy) & 4)
#define JOY_RIGHT(joy) ((joy) & 8)
#define JOY_BTN_1(joy) ((joy) & 0)
#define JOY_BTN_2(joy) ((joy) & 0)

#endif /* KEYMAP_H */

#endif /* BUILD_OSIC1P */
