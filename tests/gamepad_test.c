#include "gamepad_logic.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
  uint16_t r[5] = {0};
  debounce_t d = {0};
  r[1] = 1u << 2;
  r[2] = 1u << 3;
  r[0] = 1u << 8;
  debounce_update(&d, r, 100);
  debounce_update(&d, r, 5099);
  assert(!d.stable[1]);
  debounce_update(&d, r, 5100);
  gamepad_report_t p = gamepad_map(d.stable, true, 255, 0, true, true);
  assert(p.hat == 2 && p.buttons == ((1u << 0) | (1u << 12) | (1u << 13)) &&
         p.x == 127 && p.y == 127);
  r[2] |= (1u << 1) | (1u << 2);
  p = gamepad_map(r, false, 255, 0, true, true);
  assert(p.hat == 0 && p.x == 0 && p.y == 0 && p.buttons == 1);
  puts("gamepad tests passed");
}
