#ifndef GAMEPAD_LOGIC_H
#define GAMEPAD_LOGIC_H
#include <stdbool.h>
#include <stdint.h>
#include "config.h"

typedef struct {
  uint16_t stable[5], previous[5];
  uint64_t changed[5][14];
} debounce_t;
typedef struct {
  int8_t x, y, z, rz, rx, ry;
  uint8_t hat;
  uint32_t buttons;
} __attribute__((packed)) gamepad_report_t;
void debounce_update(debounce_t *d, const uint16_t raw[5], uint64_t now);
gamepad_report_t gamepad_map(const cfg_profile_t *profile,
                             const uint16_t rows[5], bool valid, uint8_t x,
                             uint8_t y, bool c, bool z);
#endif
