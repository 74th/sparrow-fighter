#ifndef XINPUT_REPORT_H
#define XINPUT_REPORT_H

#include "gamepad_logic.h"

/* Xbox 360 wired controller input report, serialized little-endian. */
void xinput_report_encode(const gamepad_report_t *input, uint8_t out[20]);

#endif
