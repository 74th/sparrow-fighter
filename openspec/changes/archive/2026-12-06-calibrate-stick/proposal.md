# Proposal

## Why

Nunchuk stick centers and travel vary by device; a fixed center and full raw range can cause drift or prevent full output. Users need to tune the response and see its effect.

## What Changes

- Persist independent X and Y center, negative/positive input limits, deadzone and saturation percentages.
- Apply the calibration to HID and XInput stick output without changing key mappings or mode selection.
- Provide a browser editor and live test showing raw stick values and calibrated output before saving.
- Migrate existing settings without losing profiles and validate calibration bounds.

## Capabilities

### New Capabilities

- `stick-calibration`: Per-axis response calibration and live browser feedback.

### Modified Capabilities

None.

## Impact

Configuration serialization, flash record migration, USB configuration protocol, gamepad mapping, browser UI and tests.
