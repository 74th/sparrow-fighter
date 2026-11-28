#ifndef USB_DESCRIPTORS_H
#define USB_DESCRIPTORS_H

#include "gamepad_logic.h"

extern gamepad_report_t gamepad_report;

#include <stdbool.h>
#include <stdint.h>
/* Copies a received 64-byte configuration request, if any, and clears it. */
bool config_request_take(uint8_t out[64]);

#endif
