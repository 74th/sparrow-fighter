# Proposal

## Why

Windows games using XInput cannot use the current HID-only gamepad directly. The existing configurator also displays generic button numbers instead of the Xbox controls users configure.

## What Changes

- Add selectable HID and XInput gamepad modes while retaining the WebHID configuration interface.
- Persist the mode and apply it on USB re-enumeration; default new installations to XInput while preserving saved modes and legacy profiles.
- Show XInput button names and their mappings in the configurator when XInput is selected.
- Verify reports, persistence, mode changes, and Windows hardware recognition.

## Capabilities

### New Capabilities

- `gamepad-mode`: HID and XInput presentation, persistent selection, and configuration UI.

### Modified Capabilities

- `sparrows-v3-gamepad`: Support the selectable XInput presentation alongside HID.
- `webhid-configurator`: Keep the configuration interface available in either gamepad mode.

## Impact

Firmware USB descriptors and TinyUSB driver, persistent configuration, WebHID protocol and configurator, tests, and user documentation.
