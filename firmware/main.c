#include <inttypes.h>
#include <stdio.h>

#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "pico/binary_info.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"

#include "nunchuk.h"

#define NUNCHUK_I2C i2c0
#define NUNCHUK_SDA 0
#define NUNCHUK_SCL 1

enum {
    INPUT_LOG_US = 50000,
    STATS_LOG_US = 1000000,
};

static uint32_t actual_i2c_hz;

static int recover_after_timeout(int result)
{
    if (result == PICO_ERROR_TIMEOUT) {
        i2c_deinit(NUNCHUK_I2C);
        actual_i2c_hz = i2c_init(NUNCHUK_I2C, NUNCHUK_I2C_HZ);
    }
    return result;
}

static int bus_write(uint8_t address, const uint8_t *data, size_t length, uint32_t timeout_us)
{
    return recover_after_timeout(
        i2c_write_timeout_us(NUNCHUK_I2C, address, data, length, false, timeout_us));
}

static int bus_read(uint8_t address, uint8_t *data, size_t length, uint32_t timeout_us)
{
    return recover_after_timeout(
        i2c_read_timeout_us(NUNCHUK_I2C, address, data, length, false, timeout_us));
}

static void log_event(nunchuk_event_t event, const nunchuk_t *nunchuk)
{
    static const char *const stages[] = {
        [NUNCHUK_DETECT] = "detect", [NUNCHUK_INITIALIZE] = "init",
        [NUNCHUK_REQUEST] = "request", [NUNCHUK_READ] = "read",
    };
    char line[128];
    switch (event) {
    case NUNCHUK_DETECTED:
        puts("detected addr=0x52 (F0 55 ACK)");
        break;
    case NUNCHUK_INITIALIZED:
        puts("initialized (FB 00 ACK)");
        break;
    case NUNCHUK_FIRST_FRAME:
        puts("first_frame input=valid");
        break;
    case NUNCHUK_FAILED:
        snprintf(line, sizeof line, "error stage=%s result=%d input=invalid retry_ms=%u",
                 stages[nunchuk->failed_phase], nunchuk->last_error, NUNCHUK_RETRY_US / 1000u);
        puts(line);
        break;
    case NUNCHUK_NO_EVENT:
        break;
    }
}

static void log_input(const nunchuk_t *nunchuk)
{
    char line[72];
    snprintf(line, sizeof line, "input  X=%3u  Y=%3u  C=%u  Z=%u",
             (unsigned)nunchuk->x, (unsigned)nunchuk->y,
             (unsigned)nunchuk->c, (unsigned)nunchuk->z);
    puts(line);
}

static void log_stats(const nunchuk_t *nunchuk)
{
    const char *state = "waiting_for_frame";
    if (nunchuk->valid) {
        state = "active";
    } else if (nunchuk->phase == NUNCHUK_DETECT) {
        state = "disconnected";
    } else if (nunchuk->phase == NUNCHUK_INITIALIZE) {
        state = "initializing";
    }

    char line[384];
    snprintf(line, sizeof line,
             "stats state=%s input=%s i2c_hz=%u sdk_hz=%" PRIu32 " poll_ms=%u ready_us=%u"
             " detected=%" PRIu32 " initialized=%" PRIu32 " first_frames=%" PRIu32
             " success=%" PRIu32 " errors=%" PRIu32 " timeouts=%" PRIu32
             " i2c_us=%" PRIu32 " request_to_read_us=%" PRIu32 " sample_interval_us=%llu",
             state, nunchuk->valid ? "valid" : "invalid", NUNCHUK_I2C_HZ + 0u,
             actual_i2c_hz, NUNCHUK_POLL_US / 1000u, NUNCHUK_READY_US + 0u,
             nunchuk->detected, nunchuk->initialized, nunchuk->first_frames,
             nunchuk->success, nunchuk->errors, nunchuk->timeouts,
             nunchuk->valid ? nunchuk->i2c_us : 0,
             nunchuk->valid ? nunchuk->request_to_read_us : 0,
             (unsigned long long)(nunchuk->valid ? nunchuk->interval_us : 0));
    puts(line);
}

int main(void)
{
    bi_decl(bi_2pins_with_func(NUNCHUK_SDA, NUNCHUK_SCL, GPIO_FUNC_I2C));
    bi_decl(bi_program_feature("USB CDC output"));

    actual_i2c_hz = i2c_init(NUNCHUK_I2C, NUNCHUK_I2C_HZ);
    gpio_set_function(NUNCHUK_SDA, GPIO_FUNC_I2C);
    gpio_set_function(NUNCHUK_SCL, GPIO_FUNC_I2C);
    gpio_disable_pulls(NUNCHUK_SDA);
    gpio_disable_pulls(NUNCHUK_SCL);

    nunchuk_t nunchuk = {.due_us = time_us_64() + NUNCHUK_INIT_WAIT_US};
    const nunchuk_bus_t bus = {
        .now_us = time_us_64,
        .write = bus_write,
        .read = bus_read,
        .timeout_error = PICO_ERROR_TIMEOUT,
    };
    stdio_init_all();
    uint64_t next_input_us = 0;
    uint64_t next_stats_us = time_us_64() + STATS_LOG_US;

    while (true) {
        nunchuk_event_t event = nunchuk_step(&nunchuk, &bus, NUNCHUK_POLL_US);
        uint64_t wake_us = nunchuk.due_us;

        // Keep CDC work outside the measured request-to-read window.
        if (nunchuk.phase != NUNCHUK_READ) {
            uint64_t now_us = time_us_64();
            bool connected = stdio_usb_connected();
            if (connected) {
                log_event(event, &nunchuk);
            }
            if (nunchuk.valid && now_us >= next_input_us) {
                if (connected) {
                    log_input(&nunchuk);
                }
                next_input_us = now_us + INPUT_LOG_US;
            }
            if (now_us >= next_stats_us) {
                if (connected) {
                    log_stats(&nunchuk);
                }
                next_stats_us = now_us + STATS_LOG_US;
            }
            if (nunchuk.valid && next_input_us < wake_us) {
                wake_us = next_input_us;
            }
            if (next_stats_us < wake_us) {
                wake_us = next_stats_us;
            }
        }
        sleep_until(from_us_since_boot(wake_us));
    }
}
