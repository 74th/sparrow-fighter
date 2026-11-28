#include "nunchuk.h"

static nunchuk_event_t fail(nunchuk_t *nunchuk, const nunchuk_bus_t *bus, int result,
                            uint64_t finished_us)
{
    nunchuk->valid = false;
    nunchuk->errors++;
    nunchuk->timeouts += result == bus->timeout_error;
    nunchuk->failed_phase = nunchuk->phase;
    nunchuk->last_error = result;
    nunchuk->phase = NUNCHUK_DETECT;
    nunchuk->due_us = finished_us + NUNCHUK_RETRY_US;
    return NUNCHUK_FAILED;
}

nunchuk_event_t nunchuk_step(nunchuk_t *nunchuk, const nunchuk_bus_t *bus, uint32_t poll_us)
{
    static const uint8_t detect[] = {0xf0, 0x55};
    static const uint8_t initialize[] = {0xfb, 0x00};
    static const uint8_t request[] = {0x00};
    const uint8_t *commands[] = {detect, initialize, request};
    const size_t lengths[] = {sizeof detect, sizeof initialize, sizeof request};
    uint8_t frame[8];
    uint64_t started_us = bus->now_us();

    if (started_us < nunchuk->due_us) {
        return NUNCHUK_NO_EVENT;
    }

    size_t length = nunchuk->phase == NUNCHUK_READ ? sizeof frame : lengths[nunchuk->phase];
    int result = nunchuk->phase == NUNCHUK_READ
        ? bus->read(NUNCHUK_ADDRESS, frame, length, NUNCHUK_TRANSFER_TIMEOUT_US)
        : bus->write(NUNCHUK_ADDRESS, commands[nunchuk->phase], length, NUNCHUK_TRANSFER_TIMEOUT_US);
    uint64_t finished_us = bus->now_us();
    if (result != (int)length) {
        return fail(nunchuk, bus, result, finished_us);
    }

    switch (nunchuk->phase) {
    case NUNCHUK_DETECT:
        nunchuk->detected++;
        nunchuk->phase = NUNCHUK_INITIALIZE;
        nunchuk->due_us = finished_us + NUNCHUK_INIT_WAIT_US;
        return NUNCHUK_DETECTED;
    case NUNCHUK_INITIALIZE:
        nunchuk->initialized++;
        nunchuk->phase = NUNCHUK_REQUEST;
        nunchuk->due_us = finished_us;
        return NUNCHUK_INITIALIZED;
    case NUNCHUK_REQUEST:
        nunchuk->request_us = started_us;
        nunchuk->i2c_us = (uint32_t)(finished_us - started_us);
        nunchuk->phase = NUNCHUK_READ;
        nunchuk->due_us = finished_us + NUNCHUK_READY_US;
        return NUNCHUK_NO_EVENT;
    case NUNCHUK_READ: {
        bool first_frame = !nunchuk->valid;
        nunchuk->x = frame[0];
        nunchuk->y = frame[1];
        nunchuk->c = (frame[5] & 0x02) == 0;
        nunchuk->z = (frame[5] & 0x01) == 0;
        nunchuk->i2c_us += (uint32_t)(finished_us - started_us);
        nunchuk->request_to_read_us = (uint32_t)(finished_us - nunchuk->request_us);
        nunchuk->interval_us = first_frame ? 0 : finished_us - nunchuk->last_sample_us;
        nunchuk->last_sample_us = finished_us;
        nunchuk->valid = true;
        nunchuk->success++;
        nunchuk->first_frames += first_frame;
        nunchuk->phase = NUNCHUK_REQUEST;
        nunchuk->due_us = nunchuk->request_us + poll_us;
        return first_frame ? NUNCHUK_FIRST_FRAME : NUNCHUK_NO_EVENT;
    }
    }
    return NUNCHUK_NO_EVENT;
}
