# Design

## Profiles and mapping

`config_t` holds `active` and 4 profiles. A profile is a 24-byte NUL-padded UTF-8 name and 72 action bytes: 70 matrix cells (`row * 14 + col`, same 0-based coordinates as QMK rev3) followed by Nunchuk C and Z. Action codes: `0` none, `1..4` D-pad up/down/left/right, `0x10..0x1f` buttons 1–16. Cells with no physical key in rev3 `keyboard.json` must be `0`; the mask is generated from that file (`tools/gen_layout.py`) so the web layout and the firmware agree. The default profile equals the previous fixed map (D-pad at (1,2),(2,1),(2,2),(2,3); buttons 1–12 at (0,8..13),(1,8..13); C/Z = buttons 13/14). Opposite D-pad directions stay neutral; the stick is unchanged. Missing Nunchuk clears C/Z as before, so keyboard-only use works.

## USB

A second HID interface (instance 1) with a vendor usage page `0xFF5F`, usage 1, 64-byte input and output reports without report IDs, interrupt IN and OUT endpoints. The gamepad collection and its IDs are unchanged. WebHID's chooser (`requestDevice`) with a vendor-ID/product-ID/usage filter provides authorization; Chrome never exposes anything without a user gesture.

## Protocol v1

Request `[cmd, seq, args…]`, response `[cmd, seq, status, payload…]`, always 64 bytes, one response per request. Commands: `HELLO` (version, limits, storage state, active, revision), `READ(off,len)`, `BEGIN(expected_revision)` (reset staging), `WRITE(off,len,data)` (sequential only), `COMMIT(expected_revision, len, crc32)`, `SET_ACTIVE(expected_revision, i)`.

**Optimistic guard.** The revision is the flash record sequence (0 = defaults) and increases on every persisted change. `BEGIN`, `COMMIT` and `SET_ACTIVE` carry the revision the browser last read; a mismatch returns `STALE` and changes nothing, so a second tab or an outdated page cannot silently overwrite a newer save. After a successful save the browser adopts the new revision from the response; on `STALE` it offers to reload from the device. The configuration blob is 388 bytes, read/written in ≤48-byte chunks. All lengths and offsets are bounds-checked; unknown commands, versions or states return error status. `COMMIT` validates length, CRC-32, names (valid UTF-8, no control chars, terminated), action codes and the position mask, then writes flash; only after flash succeeds is the live config replaced and the response `OK` sent. The browser then re-reads and compares before showing "saved".

## Storage

The last two 4 KiB sectors hold 512-byte records (magic, version, size, sequence, blob, CRC-32); 8 per sector, append-only. Boot picks the valid record with the highest sequence. A torn or corrupt record is ignored, leaving the previous record. When a sector fills, the other sector is erased and writing continues there; the full sector holds the newest valid record until then, so power loss during erase loses nothing. Non-blank invalid slots are skipped. With no valid record, defaults are used and reported as `default` / `recovered`. Logic is isolated in `config_store.c` over a flash-ops interface so host tests inject power loss at every byte.

## Flash safety

Erase/program use `flash_safe_execute` (XIP is off while it runs, interrupts are disabled; only core 0 is used, so `PICO_FLASH_ASSUME_CORE1_SAFE=1`). Writes run from the main loop, never inside a USB callback. USB input stalls for roughly erase time (≈50 ms) once per 8 saves and ≈1–2 ms per save. The linker flash region is shrunk by 8 KiB (`PICO_FLASH_SIZE_BYTES` expression) and firmware refuses to save if the image would overlap.

## Browser

Plain ES modules, no build step, relative URLs only (works under `/sparrow-fighter/`). `protocol.js` is DOM-free and tested in Node with a mock device. UI states: 未接続, 接続済み, 未保存の変更, 保存済み, 切断. Physical layout rendered from the generated layout data as keyboard-focusable buttons.
