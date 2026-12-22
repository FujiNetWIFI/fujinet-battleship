#ifdef BUILD_OSIC1P

#include "../platform-specific/input.h"

// A keyboard and nothing else: the keys are read with kbhit() and cgetc()
// (cc65's conio, with the cursor off so it never touches the screen)
unsigned char readJoystick()
{
  return 0;
}

#endif /* BUILD_OSIC1P */

