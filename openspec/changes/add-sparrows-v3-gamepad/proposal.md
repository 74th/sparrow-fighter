# Proposal

## Why

The Nunchuk works on SparrowS v3 CH10; a standalone gamepad now lets the existing split board provide usable combined input.

## What Changes

- Add a separate USB HID gamepad firmware target with fixed mapping, debounce and neutral SOCD.
- Read the existing left matrix, right controller, and Nunchuk on the shared bus; retain the CDC test target.
- Document building, mapping, timing limitations and hardware checks.

## Capabilities

### New Capabilities
- `sparrows-v3-gamepad`: Combined matrix and Nunchuk input reported as a standard USB HID gamepad.

### Modified Capabilities

None.

## Impact

RP2040 firmware, TinyUSB descriptors, build, host tests and documentation; existing right firmware is unchanged.
