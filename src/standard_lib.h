#ifndef STANDARD_LIB_H
#define STANDARD_LIB_H

/*
 * All standard library includes should be added here for use by
 * platform agnostic code in the "src" directory.
 * 
 * This creates one place to manage platform/compiler specific standard headers.
 * 
 * This ONLY applies to code in the immediate "src" directory.
 * Files in "/src/[platform]" may reference misc.h, this file, or headers directly as needed.
 */

// Include FujiNet Fuji header, which sets std int and bool types (uint8_t, bool, etc)
#include <fujinet-fuji.h>

#ifdef _CMOC_VERSION_
#include <coco.h>

/* (Non blocking) Return a character if there's a key waiting, otherwise 0.
 */
unsigned char kbhit (void);

/* (Blocking) Return a character from the keyboard. If there is no key waiting,
 * the function waits until the user does press a key.
 */
char cgetc (void);

#elif defined(__ADAM__)
// z88dk's conio.h maps cgetc() onto getk(), which is a dead stub on the
// Adam target - kbhit/cgetc are implemented over EOS in src/adam/input.c
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* (Non blocking) Return non-zero if a key is waiting. */
unsigned char kbhit (void);

/* (Blocking) Return a character from the keyboard.
 * Must be unsigned: sccz80 chars are signed, and the Adam's arrow/smart
 * keys are 0x81-0xA8 - a plain char return would sign-extend them and no
 * KEY_* case in the input switch would ever match. */
unsigned char cgetc (void);

#elif defined(BUILD_COLECO) || defined(BUILD_NES) || defined(BUILD_SMS) || defined(BUILD_ATARI7800) || defined(BUILD_ATARI5200)
// No keyboard at all: src/coleco/input.c synthesizes key codes from the
// twelve-key keypad and the second fire button, src/nes/input.c and
// src/sms/input.c from the joypad's buttons, src/atari7800/input.c from the
// joystick's buttons and the console switches, src/atari5200/input.c from
// the fire buttons and the keypad. unsigned for the same sign-extension
// reason as the Adam above.
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* (Non blocking) Return non-zero if a synthesized key is waiting. */
unsigned char kbhit (void);

/* (Blocking) Return a synthesized key code. */
unsigned char cgetc (void);

#elif defined(__TRS80M2__) || defined(__TRS80M4__)
// src/model2/input.c reads the P&T BIOS's console raw, src/model4/input.c
// the LS-DOS keyboard. unsigned for the same sign-extension reason as the
// Adam above.
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* (Non blocking) Return non-zero if a key is waiting. */
unsigned char kbhit (void);

/* (Blocking) Return a key code. */
unsigned char cgetc (void);

#elif defined(__H89__)
// The H19 terminal: src/h89/input.c reads the console through HDOS SCIN or
// the CP/M BIOS and decodes the keypad's ESC A-D into arrow codes 0xA0-0xA3.
// z88dk's conio.h would bring getk(), which on CP/M drains the type-ahead and
// keeps only the last byte. unsigned for the same sign-extension reason as
// the Adam above.
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* (Non blocking) Return non-zero if a key is waiting. */
unsigned char kbhit (void);

/* (Blocking) Return a key code. */
unsigned char cgetc (void);

#elif defined(BUILD_ZXSPECTRUM)
// src/zxspectrum/input.c scans the Spectrum's keyboard itself. unsigned for
// the same sign-extension reason as the Adam above.
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* (Non blocking) Return non-zero if a key is waiting. */
unsigned char kbhit (void);

/* (Blocking) Return a key code. */
unsigned char cgetc (void);

#elif defined(__PMD85__)
// The PMD 85 keyboard is scanned by src/pmd85/keyboard.asm (from the
// fujinet-lobby port): z88dk's table drops the |<- and ->| keys and its
// getk() swaps EOL and END. unsigned for the same sign-extension reason as
// the Adam above.
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

unsigned char pmd85_kbhit(void);
unsigned char pmd85_cgetc(void);
#define kbhit() pmd85_kbhit()
#define cgetc() pmd85_cgetc()

// z88dk's itoa() is broken on the 8080: reversed digits and a corrupted
// stack. The game only converts bytes in base 10 (ship positions, the
// attack, the seconds left), so itoa is a byte-to-decimal routine in asm
// (src/pmd85/utoa8.asm): n is taken as 0-255 and the radix is ignored.
#undef itoa
#define itoa(n, s, r) pmd85_utoa8((n), (s))
void pmd85_utoa8(unsigned char n, char *s) __z88dk_callee;

#else
// Standard libraries
#include <conio.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#endif

#endif /* STANDARD_LIB_H */
