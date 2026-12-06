#ifndef XINPUT_USB_H
#define XINPUT_USB_H
#include "gamepad_logic.h"
#include <stdbool.h>
bool xinput_send(const gamepad_report_t *report);
#endif
