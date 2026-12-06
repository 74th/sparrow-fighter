#include "xinput_report.h"
#include <string.h>

static void put16(uint8_t *p, int16_t value) {
  uint16_t u = (uint16_t)value;
  p[0] = (uint8_t)u;
  p[1] = (uint8_t)(u >> 8);
}

void xinput_report_encode(const gamepad_report_t *input, uint8_t out[20]) {
  static const uint8_t hats[9] = {0, 1, 9, 8, 10, 2, 6, 4, 5};
  /* Buttons 1..10 and 13 correspond to A B X Y LB RB Back Start LS RS Guide. */
  static const uint16_t buttons[13] = {0x1000, 0x2000, 0x4000, 0x8000,
    0x0100, 0x0200, 0x0020, 0x0010, 0x0040, 0x0080, 0, 0, 0x0400};
  memset(out, 0, 20);
  out[1] = 20;
  uint16_t bits = input->hat <= 8 ? hats[input->hat] : 0;
  for (unsigned i = 0; i < 13; ++i)
    if (input->buttons & (1u << i)) bits |= buttons[i];
  put16(out + 2, (int16_t)bits);
  out[4] = input->buttons & (1u << 10) ? 255 : 0;
  out[5] = input->buttons & (1u << 11) ? 255 : 0;
  put16(out + 6, (int16_t)(input->x * 258));
  put16(out + 8, (int16_t)(-input->y * 258));
  put16(out + 10, (int16_t)(input->rx * 258));
  put16(out + 12, (int16_t)(-input->ry * 258));
}
