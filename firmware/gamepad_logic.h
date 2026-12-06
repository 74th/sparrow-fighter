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
/* Detects presses of the fixed next/previous profile keys (rising edge, per
 * input). Returns +1, -1 or 0 (net). Call with the debounced state. */
typedef struct {
  uint16_t rows[5];
  bool c, z;
} switch_state_t;
int profile_switch_step(switch_state_t *state, uint8_t next_key, uint8_t prev_key,
                        const uint16_t rows[5], bool nunchuk_valid, bool c,
                        bool z);
gamepad_report_t gamepad_map(const cfg_profile_t *profile,
                             const uint16_t rows[5], bool valid, uint8_t x,
                             uint8_t y, bool c, bool z);
int8_t gamepad_calibrate_axis(const cfg_axis_t *axis, uint8_t raw);
void gamepad_calibrate_stick(gamepad_report_t *report, const cfg_axis_t axis[2],
                             bool valid, uint8_t x, uint8_t y);
#endif
