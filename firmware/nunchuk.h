#ifndef NUNCHUK_H
#define NUNCHUK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    NUNCHUK_ADDRESS = 0x52,
    NUNCHUK_INIT_WAIT_US = 100000,
    NUNCHUK_READY_US = 2000,
    NUNCHUK_RETRY_US = 250000,
    NUNCHUK_TRANSFER_TIMEOUT_US = 2000,
};

typedef struct {
    uint64_t (*now_us)(void);
    int (*write)(uint8_t address, const uint8_t *bytes, size_t length, uint32_t timeout_us);
    int (*read)(uint8_t address, uint8_t *bytes, size_t length, uint32_t timeout_us);
    int timeout_error;
} nunchuk_bus_t;

typedef enum {
    NUNCHUK_DETECT,
    NUNCHUK_INITIALIZE,
    NUNCHUK_REQUEST,
    NUNCHUK_READ,
} nunchuk_phase_t;

typedef enum {
    NUNCHUK_NO_EVENT,
    NUNCHUK_DETECTED,
    NUNCHUK_INITIALIZED,
    NUNCHUK_FIRST_FRAME,
    NUNCHUK_FAILED,
} nunchuk_event_t;

typedef struct {
    nunchuk_phase_t phase;
    uint64_t due_us;
    uint64_t request_us;
    uint64_t last_sample_us;
    uint64_t interval_us;
    uint32_t i2c_us;
    uint32_t request_to_read_us;
    uint32_t detected;
    uint32_t initialized;
    uint32_t first_frames;
    uint32_t success;
    uint32_t errors;
    uint32_t timeouts;
    nunchuk_phase_t failed_phase;
    int last_error;
    bool valid;
    uint8_t x;
    uint8_t y;
    bool c;
    bool z;
} nunchuk_t;

nunchuk_event_t nunchuk_step(nunchuk_t *nunchuk, const nunchuk_bus_t *bus, uint32_t poll_us);

#endif
