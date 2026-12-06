# Proposal

## Why

Hardware testing of the WebHID configurator showed it works, and surfaced four wishes: switch profiles from the board itself, give each profile an RGB LED colour, see the real SparrowS v3 key layout, and map several outputs to one key.

## What Changes

- Each input maps to a **set** of outputs (D-pad directions, buttons 1–16) instead of a single action.
- Two fixed **profile-switch keys** (next / previous), shared by all profiles and producing no gamepad output, switch the running profile on a key press. The switch is volatile; the saved active profile is still the boot profile.
- Each profile stores an RGB colour shown on the board's WS2812 LED (GP10 in QMK rev3); it follows the running profile.
- The browser draws the real layout (key widths, column stagger, rotated thumb keys) from the QMK VIA definition, and polls the running profile.
- Protocol v2, configuration blob 976 bytes, flash records 1 KiB. Existing v1 records are read and migrated on the next save.

Out of scope: XInput (assessed separately), SOCD, macros, calibration, persistent runtime switching.

## Capabilities

### New Capabilities
None.

### Modified Capabilities
None. `webhid-configurator` is still an unarchived change delta, so this change adds a delta against it and does not archive it.

## Impact

Firmware config model, flash store, protocol, WS2812 driver (PIO), web UI and tests. Boards running v1 firmware need the new UF2 with the new page.
