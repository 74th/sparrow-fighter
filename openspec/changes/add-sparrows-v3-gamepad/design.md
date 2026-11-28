# Design

## Context

QMK rev3 uses active-high columns GP2,3,4,5,6,8,9 and pulldown rows GP11–15, with 100 µs settling. It reads five rows at 0x20 register 0. Nunchuk 0x52 shares I2C0 GP0/1.

## Goals / Non-Goals

Use the existing right firmware and a separate CDC target. Profiles, calibration, XInput, macros and optimization are out of scope.

## Decisions

Run the proven 100 kHz bus and existing Nunchuk state machine; serialize short timeout-bounded transactions with USB service. Use a standard TinyUSB gamepad descriptor, a fixed mapping, and time-based debounce. Right read failure clears its input; retries continue. The fixed Nunchuk center is 128 and Y is inverted for HID. A 1 ms endpoint requests host polling but does not guarantee 1 ms input latency.

## Risks / Trade-offs

Blocking transfers and QMK's 700 µs total matrix settling prevent a 250 µs scan or guaranteed 1 ms latency. Physical hardware verification remains necessary. Faster scanning and bus speed require measurement before adoption.
