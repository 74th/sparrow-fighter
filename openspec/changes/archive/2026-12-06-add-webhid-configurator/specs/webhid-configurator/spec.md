# Spec Delta

## Purpose

Configure key mapping and named profiles of the SparrowS v3 gamepad from a browser, persisted on the device.

## ADDED Requirements

### Requirement: Profile-based mapping
The firmware SHALL provide four named profiles that assign each physical key and Nunchuk C/Z to a D-pad direction, a button, or nothing, and SHALL report the active profile; the default profile SHALL reproduce the previous fixed layout.

#### Scenario: Defaults
- **WHEN** no valid configuration is stored
- **THEN** the active profile maps keys exactly as the fixed layout and works without a Nunchuk.

### Requirement: Safe persistence
The firmware SHALL persist names, mappings and the active profile in flash so that a reset or power loss during a save leaves the previous valid configuration, and SHALL reject invalid data without changing it.

#### Scenario: Interrupted save
- **WHEN** power is lost at any point while saving
- **THEN** the next boot uses either the complete old or the complete new configuration.

### Requirement: Versioned vendor protocol
The firmware SHALL expose a separate vendor-defined HID interface with a versioned, bounds-checked request/response protocol, leaving the gamepad collection unchanged.

#### Scenario: Malformed request
- **WHEN** an out-of-range offset, length, index or unknown command is received
- **THEN** an error status is returned and no state changes.

### Requirement: Browser configurator
A static Japanese page SHALL connect through the WebHID chooser, show the physical layout, edit mappings and names, switch the active profile, and show connected, unsaved, saved and disconnected states, confirming saves by reading back.

#### Scenario: Save
- **WHEN** the user saves
- **THEN** the page reports saved only after device acknowledgement and matching read-back.

### Requirement: Stale write protection
The firmware SHALL reject begin, commit and active-profile requests whose expected revision differs from the stored revision.

#### Scenario: Two tabs
- **WHEN** a page saves using a revision older than the device's
- **THEN** the device returns a stale status, keeps its configuration, and the page offers to reload.
