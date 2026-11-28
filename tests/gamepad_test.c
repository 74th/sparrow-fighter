#include "gamepad_logic.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
  cfg_t cfg;
  cfg_default(&cfg);
  const cfg_profile_t *pr = &cfg.profile[0];
  uint16_t r[5] = {0};
  debounce_t d = {0};
  r[1] = 1u << 2;
  r[2] = 1u << 3;
  r[0] = 1u << 8;
  debounce_update(&d, r, 100);
  debounce_update(&d, r, 5099);
  assert(!d.stable[1]);
  debounce_update(&d, r, 5100);
  gamepad_report_t p = gamepad_map(pr, d.stable, true, 255, 0, true, true);
  assert(p.hat == 2 && p.buttons == ((1u << 0) | (1u << 12) | (1u << 13)) &&
         p.x == 127 && p.y == 127);
  r[2] |= (1u << 1) | (1u << 2);
  p = gamepad_map(pr, r, false, 255, 0, true, true);
  assert(p.hat == 0 && p.x == 0 && p.y == 0 && p.buttons == 1);

  /* Default profile reproduces the old fixed layout for every cell. */
  for (unsigned row = 0; row < 5; ++row)
    for (unsigned col = 0; col < 14; ++col) {
      uint16_t m[5] = {0};
      m[row] = (uint16_t)(1u << col);
      p = gamepad_map(pr, m, false, 128, 128, false, false);
      uint32_t want = 0;
      uint8_t hat = 0;
      if (row < 2 && col >= 8)
        want = 1u << (row * 6 + col - 8);
      if (row == 1 && col == 2) hat = 1;
      if (row == 2 && col == 3) hat = 3;
      if (row == 2 && col == 2) hat = 5;
      if (row == 2 && col == 1) hat = 7;
      assert(p.buttons == want && p.hat == hat);
    }
  /* Keyboard-only: C/Z released without Nunchuk. */
  uint16_t none[5] = {0};
  p = gamepad_map(pr, none, false, 0, 0, true, true);
  assert(p.buttons == 0 && p.x == 0 && p.y == 0 && p.hat == 0);

  /* Custom mapping: unassigned, duplicate, dpad on a button cell, C->up. */
  cfg_profile_t c = cfg.profile[1];
  c.action[0] = ACT_BUTTON(15);
  c.action[1] = ACT_BUTTON(15);
  c.action[8] = ACT_NONE;
  c.action[CFG_INPUT_NUNCHUK_C] = ACT_UP;
  uint16_t m[5] = {0x103, 0, 0, 0, 0};
  p = gamepad_map(&c, m, true, 128, 128, true, false);
  assert(p.buttons == 1u << 15 && p.hat == 1);
  puts("gamepad tests passed");
}
