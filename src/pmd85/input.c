#ifdef __PMD85__

/**
 * @brief   Input - Tesla PMD 85
 * @license gpl v. 3, see LICENSE for details
 *
 * Keyboard only. kbhit()/cgetc() are pmd85_kbhit()/pmd85_cgetc() in
 * src/pmd85/keyboard.asm (see src/standard_lib.h); the arrow keys and their
 * spares are mapped in src/pmd85/vars.h.
 */

#include "../misc.h"

uint8_t readJoystick()
{
    return 0;
}

#endif /* __PMD85__ */
