#include "gamepad_logic.h"

void debounce_update(debounce_t *d, const uint16_t raw[5], uint64_t now) {
  for (unsigned r = 0; r < 5; ++r)
    for (unsigned c = 0; c < 14; ++c) {
      uint16_t bit = (uint16_t)(1u << c);
      if ((raw[r] ^ d->previous[r]) & bit) {
        d->previous[r] ^= bit;
        d->changed[r][c] = now;
      }
      if (now - d->changed[r][c] >= 5000) {
        d->stable[r] = (d->stable[r] & (uint16_t)~bit) | (raw[r] & bit);
      }
    }
}
typedef struct {
  bool up, down, left, right;
  uint32_t buttons;
} pressed_t;

static void press(pressed_t *s, uint8_t action) {
  if (action >= ACT_BUTTON_BASE)
    s->buttons |= 1u << (action - ACT_BUTTON_BASE);
  else if (action == ACT_UP)
    s->up = true;
  else if (action == ACT_DOWN)
    s->down = true;
  else if (action == ACT_LEFT)
    s->left = true;
  else if (action == ACT_RIGHT)
    s->right = true;
}

gamepad_report_t gamepad_map(const cfg_profile_t *profile,
                             const uint16_t r[5], bool valid, uint8_t x,
                             uint8_t y, bool c, bool z) {
  gamepad_report_t p = {0};
  pressed_t s = {0};
  for (unsigned row = 0; row < CFG_MATRIX_ROWS; ++row)
    for (unsigned col = 0; col < CFG_MATRIX_COLS; ++col)
      if (r[row] & (1u << col))
        press(&s, profile->action[row * CFG_MATRIX_COLS + col]);
  if (valid) {
    if (c)
      press(&s, profile->action[CFG_INPUT_NUNCHUK_C]);
    if (z)
      press(&s, profile->action[CFG_INPUT_NUNCHUK_Z]);
  }
  int horizontal = (int)s.right - (int)s.left;
  int vertical = (int)s.down - (int)s.up;
  static const uint8_t hats[3][3] = {{8, 1, 2}, {7, 0, 3}, {6, 5, 4}};
  p.hat = hats[vertical + 1][horizontal + 1];
  p.buttons = s.buttons;
  if (valid) {
    int xx = (int)x - 128, yy = 128 - (int)y;
    if (xx < -127)
      xx = -127;
    if (yy > 127)
      yy = 127;
    p.x = (int8_t)xx;
    p.y = (int8_t)yy;
  }
  return p;
}
