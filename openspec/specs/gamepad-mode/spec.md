# gamepad-mode Specification

## Purpose

Let players use the controller with Windows XInput games while retaining HID compatibility and WebHID configuration.

## Requirements

### Requirement: Persistent gamepad mode
The device SHALL support HID and XInput gamepad modes selected through the configurator and retained across restart.

#### Scenario: New configuration
- **WHEN** the device starts without a saved configuration
- **THEN** it uses XInput mode.

#### Scenario: Existing configuration
- **WHEN** firmware reads a configuration saved before mode selection was introduced
- **THEN** it retains the profiles and uses HID mode.

#### Scenario: Switching modes
- **WHEN** the user saves another mode and reconnects the device
- **THEN** the selected gamepad interface is presented and the configurator remains usable.

### Requirement: XInput gamepad output
In XInput mode the device SHALL expose a Windows-compatible gamepad and map configured direction, button and stick inputs to XInput controls.

#### Scenario: Configured input
- **WHEN** a configured input is pressed or released
- **THEN** the corresponding XInput controls reflect that state, including simultaneous outputs.

### Requirement: XInput control names
The configurator SHALL show the corresponding XInput control names when editing mappings in XInput mode.

#### Scenario: Mode selection
- **WHEN** the user chooses XInput mode in the editor
- **THEN** the available control names and current key labels identify the XInput mapping.
