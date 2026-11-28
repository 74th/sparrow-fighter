#include "gamepad_logic.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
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
  cfg_set_action(&c, 0, ACT_BUTTON(15));
  cfg_set_action(&c, 1, ACT_BUTTON(15));
  cfg_set_action(&c, 8, ACT_NONE);
  cfg_set_action(&c, CFG_INPUT_NUNCHUK_C, ACT_UP);
  uint16_t m[5] = {0x103, 0, 0, 0, 0};
  p = gamepad_map(&c, m, true, 128, 128, true, false);
  assert(p.buttons == 1u << 15 && p.hat == 1);
  /* Several outputs on one key: button 1+2 and right; with another key adding button 3. */
  cfg_profile_t mp = cfg.profile[0];
  memset(mp.action, 0, sizeof mp.action);
  cfg_set_action(&mp, 0, ACT_BUTTON(0) | ACT_BUTTON(1) | ACT_RIGHT);
  cfg_set_action(&mp, 1, ACT_BUTTON(2) | ACT_LEFT);
  uint16_t one[5] = {1, 0, 0, 0, 0};
  p = gamepad_map(&mp, one, false, 128, 128, false, false);
  assert(p.buttons == 3 && p.hat == 3);
  uint16_t both[5] = {3, 0, 0, 0, 0};
  p = gamepad_map(&mp, both, false, 128, 128, false, false);
  assert(p.buttons == 7 && p.hat == 0); /* left+right cancel */

  /* Profile switching: edge-triggered, per input, Nunchuk included. */
  cfg_profile_t sw = cfg.profile[0];
  memset(sw.action, 0, sizeof sw.action);
  cfg_set_action(&sw, 4, ACT_PROFILE_NEXT);
  cfg_set_action(&sw, 5, ACT_PROFILE_PREV | ACT_BUTTON(0));
  cfg_set_action(&sw, CFG_INPUT_NUNCHUK_Z, ACT_PROFILE_NEXT);
  switch_state_t st = {0};
  uint16_t k4[5] = {1u << 4, 0, 0, 0, 0}, k5[5] = {1u << 5, 0, 0, 0, 0};
  assert(profile_switch_step(&st, &sw, none, false, false, false) == 0);
  assert(profile_switch_step(&st, &sw, k4, false, false, false) == 1);
  assert(profile_switch_step(&st, &sw, k4, false, false, false) == 0); /* held */
  assert(profile_switch_step(&st, &sw, none, false, false, false) == 0);
  assert(profile_switch_step(&st, &sw, k5, false, false, false) == -1);
  p = gamepad_map(&sw, k5, false, 128, 128, false, false);
  assert(p.buttons == 1); /* switch bit adds no output */
  uint16_t k45[5] = {(1u << 4) | (1u << 5), 0, 0, 0, 0};
  assert(profile_switch_step(&st, &sw, none, false, false, false) == 0);
  assert(profile_switch_step(&st, &sw, k45, false, false, false) == 0); /* +1 -1 */
  assert(profile_switch_step(&st, &sw, none, true, false, true) == 1);  /* Nunchuk Z */
  assert(profile_switch_step(&st, &sw, none, true, false, true) == 0);
  assert(profile_switch_step(&st, &sw, none, false, false, true) == 0); /* unplugged */
  assert(profile_switch_step(&st, &sw, none, true, false, true) == 1);  /* re-plug counts as press */
  puts("gamepad tests passed");
}
