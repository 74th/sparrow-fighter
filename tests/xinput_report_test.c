#include "xinput_report.h"
#include <assert.h>
#include <stdio.h>

static unsigned u16(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }

int main(void) {
  gamepad_report_t in = {0};
  uint8_t out[20];
  const unsigned hats[] = {0, 1, 9, 8, 10, 2, 6, 4, 5};
  for (unsigned i = 0; i < 9; ++i) {
    in.hat = i; xinput_report_encode(&in, out);
    assert(out[0] == 0 && out[1] == 20 && u16(out + 2) == hats[i]);
  }
  in.hat = 0;
  const unsigned bits[] = {0x1000, 0x2000, 0x4000, 0x8000, 0x100, 0x200,
                           0x20, 0x10, 0x40, 0x80, 0, 0, 0x400, 0, 0, 0};
  for (unsigned i = 0; i < 16; ++i) {
    in.buttons = 1u << i; xinput_report_encode(&in, out);
    assert(u16(out + 2) == bits[i]);
    assert(out[4] == (i == 10 ? 255 : 0));
    assert(out[5] == (i == 11 ? 255 : 0));
  }
  in.buttons = 3; in.hat = 2; in.x = 127; in.y = -127;
  in.rx = -127; in.ry = 127;
  xinput_report_encode(&in, out);
  assert(u16(out + 2) == (0x3000 | 9));
  assert((int16_t)u16(out + 6) == 32766 && (int16_t)u16(out + 8) == 32766);
  assert((int16_t)u16(out + 10) == -32766 && (int16_t)u16(out + 12) == -32766);
  puts("xinput report tests passed");
}
