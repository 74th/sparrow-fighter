# Tasks

## 1. Calibration and storage

- [x] 1.1 Implement validated per-axis configuration and legacy record migration; verify defaults, old records and power-loss tests.
- [x] 1.2 Implement calibrated mapping in both gamepad modes; test default equivalence, endpoints, thresholds and invalid samples.

## 2. Protocol and browser

- [x] 2.1 Add versioned live raw sample command; test valid and disconnected responses and protocol compatibility.
- [x] 2.2 Add independent axis settings and live draft preview; verify serialization, validation, preview and disconnect handling with automated browser tests.

## 3. Integration

- [x] 3.1 Document calibration and recovery; run firmware build, host and browser tests.
- [x] 3.2 Verify calibration and preview against a connected Nunchuk on Windows hardware.
