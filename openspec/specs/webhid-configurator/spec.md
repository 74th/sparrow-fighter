# webhid-configurator Specification

## Purpose

Configure key mapping and named profiles of the SparrowS v3 gamepad from a browser, persisted on the device.

## Requirements

### Requirement: Profile-based mapping
The firmware SHALL provide four named profiles that assign each physical key and Nunchuk C/Z to any combination of D-pad directions and buttons, and SHALL report the active profile; the default profile SHALL reproduce the previous fixed layout.

#### Scenario: Defaults
- **WHEN** no valid configuration is stored
- **THEN** the active profile maps keys exactly as the fixed layout and works without a Nunchuk.

### Requirement: Safe persistence
The firmware SHALL persist names, mappings and the active profile in flash so that a reset or power loss during a save leaves the previous valid configuration, and SHALL reject invalid data without changing it.

#### Scenario: Interrupted save
- **WHEN** power is lost at any point while saving
- **THEN** the next boot uses either the complete old or the complete new configuration.

### Requirement: Versioned vendor protocol
The firmware SHALL expose a separate vendor-defined HID interface with a versioned, bounds-checked request/response protocol in both HID and XInput gamepad modes.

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

### Requirement: Multiple outputs per key
The firmware SHALL let one input produce any combination of D-pad directions and buttons 1–16.

#### Scenario: Combined output
- **WHEN** a key mapped to buttons 1 and 2 is pressed
- **THEN** both buttons are reported.

### Requirement: Board-side profile switching
The firmware SHALL switch the running profile on the press of one of two fixed keys (next, previous) that are shared by all profiles and produce no gamepad output, without writing flash, and the saved active profile SHALL remain the boot profile.

#### Scenario: Switch key
- **WHEN** the next-profile key is pressed
- **THEN** the following profile becomes active until power cycle or another switch.

### Requirement: Profile LED colour
Each profile SHALL store an RGB colour, and the board LED SHALL show the colour of the running profile.

#### Scenario: Switch recolours
- **WHEN** the running profile changes
- **THEN** the LED shows that profile's colour.

### Requirement: Layout fidelity
The configurator SHALL draw the physical SparrowS v3 layout including key widths, column stagger and rotated keys.

#### Scenario: Thumb keys
- **WHEN** the editor is shown
- **THEN** the thumb keys appear rotated at their physical positions.

### Requirement: Migration
The firmware SHALL read configuration records written by protocol v1 firmware and keep their mapping and names.

#### Scenario: Upgrade
- **WHEN** v2 firmware boots with only v1 records
- **THEN** the same names and mappings are active.
