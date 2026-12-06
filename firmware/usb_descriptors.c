#include "tusb.h"
#include "config_proto.h"
#include "usb_descriptors.h"
#include <string.h>

/* Zero is the neutral value for every field, including the hat's null state. */
gamepad_report_t gamepad_report = {0};
static uint8_t gamepad_mode;
void usb_set_gamepad_mode(uint8_t mode) { gamepad_mode = mode; }
uint8_t usb_config_instance(void) { return gamepad_mode == GAMEPAD_MODE_XINPUT ? 0 : 1; }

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
  static tusb_desc_device_t xinput_device;
  if (gamepad_mode == GAMEPAD_MODE_XINPUT) {
    xinput_device = device;
    xinput_device.idProduct = 0x4012;
    xinput_device.bcdUSB = 0x0210;
    return (uint8_t const *)&xinput_device;
  }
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
  return instance == usb_config_instance() ? config_report : report;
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
static uint8_t const config_xinput[] = {
    TUD_CONFIG_DESCRIPTOR(1, 2, 0, TUD_CONFIG_DESC_LEN + 39 + TUD_HID_INOUT_DESC_LEN, 0, 100),
    9, TUSB_DESC_INTERFACE, 0, 0, 2, 0xff, 0x5d, 1, 0,
    16, 0x21, 0x10, 0x01, 0x01, 0x24, 0x81, 0x14, 0x03, 0, 0x03, 0x13, 0x02, 0, 0x03, 0,
    7, TUSB_DESC_ENDPOINT, 0x81, 3, 32, 0, 4,
    7, TUSB_DESC_ENDPOINT, 0x02, 3, 32, 0, 8,
    TUD_HID_INOUT_DESCRIPTOR(1, 0, HID_ITF_PROTOCOL_NONE, sizeof config_report, 0x03, 0x83, PROTO_PACKET, 4)};
uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
  (void)index;
  return gamepad_mode == GAMEPAD_MODE_XINPUT ? config_xinput : config;
}
enum { MS_VENDOR_CODE = 0x21, MS_DESC_LEN = 46 };
static const uint8_t bos[] = { TUD_BOS_DESCRIPTOR(TUD_BOS_DESC_LEN + TUD_BOS_MICROSOFT_OS_DESC_LEN, 1),
  TUD_BOS_MS_OS_20_DESCRIPTOR(MS_DESC_LEN, MS_VENDOR_CODE) };
static const uint8_t ms_desc[] = {
  U16_TO_U8S_LE(10), U16_TO_U8S_LE(MS_OS_20_SET_HEADER_DESCRIPTOR), U32_TO_U8S_LE(0x06030000), U16_TO_U8S_LE(MS_DESC_LEN),
  U16_TO_U8S_LE(8), U16_TO_U8S_LE(MS_OS_20_SUBSET_HEADER_CONFIGURATION), 0, 0, U16_TO_U8S_LE(36),
  U16_TO_U8S_LE(8), U16_TO_U8S_LE(MS_OS_20_SUBSET_HEADER_FUNCTION), 0, 0, U16_TO_U8S_LE(28),
  U16_TO_U8S_LE(20), U16_TO_U8S_LE(MS_OS_20_FEATURE_COMPATBLE_ID), 'X','U','S','B','1','0',0,0, 0,0,0,0,0,0,0,0
};
uint8_t const *tud_descriptor_bos_cb(void) { return gamepad_mode == GAMEPAD_MODE_XINPUT ? bos : NULL; }
bool tud_vendor_control_xfer_cb(uint8_t rhport, uint8_t stage, tusb_control_request_t const *req) {
  if (stage != CONTROL_STAGE_SETUP) return true;
  if (gamepad_mode != GAMEPAD_MODE_XINPUT || req->bRequest != MS_VENDOR_CODE || req->wIndex != 7) return false;
  return tud_control_xfer(rhport, req, (void *)ms_desc, sizeof ms_desc);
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
  if (gamepad_mode != GAMEPAD_MODE_HID || instance != 0 || report_id != 0 || type != HID_REPORT_TYPE_INPUT)
    return 0;
  uint16_t length = reqlen < sizeof gamepad_report ? reqlen : sizeof gamepad_report;
  memcpy(buffer, &gamepad_report, length);
  return length;
}
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                           hid_report_type_t type, uint8_t const *buffer,
                           uint16_t size) {
  /* Data from the OUT endpoint arrives as INVALID, SET_REPORT as OUTPUT. */
  if (instance != usb_config_instance() || report_id != 0 ||
      (type != HID_REPORT_TYPE_INVALID && type != HID_REPORT_TYPE_OUTPUT) ||
      size != PROTO_PACKET)
    return;
  memcpy(config_rx, buffer, PROTO_PACKET);
  config_rx_ready = true;
}
