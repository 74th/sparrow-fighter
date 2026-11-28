# Spec Delta

## Purpose

Provide a standard gamepad from the existing SparrowS v3 split board and optional Nunchuk.

## ADDED Requirements

### Requirement: Combined gamepad input
The firmware SHALL expose a standard USB HID gamepad with a 1 ms interrupt endpoint and a documented fixed mapping of debounced matrix inputs and Nunchuk stick and buttons.

#### Scenario: Combined inputs
- **WHEN** mapped switches and Nunchuk controls are operated together
- **THEN** their corresponding gamepad controls are reported together.

### Requirement: Neutral directional conflicts
The firmware SHALL neutralize simultaneously pressed opposite D-pad directions.

#### Scenario: Opposites
- **WHEN** both horizontal or both vertical directions are pressed
- **THEN** that D-pad axis is neutral.

### Requirement: Missing peripherals
The firmware SHALL continue reporting available inputs when the right controller or Nunchuk is missing, and clear the missing peripheral's inputs.

#### Scenario: Peripheral removed
- **WHEN** communication with a peripheral fails
- **THEN** its inputs become neutral and the firmware retries communication.

### Requirement: Existing diagnostic firmware
The existing Nunchuk CDC diagnostic firmware SHALL remain independently buildable.

#### Scenario: Diagnostic build
- **WHEN** the existing CDC target is built
- **THEN** its UF2 is produced without requiring the gamepad target.
