#include "gamepad_logic.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  cfg_t cfg;
  cfg_default(&cfg);
  cfg_axis_t legacy = {1, 128, 255, 0, 100};
  for (unsigned raw = 0; raw < 256; ++raw) {
    int old = (int)raw - 128;
    if (old < -127) old = -127;
    assert(gamepad_calibrate_axis(&legacy, (uint8_t)raw) == old);
  }
  assert(gamepad_calibrate_axis(&cfg.axis[0], 43) == -127);
  assert(gamepad_calibrate_axis(&cfg.axis[0], 213) == 127);
  assert(gamepad_calibrate_axis(&cfg.axis[0], 136) == 0);
  cfg_axis_t axis = {40, 130, 215, 10, 80};
  assert(gamepad_calibrate_axis(&axis, 130) == 0);
  assert(gamepad_calibrate_axis(&axis, 121) == 0);
  assert(gamepad_calibrate_axis(&axis, 58) == -127);
  assert(gamepad_calibrate_axis(&axis, 198) == 127);
  assert(gamepad_calibrate_axis(&axis, 0) == -127);
  assert(gamepad_calibrate_axis(&axis, 255) == 127);
  gamepad_report_t centered = {.x = 10, .y = -10};
  gamepad_calibrate_stick(&centered, cfg.axis, false, 0, 255);
  assert(centered.x == 0 && centered.y == 0);
  const cfg_profile_t *pr = &cfg.profile[0];
  uint16_t r[5] = {0};
  debounce_t d = {0};
  r[1] = 1u << 3;
  r[2] = (1u << 4) | (1u << 9);
  debounce_update(&d, r, 100);
  debounce_update(&d, r, 5099);
  assert(!d.stable[1]);
  debounce_update(&d, r, 5100);
  gamepad_report_t p = gamepad_map(pr, d.stable, true, 255, 0, true, true);
  assert(p.hat == 2 && p.buttons == ((1u << 0) | (1u << 4) | (1u << 10)) &&
         p.x == 127 && p.y == 127);
  r[2] |= (1u << 2) | (1u << 3);
  p = gamepad_map(pr, r, false, 255, 0, true, true);
  assert(p.hat == 0 && p.x == 0 && p.y == 0 && p.buttons == 1);

  /* Screenshot default layout: every unlisted key produces no gamepad output. */
  static const struct { unsigned row, col, button; } keys[] = {
    {0,11,12}, {0,12,6}, {0,13,7}, {1,9,2}, {1,10,3}, {1,11,4},
    {1,12,5}, {2,9,0}, {2,10,1}, {2,11,10}, {2,12,11}, {3,12,8},
    {3,13,9}, {4,5,4}, {4,6,10}, {4,8,0}, {4,9,1}};
  for (unsigned row = 0; row < 5; ++row)
    for (unsigned col = 0; col < 14; ++col) {
      uint16_t m[5] = {0};
      m[row] = (uint16_t)(1u << col);
      p = gamepad_map(pr, m, false, 128, 128, false, false);
      uint32_t want = 0;
      uint8_t hat = 0;
      for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; ++i)
        if (row == keys[i].row && col == keys[i].col) want = 1u << keys[i].button;
      if (row == 1 && col == 3) hat = 1;
      if (row == 2 && col == 4) hat = 3;
      if (row == 2 && col == 3) hat = 5;
      if (row == 2 && col == 2) hat = 7;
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

  /* Fixed profile-switch keys: edge-triggered, per input, Nunchuk included. */
  switch_state_t st = {0};
  const uint8_t NEXT = 4, PREV = 5;
  uint16_t k4[5] = {1u << 4, 0, 0, 0, 0}, k5[5] = {1u << 5, 0, 0, 0, 0};
  assert(profile_switch_step(&st, NEXT, PREV, none, false, false, false) == 0);
  assert(profile_switch_step(&st, NEXT, PREV, k4, false, false, false) == 1);
  assert(profile_switch_step(&st, NEXT, PREV, k4, false, false, false) == 0); /* held */
  assert(profile_switch_step(&st, NEXT, PREV, none, false, false, false) == 0);
  assert(profile_switch_step(&st, NEXT, PREV, k5, false, false, false) == -1);
  uint16_t k45[5] = {(1u << 4) | (1u << 5), 0, 0, 0, 0};
  assert(profile_switch_step(&st, NEXT, PREV, none, false, false, false) == 0);
  assert(profile_switch_step(&st, NEXT, PREV, k45, false, false, false) == 0); /* +1 -1 */
  uint16_t other[5] = {1u << 6, 0, 0, 0, 0};
  assert(profile_switch_step(&st, NEXT, PREV, other, false, false, false) == 0);
  assert(profile_switch_step(&st, KEY_NONE, KEY_NONE, k4, false, false, false) == 0); /* unset */
  assert(profile_switch_step(&st, CFG_INPUT_NUNCHUK_Z, KEY_NONE, none, true, false, true) == 1);
  assert(profile_switch_step(&st, CFG_INPUT_NUNCHUK_Z, KEY_NONE, none, true, false, true) == 0);
  assert(profile_switch_step(&st, CFG_INPUT_NUNCHUK_Z, KEY_NONE, none, false, false, true) == 0); /* unplugged */
  puts("gamepad tests passed");
}
