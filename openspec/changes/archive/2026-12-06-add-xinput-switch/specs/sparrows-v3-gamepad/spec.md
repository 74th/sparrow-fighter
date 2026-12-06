# Spec Delta

## MODIFIED Requirements

### Requirement: Combined gamepad input
The firmware SHALL expose a USB HID or XInput gamepad with a documented mapping of debounced matrix inputs and Nunchuk stick and buttons.

#### Scenario: Combined inputs
- **WHEN** mapped switches and Nunchuk controls are operated together
- **THEN** their corresponding gamepad controls are reported together.
