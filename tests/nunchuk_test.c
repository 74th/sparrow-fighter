#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "nunchuk.h"

enum { POLL_US = 5000, NACK = -1, TIMEOUT = -2 };

typedef struct {
    bool read;
    size_t length;
    uint8_t bytes[8];
    int result;
    uint32_t duration_us;
} transfer_t;

static uint64_t clock_us;
static const transfer_t *expected_transfer;

static uint64_t now_us(void)
{
    return clock_us;
}

static const transfer_t *transfer(bool read, uint8_t address, size_t length, uint32_t timeout_us)
{
    assert(expected_transfer);
    const transfer_t *expected = expected_transfer;
    expected_transfer = NULL;
    assert(expected->read == read);
    assert(address == 0x52);
    assert(length == expected->length);
    assert(timeout_us == 2000);
    clock_us += expected->duration_us;
    return expected;
}

static int write_bus(uint8_t address, const uint8_t *bytes, size_t length, uint32_t timeout_us)
{
    const transfer_t *expected = transfer(false, address, length, timeout_us);
    assert(memcmp(bytes, expected->bytes, length) == 0);
    return expected->result;
}

static int read_bus(uint8_t address, uint8_t *bytes, size_t length, uint32_t timeout_us)
{
    const transfer_t *expected = transfer(true, address, length, timeout_us);
    if (expected->result > 0) {
        memcpy(bytes, expected->bytes, (size_t)expected->result);
    }
    return expected->result;
}

static void step_with_poll(nunchuk_t *nunchuk, uint64_t at_us, transfer_t expected,
                           nunchuk_event_t event, uint32_t poll_us)
{
    static const nunchuk_bus_t bus = {now_us, write_bus, read_bus, TIMEOUT};
    assert(at_us >= clock_us);
    if (at_us > clock_us) {
        clock_us = at_us - 1;
        assert(nunchuk_step(nunchuk, &bus, poll_us) == NUNCHUK_NO_EVENT);
    }
    clock_us = at_us;
    expected_transfer = &expected;
    assert(nunchuk_step(nunchuk, &bus, poll_us) == event);
    assert(!expected_transfer);
}

static void step(nunchuk_t *nunchuk, uint64_t at_us, transfer_t expected, nunchuk_event_t event)
{
    step_with_poll(nunchuk, at_us, expected, event, POLL_US);
}

static void test_frames(uint32_t write_us, uint32_t read_us, uint32_t poll_us)
{
    clock_us = 0;
    nunchuk_t nunchuk = {.due_us = NUNCHUK_INIT_WAIT_US};
    const transfer_t detect = {false, 2, {0xf0, 0x55}, 2, write_us};
    const transfer_t init = {false, 2, {0xfb, 0x00}, 2, write_us};
    const transfer_t request = {false, 1, {0x00}, 1, write_us};
    step(&nunchuk, 100000, detect, NUNCHUK_DETECTED);
    assert(!nunchuk.valid && nunchuk.detected == 1);
    step(&nunchuk, 200000 + write_us, init, NUNCHUK_INITIALIZED);
    assert(!nunchuk.valid && nunchuk.initialized == 1);

    const struct {
        uint8_t button_bits;
        bool c;
        bool z;
    } inputs[] = {{0x01, true, false}, {0x02, false, true}, {0x00, true, true}, {0x03, false, false}};

    for (size_t i = 0; i < sizeof inputs / sizeof inputs[0]; i++) {
        uint64_t started_us = 200000 + 2 * write_us + i * poll_us;
        bool first = i == 0;
        const transfer_t frame = {
            true, 8, {(uint8_t)(255 - i), (uint8_t)i, 0x12, 0x34, 0x56,
                      (uint8_t)(0xfc | inputs[i].button_bits), 0x78, 0x9a}, 8, read_us,
        };
        step_with_poll(&nunchuk, started_us, request, NUNCHUK_NO_EVENT, poll_us);
        step_with_poll(&nunchuk, started_us + write_us + 2000, frame,
                       first ? NUNCHUK_FIRST_FRAME : NUNCHUK_NO_EVENT, poll_us);
        assert(nunchuk.valid && nunchuk.success == i + 1 && nunchuk.first_frames == 1);
        assert(nunchuk.x == 255 - i && nunchuk.y == i);
        assert(nunchuk.c == inputs[i].c && nunchuk.z == inputs[i].z);
        assert(nunchuk.i2c_us == write_us + read_us);
        assert(nunchuk.request_to_read_us == write_us + 2000 + read_us);
        assert(nunchuk.interval_us == (first ? 0 : poll_us));
    }
    assert(nunchuk.errors == 0 && nunchuk.timeouts == 0);
}

static uint64_t first_frame(nunchuk_t *nunchuk, uint64_t detect_us)
{
    step(nunchuk, detect_us, (transfer_t){false, 2, {0xf0, 0x55}, 2, 300}, NUNCHUK_DETECTED);
    step(nunchuk, detect_us + 100300, (transfer_t){false, 2, {0xfb, 0x00}, 2, 300}, NUNCHUK_INITIALIZED);
    uint64_t request_us = detect_us + 100600;
    step(nunchuk, request_us, (transfer_t){false, 1, {0x00}, 1, 200}, NUNCHUK_NO_EVENT);
    step(nunchuk, request_us + 2200, (transfer_t){true, 8, {0x80, 0x7f}, 8, 850}, NUNCHUK_FIRST_FRAME);
    assert(nunchuk->valid && nunchuk->x == 0x80 && nunchuk->y == 0x7f);
    assert(nunchuk->interval_us == 0);
    return request_us;
}

static void test_recovery(void)
{
    clock_us = 0;
    nunchuk_t nunchuk = {.due_us = 100000};
    step(&nunchuk, 100000, (transfer_t){false, 2, {0xf0, 0x55}, NACK, 100}, NUNCHUK_FAILED);
    assert(!nunchuk.valid && nunchuk.errors == 1 && nunchuk.timeouts == 0);
    assert(nunchuk.failed_phase == NUNCHUK_DETECT && nunchuk.last_error == NACK);

    uint64_t request_us = first_frame(&nunchuk, 350100);
    uint64_t timed_out_us = request_us + POLL_US + 2200;
    step(&nunchuk, request_us + POLL_US, (transfer_t){false, 1, {0x00}, 1, 200}, NUNCHUK_NO_EVENT);
    step(&nunchuk, timed_out_us, (transfer_t){true, 8, {0}, TIMEOUT, 2000}, NUNCHUK_FAILED);
    assert(!nunchuk.valid && nunchuk.success == 1 && nunchuk.errors == 2 && nunchuk.timeouts == 1);
    assert(nunchuk.failed_phase == NUNCHUK_READ && nunchuk.last_error == TIMEOUT);

    request_us = first_frame(&nunchuk, timed_out_us + 252000);
    assert(nunchuk.success == 2 && nunchuk.first_frames == 2);
    step(&nunchuk, request_us + POLL_US, (transfer_t){false, 1, {0x00}, 1, 200}, NUNCHUK_NO_EVENT);
    step(&nunchuk, request_us + POLL_US + 2200, (transfer_t){true, 8, {0}, 5, 550}, NUNCHUK_FAILED);
    assert(!nunchuk.valid && nunchuk.success == 2 && nunchuk.errors == 3 && nunchuk.timeouts == 1);
    assert(nunchuk.failed_phase == NUNCHUK_READ && nunchuk.last_error == 5);
}

int main(void)
{
    test_frames(200, 850, POLL_US);
    test_frames(50, 225, POLL_US);
    test_frames(200, 850, 7000);
    test_recovery();
    puts("PASS: Nunchuk protocol, X/Y and all C/Z states, timing, and recovery");
    return 0;
}
