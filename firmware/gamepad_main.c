#include "gamepad_logic.h"
#include "hardware/i2c.h"
#include "nunchuk.h"
#include "pico/stdlib.h"
#include "tusb.h"
#include "usb_descriptors.h"

_Static_assert(sizeof(gamepad_report_t) == 11,
               "HID report layout must match descriptor");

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
  nunchuk_t nunchuk = {.due_us = time_us_64() + NUNCHUK_INIT_WAIT_US};
  const nunchuk_bus_t bus = {time_us_64, bus_write, bus_read,
                             PICO_ERROR_TIMEOUT};
  debounce_t debounce = {0};
  uint16_t left[5] = {0}, right[5] = {0}, raw[5];
  uint64_t next_right = 0, next_report = 0;
  while (true) {
    tud_task();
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
          gamepad_map(debounce.stable, nunchuk.valid, nunchuk.x, nunchuk.y,
                      nunchuk.c, nunchuk.z);
      tud_hid_report(0, &gamepad_report, sizeof gamepad_report);
      next_report = now + 1000;
    }
  }
}
