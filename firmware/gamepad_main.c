#include "config_proto.h"
#include "gamepad_logic.h"
#include "hardware/flash.h"
#include "hardware/i2c.h"
#include "pico/flash.h"
#include "nunchuk.h"
#include "pico/stdlib.h"
#include "tusb.h"
#include "usb_descriptors.h"

_Static_assert(sizeof(gamepad_report_t) == 11,
               "HID report layout must match descriptor");

/* The last two sectors of flash hold the configuration; the linker script is
 * shortened by the same amount (see CMakeLists.txt). */
#define STORE_REGION_SIZE (STORE_SECTORS * STORE_SECTOR_SIZE)
#define STORE_FLASH_OFFSET (PICO_FLASH_SIZE_BYTES - STORE_REGION_SIZE)
_Static_assert(STORE_FLASH_OFFSET % FLASH_SECTOR_SIZE == 0 &&
                   STORE_RECORD_SIZE % FLASH_PAGE_SIZE == 0,
               "store geometry must match flash geometry");
extern char __flash_binary_end;

typedef struct {
  uint32_t offset;
  const uint8_t *data;
  size_t length;
} flash_job_t;

static bool store_region_free(void) {
  return (uintptr_t)&__flash_binary_end <= XIP_BASE + STORE_FLASH_OFFSET;
}
/* Runs with interrupts disabled and XIP suspended inside the SDK routines. */
static void erase_job(void *param) {
  const flash_job_t *job = param;
  flash_range_erase(job->offset, FLASH_SECTOR_SIZE);
}
static void program_job(void *param) {
  const flash_job_t *job = param;
  flash_range_program(job->offset, job->data, job->length);
}
static bool store_erase(void *ctx, uint32_t offset) {
  (void)ctx;
  flash_job_t job = {STORE_FLASH_OFFSET + offset, NULL, 0};
  return store_region_free() && offset % STORE_SECTOR_SIZE == 0 &&
         offset < STORE_REGION_SIZE &&
         flash_safe_execute(erase_job, &job, 1000) == PICO_OK;
}
static bool store_program(void *ctx, uint32_t offset, const uint8_t *data,
                          size_t length) {
  (void)ctx;
  flash_job_t job = {STORE_FLASH_OFFSET + offset, data, length};
  return store_region_free() && offset % FLASH_PAGE_SIZE == 0 &&
         length % FLASH_PAGE_SIZE == 0 && offset + length <= STORE_REGION_SIZE &&
         flash_safe_execute(program_job, &job, 1000) == PICO_OK;
}

static const uint columns[7] = {2, 3, 4, 5, 6, 8, 9};
static const uint rows[5] = {11, 12, 13, 14, 15};

static void reset_bus(void) {
  i2c_deinit(i2c0);
  i2c_init(i2c0, 100000);
}

static int bus_write(uint8_t address, const uint8_t *data, size_t length,
                     uint32_t timeout) {
  int result =
      i2c_write_timeout_us(i2c0, address, data, length, false, timeout);
  if (result == PICO_ERROR_TIMEOUT)
    reset_bus();
  return result;
}

static int bus_read(uint8_t address, uint8_t *data, size_t length,
                    uint32_t timeout) {
  int result = i2c_read_timeout_us(i2c0, address, data, length, false, timeout);
  if (result == PICO_ERROR_TIMEOUT)
    reset_bus();
  return result;
}

/* QMK's 100 us settling is retained, but the main loop can service USB while
 * waiting. */
static bool scan_left_step(uint16_t result[5], uint64_t now) {
  static uint16_t working[5];
  static unsigned column;
  static uint64_t due;
  static bool waiting;
  if (!waiting) {
    gpio_put(columns[column], 1);
    due = now + 100;
    waiting = true;
    return false;
  }
  if (now < due)
    return false;
  for (unsigned row = 0; row < 5; ++row) {
    if (gpio_get(rows[row]))
      working[row] |= (uint16_t)(1u << column);
  }
  gpio_put(columns[column], 0);
  waiting = false;
  if (++column < 7)
    return false;
  column = 0;
  for (unsigned row = 0; row < 5; ++row) {
    result[row] = working[row];
    working[row] = 0;
  }
  return true;
}

static bool scan_right(uint16_t result[5]) {
  const uint8_t reg = 0;
  uint8_t data[5];
  int written = i2c_write_timeout_us(i2c0, 0x20, &reg, 1, true, 2000);
  if (written != 1) {
    /* A failed no-STOP operation must not leave a repeated start pending. */
    reset_bus();
    return false;
  }
  if (bus_read(0x20, data, sizeof data, 2000) != sizeof data) {
    reset_bus();
    return false;
  }
  for (unsigned row = 0; row < 5; ++row)
    result[row] = (uint16_t)(data[row] & 0x7f) << 7;
  return true;
}

int main(void) {
  i2c_init(i2c0, 100000);
  gpio_set_function(0, GPIO_FUNC_I2C);
  gpio_set_function(1, GPIO_FUNC_I2C);
  gpio_disable_pulls(0);
  gpio_disable_pulls(1);
  for (unsigned i = 0; i < 7; ++i) {
    gpio_init(columns[i]);
    gpio_put(columns[i], 0);
    gpio_set_dir(columns[i], GPIO_OUT);
  }
  for (unsigned i = 0; i < 5; ++i) {
    gpio_init(rows[i]);
    gpio_set_dir(rows[i], GPIO_IN);
    gpio_pull_down(rows[i]);
  }
  tusb_init();
  const store_ops_t store_ops = {(const uint8_t *)(XIP_BASE + STORE_FLASH_OFFSET),
                                 store_erase, store_program, NULL};
  static proto_t proto;
  proto_init(&proto, &store_ops);
  uint8_t request[PROTO_PACKET], response[PROTO_PACKET];
  bool response_pending = false;
  nunchuk_t nunchuk = {.due_us = time_us_64() + NUNCHUK_INIT_WAIT_US};
  const nunchuk_bus_t bus = {time_us_64, bus_write, bus_read,
                             PICO_ERROR_TIMEOUT};
  debounce_t debounce = {0};
  uint16_t left[5] = {0}, right[5] = {0}, raw[5];
  uint64_t next_right = 0, next_report = 0;
  while (true) {
    tud_task();
    /* Configuration requests are handled here, never in a USB callback, as a
     * save blocks for the duration of a flash erase/program. */
    if (response_pending) {
      if (tud_hid_n_ready(1) && tud_hid_n_report(1, 0, response, sizeof response))
        response_pending = false;
    } else if (config_request_take(request)) {
      proto_handle(&proto, request, response);
      response_pending = true;
    }
    uint64_t now = time_us_64();
    scan_left_step(left, now);
    if (now >= next_right) {
      bool valid = scan_right(right);
      if (!valid) {
        for (unsigned row = 0; row < 5; ++row) {
          right[row] = 0;
          debounce.stable[row] &= 0x7f;
          debounce.previous[row] &= 0x7f;
        }
      }
      next_right = time_us_64() + (valid ? 1000 : 10000);
    }
    for (unsigned row = 0; row < 5; ++row)
      raw[row] = left[row] | right[row];
    debounce_update(&debounce, raw, time_us_64());
    nunchuk_step(&nunchuk, &bus, 5000);
    now = time_us_64();
    if (now >= next_report && tud_hid_ready()) {
      gamepad_report =
          gamepad_map(&proto.live.profile[proto.live.active], debounce.stable,
                      nunchuk.valid, nunchuk.x, nunchuk.y,
                      nunchuk.c, nunchuk.z);
      tud_hid_report(0, &gamepad_report, sizeof gamepad_report);
      next_report = now + 1000;
    }
  }
}
