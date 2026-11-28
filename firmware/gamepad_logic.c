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
static bool key(const uint16_t *r, unsigned row, unsigned col) {
  return (r[row] & (1u << col)) != 0;
}
gamepad_report_t gamepad_map(const uint16_t r[5], bool valid, uint8_t x,
                             uint8_t y, bool c, bool z) {
  gamepad_report_t p = {0};
  int horizontal = (int)key(r, 2, 3) - (int)key(r, 2, 1);
  int vertical = (int)key(r, 2, 2) - (int)key(r, 1, 2);
  static const uint8_t hats[3][3] = {{8, 1, 2}, {7, 0, 3}, {6, 5, 4}};
  p.hat = hats[vertical + 1][horizontal + 1];
  for (unsigned row = 0; row < 2; ++row)
    for (unsigned col = 0; col < 6; ++col)
      if (key(r, row, col + 8))
        p.buttons |= 1u << (row * 6 + col);
  if (valid) {
    int xx = (int)x - 128, yy = 128 - (int)y;
    if (xx < -127)
      xx = -127;
    if (yy > 127)
      yy = 127;
    p.x = (int8_t)xx;
    p.y = (int8_t)yy;
    if (c)
      p.buttons |= 1u << 12;
    if (z)
      p.buttons |= 1u << 13;
  }
  return p;
}
