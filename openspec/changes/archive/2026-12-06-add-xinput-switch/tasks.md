# Tasks

## 1. Persistent configuration

- [x] 1.1 Add mode persistence and protocol versioning with tests for old records, mode validation and transactional saves.
- [x] 1.2 Add configurator mode selection and accurate XInput labels; test serialization, editing and reconnect guidance.

## 2. USB gamepad

- [x] 2.1 Implement XInput report mapping and host tests for all buttons, directions and analog axes.
- [x] 2.2 Implement mode-specific USB interfaces and Windows driver binding while preserving WebHID; build both modes and test descriptor structure.

## 3. Integration

- [x] 3.1 Document mode switching and recovery; run firmware build and existing host and browser tests.
- [x] 3.2 On Windows hardware verify both modes, WebHID and XInputGetState button responses after switching and reconnecting.
