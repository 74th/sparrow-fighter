#include "tusb.h"
#include "usb_descriptors.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  uint8_t buffer[sizeof gamepad_report + 1];
  const uint8_t neutral[sizeof gamepad_report] = {0};
  memset(buffer, 0xa5, sizeof buffer);
  assert(tud_hid_get_report_cb(0, 0, HID_REPORT_TYPE_INPUT, buffer,
                               sizeof buffer) == sizeof gamepad_report);
  assert(memcmp(buffer, neutral, sizeof neutral) == 0);
  assert(buffer[sizeof gamepad_report] == 0xa5);

  gamepad_report = (gamepad_report_t){.x = -42, .y = 17, .hat = 3,
                                      .buttons = 0x12345678};
  memset(buffer, 0xa5, sizeof buffer);
  assert(tud_hid_get_report_cb(0, 0, HID_REPORT_TYPE_INPUT, buffer, 4) == 4);
  assert(memcmp(buffer, &gamepad_report, 4) == 0);
  assert(buffer[4] == 0xa5);
  assert(tud_hid_get_report_cb(0, 0, HID_REPORT_TYPE_INPUT, buffer,
                               sizeof buffer) == sizeof gamepad_report);
  assert(memcmp(buffer, &gamepad_report, sizeof gamepad_report) == 0);
  assert(tud_hid_get_report_cb(0, 0, HID_REPORT_TYPE_INPUT, buffer, 0) == 0);
  assert(tud_hid_get_report_cb(1, 0, HID_REPORT_TYPE_INPUT, buffer, sizeof buffer) == 0);
  assert(tud_hid_get_report_cb(0, 1, HID_REPORT_TYPE_INPUT, buffer, sizeof buffer) == 0);
  assert(tud_hid_get_report_cb(0, 0, HID_REPORT_TYPE_OUTPUT, buffer, sizeof buffer) == 0);
  assert(tud_hid_get_report_cb(0, 0, HID_REPORT_TYPE_FEATURE, buffer, sizeof buffer) == 0);
  puts("USB report tests passed");
}
