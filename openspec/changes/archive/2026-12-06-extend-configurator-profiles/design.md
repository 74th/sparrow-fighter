# Design

## Mapping model
Each of the 72 inputs (70 matrix cells + Nunchuk C/Z) holds a 24-bit mask (3 bytes, little-endian): bits 0–3 up/down/left/right, bits 4–19 buttons 1–16, bits 20–23 must be 0. Cells without a physical key must be 0. Opposite directions still resolve to neutral. A profile is `name[24]`, `color[3]`, `action[72*3]` = 243 bytes; `cfg_t` = 4 + 4*243 = 976 bytes.

## Profile switch
`cfg_t` carries two shared input indices `next_key` / `prev_key` (0xFF = none, formerly reserved bytes; the blob size is unchanged). They must be distinct, existing inputs, and every profile must keep their action at 0, so a switch key means the same in every profile and cannot strand the user in a profile. A press is the rising edge of the debounced input. The running profile is RAM only; `SET_ACTIVE` sets both the saved and running profile; `COMMIT` leaves the running profile unchanged. `HELLO` returns the running profile so the page can show it (polled once a second).

## LED
A 4-instruction PIO WS2812 program on GP10 (800 kHz, GRB), one LED (`SPARROW_LED_COUNT`). Channels are scaled to the QMK `max_brightness` 185/255. The colour is re-applied whenever the running profile or its colour changes, outside USB callbacks.

## Storage and migration
Record = 1 KiB (4 per sector). Version 2 records hold the 976-byte blob. Version 1 records (512-byte stride, 388-byte blob, one action byte per input) remain readable: actions are converted to masks and colours default per profile. New records are appended at the first blank 1 KiB slot after the newest record (v1 or v2), with a higher sequence number, so power-loss guarantees are unchanged.

## Protocol v2
As v1, with a 976-byte blob and `HELLO[17]` = running profile. Version mismatch is reported by the page as a request to update firmware or page.

## Layout
`tools/gen_layout.py` parses the VIA/KLE geometry (x, y, w, r, rx, ry) from `via.json`, cross-checks the matrix against `keyboard.json`, and writes `web/layout.js` (with rotation and extents) and the validity mask. Keys are positioned in CSS units with `transform: rotate()` about the KLE origin.

## XInput assessment (not implemented here)
Feasible as a separate change. Windows binds XInput by interface class (0xFF / subclass 0x5D / protocol 0x01) with a 20-byte report, so no driver is needed there, and the vendor-defined configuration interface is unaffected. Costs: a custom TinyUSB application class driver, mapping the 16 buttons/D-pad/stick to the Xbox 360 layout (A/B/X/Y, bumpers, triggers, stick clicks, Start/Back), and a way to choose HID or XInput (build target or a stored setting), because macOS and many Linux games rely on the plain HID gamepad and cannot use XInput. It can only be verified on Windows hardware.

## XInput follow-up
If XInput is added, the HID/XInput choice only needs to work on Windows and may be made from the web page.
