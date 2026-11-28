#include "tusb.h"
#include "config_proto.h"
#include "usb_descriptors.h"
#include <string.h>

/* Zero is the neutral value for every field, including the hat's null state. */
gamepad_report_t gamepad_report = {0};

static const tusb_desc_device_t device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = 0xcafe,
    .idProduct = 0x4011,
    .bcdDevice = 0x0100,
    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 0,
    .bNumConfigurations = 1,
};
uint8_t const *tud_descriptor_device_cb(void) {
  return (uint8_t const *)&device;
}
static uint8_t const report[] = {
    HID_USAGE_PAGE(HID_USAGE_PAGE_DESKTOP),
    HID_USAGE(HID_USAGE_DESKTOP_GAMEPAD),
    HID_COLLECTION(HID_COLLECTION_APPLICATION),
    HID_USAGE_PAGE(HID_USAGE_PAGE_DESKTOP),
    HID_USAGE(HID_USAGE_DESKTOP_X),
    HID_USAGE(HID_USAGE_DESKTOP_Y),
    HID_USAGE(HID_USAGE_DESKTOP_Z),
    HID_USAGE(HID_USAGE_DESKTOP_RZ),
    HID_USAGE(HID_USAGE_DESKTOP_RX),
    HID_USAGE(HID_USAGE_DESKTOP_RY),
    HID_LOGICAL_MIN(0x81),
    HID_LOGICAL_MAX(0x7f),
    HID_REPORT_COUNT(6),
    HID_REPORT_SIZE(8),
    HID_INPUT(HID_DATA | HID_VARIABLE | HID_ABSOLUTE),
    HID_USAGE(HID_USAGE_DESKTOP_HAT_SWITCH),
    HID_LOGICAL_MIN(1),
    HID_LOGICAL_MAX(8),
    HID_PHYSICAL_MIN(0),
    HID_PHYSICAL_MAX_N(315, 2),
    HID_REPORT_COUNT(1),
    HID_REPORT_SIZE(8),
    HID_INPUT(HID_DATA | HID_VARIABLE | HID_ABSOLUTE | HID_NULL_STATE),
    HID_USAGE_PAGE(HID_USAGE_PAGE_BUTTON),
    HID_USAGE_MIN(1),
    HID_USAGE_MAX(32),
    HID_LOGICAL_MIN(0),
    HID_LOGICAL_MAX(1),
    HID_REPORT_COUNT(32),
    HID_REPORT_SIZE(1),
    HID_INPUT(HID_DATA | HID_VARIABLE | HID_ABSOLUTE),
    HID_COLLECTION_END};
/* Vendor-defined configuration collection: 64-byte input and output reports
 * without report IDs. Protocol in config_proto.h. */
static uint8_t const config_report[] = {
    HID_USAGE_PAGE_N(PROTO_USAGE_PAGE, 2),
    HID_USAGE(PROTO_USAGE),
    HID_COLLECTION(HID_COLLECTION_APPLICATION),
    HID_USAGE(0x02),
    HID_LOGICAL_MIN(0),
    HID_LOGICAL_MAX_N(255, 2),
    HID_REPORT_SIZE(8),
    HID_REPORT_COUNT(PROTO_PACKET),
    HID_INPUT(HID_DATA | HID_VARIABLE | HID_ABSOLUTE),
    HID_USAGE(0x03),
    HID_LOGICAL_MIN(0),
    HID_LOGICAL_MAX_N(255, 2),
    HID_REPORT_SIZE(8),
    HID_REPORT_COUNT(PROTO_PACKET),
    HID_OUTPUT(HID_DATA | HID_VARIABLE | HID_ABSOLUTE),
    HID_COLLECTION_END};
uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance) {
  return instance == 1 ? config_report : report;
}

static uint8_t config_rx[PROTO_PACKET];
static volatile bool config_rx_ready;
bool config_request_take(uint8_t out[64]) {
  if (!config_rx_ready)
    return false;
  memcpy(out, config_rx, PROTO_PACKET);
  config_rx_ready = false;
  return true;
}
static uint8_t const config[] = {
    TUD_CONFIG_DESCRIPTOR(1, 2, 0,
                          TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN +
                              TUD_HID_INOUT_DESC_LEN,
                          0, 100),
    TUD_HID_DESCRIPTOR(0, 0, HID_ITF_PROTOCOL_NONE, sizeof report, 0x81, 16,
                       1),
    TUD_HID_INOUT_DESCRIPTOR(1, 0, HID_ITF_PROTOCOL_NONE, sizeof config_report,
                             0x02, 0x82, PROTO_PACKET, 4)};
uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
  (void)index;
  return config;
}
uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
  (void)langid;
  static uint16_t out[32];
  static const char *const strings[] = {NULL, "Sparrow Fighter",
                                        "SparrowS v3 Gamepad"};
  if (index == 0) {
    out[1] = 0x0409;
    out[0] = (TUSB_DESC_STRING << 8) | 4;
    return out;
  }
  if (index >= sizeof strings / sizeof strings[0])
    return NULL;
  size_t n = strlen(strings[index]);
  if (n > 31)
    n = 31;
  for (size_t i = 0; i < n; i++)
    out[i + 1] = (uint8_t)strings[index][i];
  out[0] = (TUSB_DESC_STRING << 8) | (2 * n + 2);
  return out;
}
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id,
                               hid_report_type_t type, uint8_t *buffer,
                               uint16_t reqlen) {
  if (instance != 0 || report_id != 0 || type != HID_REPORT_TYPE_INPUT)
    return 0;
  uint16_t length = reqlen < sizeof gamepad_report ? reqlen : sizeof gamepad_report;
  memcpy(buffer, &gamepad_report, length);
  return length;
}
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                           hid_report_type_t type, uint8_t const *buffer,
                           uint16_t size) {
  /* Data from the OUT endpoint arrives as INVALID, SET_REPORT as OUTPUT. */
  if (instance != 1 || report_id != 0 ||
      (type != HID_REPORT_TYPE_INVALID && type != HID_REPORT_TYPE_OUTPUT) ||
      size != PROTO_PACKET)
    return;
  memcpy(config_rx, buffer, PROTO_PACKET);
  config_rx_ready = true;
}
