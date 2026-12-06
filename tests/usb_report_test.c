#include "tusb.h"
#include "usb_descriptors.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const uint8_t *control_data;
static uint16_t control_length;
bool tud_control_xfer(uint8_t port, tusb_control_request_t const *request, void *buffer, uint16_t len) {
  (void)port; (void)request; control_data = buffer; control_length = len; return true;
}
extern bool tud_vendor_control_xfer_cb(uint8_t, uint8_t, tusb_control_request_t const *);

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
  /* Vendor configuration interface. */
  uint8_t pkt[64], got[64];
  for (unsigned i = 0; i < 64; ++i) pkt[i] = (uint8_t)i;
  assert(!config_request_take(got));
  tud_hid_set_report_cb(0, 0, HID_REPORT_TYPE_OUTPUT, pkt, 64);   /* wrong instance */
  tud_hid_set_report_cb(1, 1, HID_REPORT_TYPE_OUTPUT, pkt, 64);   /* report id */
  tud_hid_set_report_cb(1, 0, HID_REPORT_TYPE_OUTPUT, pkt, 63);   /* short */
  tud_hid_set_report_cb(1, 0, HID_REPORT_TYPE_INPUT, pkt, 64);    /* type */
  assert(!config_request_take(got));
  tud_hid_set_report_cb(1, 0, HID_REPORT_TYPE_INVALID, pkt, 64);  /* OUT endpoint */
  assert(config_request_take(got) && memcmp(got, pkt, 64) == 0);
  assert(!config_request_take(got));
  assert(tud_hid_get_report_cb(1, 0, HID_REPORT_TYPE_INPUT, buffer, 64) == 0);
  uint8_t const *cfg = tud_descriptor_configuration_cb(0);
  assert(cfg[2] + (cfg[3] << 8) == 9 + 25 + 32 && cfg[4] == 2); /* two interfaces */
  uint8_t const *rd = tud_hid_descriptor_report_cb(1);
  assert(rd[0] == 0x06 && rd[1] == 0x5f && rd[2] == 0xff);        /* usage page 0xFF5F */
  assert(tud_hid_descriptor_report_cb(0) != rd);
  usb_set_gamepad_mode(GAMEPAD_MODE_XINPUT);
  assert(usb_config_instance() == 0);
  cfg = tud_descriptor_configuration_cb(0);
  assert(cfg[2] + (cfg[3] << 8) == 9 + 39 + 32 && cfg[4] == 2);
  assert(cfg[14] == 0xff && cfg[15] == 0x5d && cfg[16] == 1);
  assert(tud_hid_descriptor_report_cb(0)[0] == 0x06);
  tud_hid_set_report_cb(0, 0, HID_REPORT_TYPE_OUTPUT, pkt, 64);
  assert(config_request_take(got) && memcmp(got, pkt, 64) == 0);
  const tusb_desc_device_t *dev = (const tusb_desc_device_t *)tud_descriptor_device_cb();
  assert(dev->idVendor == 0xcafe && dev->idProduct == 0x4012);
  assert(tud_descriptor_bos_cb() != NULL);
  tusb_control_request_t request = {.bRequest = 0x21, .wIndex = 7};
  assert(tud_vendor_control_xfer_cb(0, CONTROL_STAGE_SETUP, &request));
  assert(control_length == 46 && memcmp(control_data + 30, "XUSB10", 6) == 0);
  puts("USB report tests passed");
}
