#ifdef BUILD_OSIC1P

#include <string.h>
#include <conio.h>
#include "vid.h"

#define VRAM     ((volatile uint8_t *)0xD000)
#define COLORRAM ((volatile uint8_t *)0xD400)
#define VCTRL    (*(volatile uint8_t *)0xD800)

// The layout bit and 630 color bit of $D800, which can't be read back
#define VCTRL_48  0x01
#define VCTRL_CLR 0x02

#if OSI_LAYOUT == 48
#define FIRST  0x8B // the first visible cell of video RAM
#define STRIDE 64   // and the distance between rows
#define LAYOUT_BITS VCTRL_48
#else
#define FIRST  0x85
#define STRIDE 32
#define LAYOUT_BITS 0
#endif

#define CELLS ((unsigned)WIDTH * HEIGHT)

// The card's CONTROL register and the answer to its INFO command, which the
// card's CONFIG reads too: 'C' '1', then four settings, the last the
// screen preferences. The pipe's reads are the lib's.
#define PIPE_CONTROL (*(volatile uint8_t *)0xC201)
#define CTL_FLUSH    0x08
#define CTL_INFO     0x60
#define INFO_LEN     6
#define INFO_WAIT_MS 300
#define PREF_COLOR   0x02

extern int port_getc_timeout(uint16_t timeout);

bool vid_board, vid_color_on, vid_color_ok;

static uint8_t vbuf[CELLS];
static uint8_t cbuf[CELLS];
static uint8_t vsave[CELLS]; // a screen put aside (the menu over the board)
static uint8_t csave[CELLS];
static uint8_t dirty[HEIGHT];
static uint16_t row_cell[HEIGHT]; // where a row starts in video RAM
static uint16_t row_buf[HEIGHT];  // and in the buffers (cc65 multiplies by 24 or 48 in a call)
static bool direct;
static bool card_wants_color;

// Color RAM keeps only 4 bits on a 630 board; nothing else is there
static bool probe_630(void)
{
  static uint8_t old, low, high;

  old = COLORRAM[0];
  COLORRAM[0] = 0x05;
  low = COLORRAM[0] & 0x0F;
  COLORRAM[0] = 0x0A;
  high = COLORRAM[0] & 0x0F;
  COLORRAM[0] = old;
  return low == 0x05 && high == 0x0A;
}

// What the card's CONFIG saved for color; true when no card answers
static bool card_color_pref(void)
{
  static uint8_t info[INFO_LEN], idx;
  static int got;

  PIPE_CONTROL = CTL_FLUSH;
  PIPE_CONTROL = CTL_INFO;
  for (idx = 0; idx < INFO_LEN; idx++)
  {
    got = port_getc_timeout(INFO_WAIT_MS);
    if (got < 0)
      return true;
    info[idx] = (uint8_t)got;
  }
  if (info[0] != 'C' || info[1] != '1')
    return true;
  return (info[5] & PREF_COLOR) != 0;
}

void vid_init(void)
{
  static uint8_t row;

  for (row = 0; row < HEIGHT; row++)
  {
    row_cell[row] = FIRST + (uint16_t)row * STRIDE;
    row_buf[row] = (uint16_t)row * WIDTH;
  }

  vid_board = probe_630();
  card_wants_color = vid_board && card_color_pref();
  vid_color_ok = card_wants_color;
  vid_color_on = false;
  VCTRL = LAYOUT_BITS;

  memset((void *)VRAM, ' ', 0x400);
  memset(vbuf, ' ', sizeof(vbuf));
  memset(cbuf, C_PLAIN, sizeof(cbuf));
  memset(dirty, 0, sizeof(dirty));
  direct = false;
}

void vid_exit(void)
{
  VCTRL = 0;
}

void vid_set_color(bool enable)
{
  enable = enable && card_wants_color;
  if (enable == vid_color_on)
    return;
  vid_color_on = enable;
  VCTRL = LAYOUT_BITS | (enable ? VCTRL_CLR : 0);
  if (enable)
  {
    memset((void *)COLORRAM, C_PLAIN, 0x400);
    // Show the colors the buffer holds
    memset(dirty, 1, sizeof(dirty));
    vid_flush();
  }
}

void vid_direct(bool enable)
{
  direct = enable;
}

void vid_save(void)
{
  memcpy(vsave, vbuf, sizeof(vsave));
  memcpy(csave, cbuf, sizeof(csave));
}

void vid_restore(void)
{
  memcpy(vbuf, vsave, sizeof(vbuf));
  memcpy(cbuf, csave, sizeof(cbuf));
  memset(dirty, 1, sizeof(dirty));
  vid_flush();
}

void vid_flush(void)
{
  static uint8_t row, col;
  static volatile uint8_t *vcell;
  static volatile uint8_t *ccell;
  static uint8_t *bcell;
  static uint8_t *kcell;

  for (row = 0; row < HEIGHT; row++)
  {
    if (!dirty[row])
      continue;
    dirty[row] = 0;
    vcell = VRAM + row_cell[row];
    ccell = COLORRAM + row_cell[row];
    bcell = vbuf + row_buf[row];
    kcell = cbuf + row_buf[row];
    for (col = 0; col < WIDTH; col++)
    {
      if (*vcell != *bcell)
        *vcell = *bcell;
      if (vid_color_on && (*ccell & 0x0F) != *kcell)
        *ccell = *kcell;
      vcell++;
      ccell++;
      bcell++;
      kcell++;
    }
  }
}

void vid_put(uint8_t col, uint8_t row, uint8_t code, uint8_t color)
{
  static unsigned cell;
  static uint8_t since_scan;

  // A board redrawn cell by cell takes longer than a quick tap of a key, and
  // only the program sees the keyboard: look every so many cells (cc65's
  // kbhit() keeps the key for the next cgetc())
  if (++since_scan == 16)
  {
    since_scan = 0;
    kbhit();
  }
  if (col >= WIDTH || row >= HEIGHT)
    return;
  cell = row_buf[row] + col;
  vbuf[cell] = code;
  cbuf[cell] = color;
  if (direct)
  {
    VRAM[row_cell[row] + col] = code;
    if (vid_color_on)
      COLORRAM[row_cell[row] + col] = color;
  }
  else
    dirty[row] = 1;
}

// A run of one glyph is a memset into each buffer (and the screen)
void vid_fill(uint8_t col, uint8_t row, uint8_t width, uint8_t code, uint8_t color)
{
  static unsigned cell;

  if (col >= WIDTH || row >= HEIGHT)
    return;
  if (width > WIDTH - col)
    width = WIDTH - col;
  cell = row_buf[row] + col;
  memset(vbuf + cell, code, width);
  memset(cbuf + cell, color, width);
  if (direct)
  {
    memset((void *)(VRAM + row_cell[row] + col), code, width);
    if (vid_color_on)
      memset((void *)(COLORRAM + row_cell[row] + col), color, width);
  }
  else
    dirty[row] = 1;
}

// The character set has a few ASCII codes it draws as something else
uint8_t vid_cell(uint8_t code)
{
  switch (code)
  {
  case '{':
    return '(';
  case '}':
    return ')';
  case '~':
    return '-';
  case '`':
    return '\'';
  case '|':
    return '!';
  }
  if (code < 0x20)
    return ' ';
  return code > 0x7E ? '?' : code;
}

uint8_t vid_text(uint8_t col, uint8_t row, const char *text, uint8_t color)
{
  while (*text)
    vid_put(col++, row, vid_cell((uint8_t)*text++), color);
  return col;
}

uint8_t vid_get(uint8_t col, uint8_t row)
{
  if (col >= WIDTH || row >= HEIGHT)
    return ' ';
  return vbuf[row_buf[row] + col];
}

void vid_recolor(uint8_t col, uint8_t row, uint8_t width, uint8_t color)
{
  while (width--)
  {
    if (col < WIDTH)
      vid_put(col, row, vid_get(col, row), color);
    col++;
  }
}

#endif /* BUILD_OSIC1P */
