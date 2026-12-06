# Spec Delta

## MODIFIED Requirements

### Requirement: Versioned vendor protocol
The firmware SHALL expose a separate vendor-defined HID interface with a versioned, bounds-checked request/response protocol in both HID and XInput gamepad modes.

#### Scenario: Malformed request
- **WHEN** an out-of-range offset, length, index or unknown command is received
- **THEN** an error status is returned and no state changes.
