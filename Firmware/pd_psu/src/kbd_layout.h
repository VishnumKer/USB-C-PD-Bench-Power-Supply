// On-screen keyboard layout for the Wi-Fi password (same as the approved mockup).
// Rows 0-2: ten characters. Row 3: shift, 123/abc, space, delete, esc, ok.
#pragma once
#include <ctype.h>
#include <string.h>
#include "app.h"

namespace kbd {
inline int rowLen(int r) { return r < 3 ? 10 : 6; }

inline const char *key(KbdMode m, int r, int c) {
  static const char *LETTERS[3] = {"qwertyuiop", "asdfghjkl-", "zxcvbnm._@"};
  static const char *NUMS[3] = {"1234567890", "!#$%&*()+=", "/:;?'\"[]{}"};
  static const char *SPECIAL[6] = {"shift", "123", "space", "del", "esc", "ok"};
  static char one[2];
  if (r >= 3) return SPECIAL[c];
  char ch = (m == KBD_NUM ? NUMS : LETTERS)[r][c];
  one[0] = m == KBD_UPPER ? (char)toupper(ch) : ch;
  one[1] = 0;
  return one;
}
}  // namespace kbd
