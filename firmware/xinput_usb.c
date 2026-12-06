#include "xinput_usb.h"
#include "xinput_report.h"
#include "tusb.h"
#include "device/usbd_pvt.h"

static uint8_t ep_in, ep_out;
static uint8_t in_data[20], out_data[32];

static void xi_init(void) { ep_in = ep_out = 0; }
static void xi_reset(uint8_t rhport) { (void)rhport; xi_init(); }
static uint16_t xi_open(uint8_t rhport, tusb_desc_interface_t const *itf, uint16_t maxlen) {
  const uint16_t len = 9 + 16 + 7 + 7;
  if (itf->bInterfaceClass != 0xff || itf->bInterfaceSubClass != 0x5d ||
      itf->bInterfaceProtocol != 1 || maxlen < len) return 0;
  const uint8_t *p = (const uint8_t *)itf + 9 + 16;
  for (unsigned i = 0; i < 2; ++i, p += 7) {
    const tusb_desc_endpoint_t *ep = (const tusb_desc_endpoint_t *)p;
    if (ep->bLength != 7 || ep->bDescriptorType != TUSB_DESC_ENDPOINT ||
        !usbd_edpt_open(rhport, ep)) return 0;
    if (ep->bEndpointAddress & 0x80) ep_in = ep->bEndpointAddress;
    else ep_out = ep->bEndpointAddress;
  }
  if (!ep_in || !ep_out) return 0;
  if (!usbd_edpt_xfer(rhport, ep_out, out_data, sizeof out_data)) return 0;
  return len;
}
static bool xi_control(uint8_t rhport, uint8_t stage, tusb_control_request_t const *req) {
  (void)rhport; (void)stage; (void)req; return false;
}
static bool xi_xfer(uint8_t rhport, uint8_t ep, xfer_result_t result, uint32_t n) {
  (void)result; (void)n;
  if (ep == ep_out) return usbd_edpt_xfer(rhport, ep_out, out_data, sizeof out_data);
  return true;
}
static const usbd_class_driver_t driver = {
  .name = "XINPUT", .init = xi_init, .reset = xi_reset, .open = xi_open,
  .control_xfer_cb = xi_control, .xfer_cb = xi_xfer
};
usbd_class_driver_t const *usbd_app_driver_get_cb(uint8_t *count) {
  *count = 1; return &driver;
}
bool xinput_send(const gamepad_report_t *report) {
  if (!tud_ready() || !ep_in || !usbd_edpt_claim(0, ep_in)) return false;
  xinput_report_encode(report, in_data);
  if (!usbd_edpt_xfer(0, ep_in, in_data, sizeof in_data)) {
    usbd_edpt_release(0, ep_in); return false;
  }
  return true;
}
