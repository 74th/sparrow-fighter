# Design

## Context

The v2 flash record stores a 976-byte config in a 1024-byte journal record. The protocol is v3. The Nunchuk supplies unsigned 8-bit X and Y, while existing HID output clamps raw displacement around 128 to ±127, with inverted Y.

## Goals / Non-Goals

**Goals:** Persist one calibration shared across profiles; preview draft settings with live raw samples; retain old settings on upgrade and interrupted writes.

**Non-Goals:** Automatic mechanical calibration, per-profile calibration, and new Nunchuk hardware support.

## Decisions

- Store five bytes per axis: minimum, center, maximum (raw 0–255), deadzone and saturation (integer percent). Validate min < center < max and 0 <= deadzone < saturation <= 100. Each side uses its own range around center; saturation 100 means full output at the measured endpoint.
- Scale each side independently to 0–100 percent of travel, remove deadzone, linearly rescale to full output at saturation, and clamp; invert Y as before. Defaults are 43/128/213 (XInput-equivalent -21930/21930), 10% deadzone and 100% saturation for both axes.
- Extend the config to 986 bytes and version the flash record, still fitting in the existing 1024-byte record. Read v1 and v2 records with their old size and CRC, copy their fields, and append defaults; write new records transactionally. Increase the wire protocol version so an old page cannot overwrite new fields.
- Expose a read-only live sample command reporting validity and raw X/Y, handled in the main loop, and use the same documented mapping in browser JavaScript for a draft preview. A missing sample must not appear as active zero input.
- Show live values in both the 0–255 Nunchuk input units and signed XInput units, and allow negative and positive input limits to be entered separately. This exposes incomplete physical travel such as -25000 to +22000 and lets the endpoints map to full output.
- Preserve the existing active mode and profile across migration. Saved calibration takes effect on the next sample after successful save; drafts never change device output.

## Risks / Trade-offs

- [Migration or interrupted writes lose calibration or profiles] → Test old records and exhaustive journal interruption scenarios.
- [Browser preview differs from device rounding] → Test shared boundary vectors in C and JavaScript.
- [Live polling interferes with saves] → Reuse serialized request queue and stop polling on disconnect.
