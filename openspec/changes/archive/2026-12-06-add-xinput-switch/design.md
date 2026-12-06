# Design

## Context

The v2 configuration has a reserved byte and a vendor HID interface. The gamepad currently has a separate HID interface. Existing flash records must stay readable and switching must not strand the configuration interface.

## Goals / Non-Goals

**Goals:** Preserve profiles and expose one gamepad interface plus the vendor HID configurator in either mode.

**Non-Goals:** Console compatibility, force feedback, or changing existing HID button assignments.

## Decisions

- Use the previously zero reserved configuration byte for the persistent mode (zero HID, one XInput). Change protocol version to prevent older configurators from silently clearing the mode. Existing records migrate to HID without rewriting profile data.
- Save the choice with the normal transactional commit and apply it after reconnect/restart, so the commit response is delivered before USB re-enumeration. Initialize the configuration before USB descriptors are requested. Keep a HID configuration interface in both modes and account for its changed TinyUSB instance index.
- Use a dedicated TinyUSB application class for the XInput interface and provide the XUSB compatible ID descriptor where needed for Windows driver binding. USB class codes alone are insufficient evidence of automatic binding. Distinct product IDs prevent stale driver associations when switching.
- Map buttons 1–16 to A, B, X, Y, LB, RB, Back, Start, left stick, right stick, LT, RT, Guide and remaining unsupported slots; digital triggers use full scale. Preserve D-pad and scale the existing stick axes. Show explicit labels and identify unsupported slots rather than implying all 16 map to Xbox controls.
- Default blank or recovered configuration to XInput, retain saved mode selections, and migrate legacy records without a mode to HID. Use the existing WebHID configuration protocol in either mode. Reflashing the previous UF2 recovers HID but a newer configuration record may require migration care.

## Risks / Trade-offs

- [Windows driver binding varies with USB identity] → Test actual enumeration and XInputGetState on Windows; do not claim support until verified.
- [Changing mode affects device discovery] → Preserve the vendor HID usage and provide reconnection guidance.
- [Power loss while saving] → Reuse the existing atomic journal and tests.
