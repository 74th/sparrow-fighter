# stick-calibration Specification

## Purpose

Let players compensate for variation in the connected Nunchuk stick and inspect its calibrated response.

## Requirements

### Requirement: Per-axis calibration
The device SHALL store separate X and Y stick center, minimum and maximum raw inputs and deadzone and saturation percentages.

#### Scenario: Default settings
- **WHEN** a device has no saved calibration
- **THEN** both axes use input limits -21930 and 21930, a 10 percent deadzone, and 100 percent saturation.

#### Scenario: Invalid limits
- **WHEN** limits do not surround the center or deadzone is not below saturation
- **THEN** the configuration is rejected without changing saved settings.

#### Scenario: Existing settings
- **WHEN** firmware reads a configuration saved before stick calibration existed
- **THEN** profiles and gamepad mode are retained and the default calibration is applied.

### Requirement: Calibrated gamepad output
The firmware SHALL map each axis from its calibrated input range through the deadzone and saturation thresholds to gamepad output in either gamepad mode.

#### Scenario: Deadzone and saturation
- **WHEN** the stick is within the deadzone
- **THEN** the corresponding axis is neutral; beyond the saturation threshold it reaches full output.

#### Scenario: Missing Nunchuk
- **WHEN** the Nunchuk is disconnected
- **THEN** both stick axes are neutral.

### Requirement: Browser live test
The configurator SHALL allow editing the calibration and show live raw and calibrated values before saving.

#### Scenario: Preview
- **WHEN** the user changes an unsaved calibration and moves the stick
- **THEN** the preview reflects the unsaved values while the gamepad keeps using saved calibration.

#### Scenario: Device disconnected
- **WHEN** no valid Nunchuk sample is available
- **THEN** the browser indicates the stick is disconnected rather than showing stale data.
