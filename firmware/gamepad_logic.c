#include "gamepad_logic.h"

int8_t gamepad_calibrate_axis(const cfg_axis_t *a, uint8_t raw) {
  int delta = (int)raw - a->center;
  if (!delta) return 0;
  int sign = delta < 0 ? -1 : 1;
  int distance = delta < 0 ? -delta : delta;
  int range = delta < 0 ? a->center - a->min : a->max - a->center;
  if (range <= 0 || a->deadzone >= a->saturation || a->saturation > 100) return 0;
  int scaled = distance * 100 - range * a->deadzone;
  if (scaled <= 0) return 0;
  int denominator = range * (a->saturation - a->deadzone);
  int output = scaled >= denominator ? 127 : scaled * 127 / denominator;
  return (int8_t)(sign * output);
}

void gamepad_calibrate_stick(gamepad_report_t *report, const cfg_axis_t axis[2],
                             bool valid, uint8_t x, uint8_t y) {
  report->x = valid ? gamepad_calibrate_axis(&axis[0], x) : 0;
  report->y = valid ? (int8_t)-gamepad_calibrate_axis(&axis[1], y) : 0;
}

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

static void press(pressed_t *s, uint32_t action) {
  s->up |= (action & ACT_UP) != 0;
  s->down |= (action & ACT_DOWN) != 0;
  s->left |= (action & ACT_LEFT) != 0;
  s->right |= (action & ACT_RIGHT) != 0;
  s->buttons |= (action >> ACT_BUTTON_BASE) & 0xffffu;
}

static int key_delta(uint8_t input, uint8_t next, uint8_t prev) {
  return (input == next) - (input == prev);
}

int profile_switch_step(switch_state_t *st, uint8_t next_key, uint8_t prev_key,
                        const uint16_t rows[5], bool valid, bool c, bool z) {
  int delta = 0;
  for (unsigned row = 0; row < CFG_MATRIX_ROWS; ++row) {
    uint16_t rising = (uint16_t)(rows[row] & ~st->rows[row]);
    for (unsigned col = 0; rising && col < CFG_MATRIX_COLS; ++col)
      if (rising & (1u << col))
        delta += key_delta((uint8_t)(row * CFG_MATRIX_COLS + col), next_key,
                           prev_key);
    st->rows[row] = rows[row];
  }
  c = c && valid;
  z = z && valid;
  if (c && !st->c)
    delta += key_delta(CFG_INPUT_NUNCHUK_C, next_key, prev_key);
  if (z && !st->z)
    delta += key_delta(CFG_INPUT_NUNCHUK_Z, next_key, prev_key);
  st->c = c;
  st->z = z;
  return delta > 0 ? 1 : delta < 0 ? -1 : 0;
}

gamepad_report_t gamepad_map(const cfg_profile_t *profile,
                             const uint16_t r[5], bool valid, uint8_t x,
                             uint8_t y, bool c, bool z) {
  gamepad_report_t p = {0};
  pressed_t s = {0};
  for (unsigned row = 0; row < CFG_MATRIX_ROWS; ++row)
    for (unsigned col = 0; col < CFG_MATRIX_COLS; ++col)
      if (r[row] & (1u << col))
        press(&s, cfg_action(profile, row * CFG_MATRIX_COLS + col));
  if (valid) {
    if (c)
      press(&s, cfg_action(profile, CFG_INPUT_NUNCHUK_C));
    if (z)
      press(&s, cfg_action(profile, CFG_INPUT_NUNCHUK_Z));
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
