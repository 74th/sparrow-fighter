# Proposal

## Why

The gamepad mapping is fixed in firmware, so changing a key requires rebuilding. A browser configurator lets players keep several named key mappings on the device and switch between them.

## What Changes

- Add a versioned vendor-defined HID configuration interface to the gamepad firmware, next to the unchanged gamepad collection.
- Make the matrix-to-gamepad mapping data-driven: four named profiles, each assigning every physical position and Nunchuk C/Z to a D-pad direction, a button, or nothing. The default reproduces the existing fixed layout.
- Persist names, mappings and the active profile in the last 8 KiB of RP2040 flash using a power-loss-safe two-sector record log; reserve that region in the linker script.
- Add a static Japanese WebHID configurator under `web/` (Chrome/Edge, no server, no runtime dependencies) showing the SparrowS v3 physical layout.
- Add host tests for the protocol, storage recovery and mapping, plus Node tests with a mock device.

Out of scope: SOCD options, macros, calibration, stick remapping, firmware update, JSON import/export, deployment and GitHub Pages configuration.

## Capabilities

### New Capabilities
- `webhid-configurator`: Profile-based key mapping stored on the device and edited from a browser.

### Modified Capabilities

None. `sparrows-v3-gamepad` is still an unarchived change delta, not a main spec, so it is neither modified nor archived here; its fixed-mapping, neutral-SOCD and missing-peripheral requirements remain true for the default profile and are covered by regression tests.

## Impact

RP2040 firmware, USB descriptors (second HID interface), linker flash size, host tests, new `web/` site and documentation. The right-hand CH32V003 firmware and the CDC diagnostic build are unchanged.
