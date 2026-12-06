#ifndef CONFIG_H
#define CONFIG_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CFG_PROFILES 4
#define CFG_NAME_LEN 24
#define CFG_MATRIX_ROWS 5
#define CFG_MATRIX_COLS 14
#define CFG_MATRIX_CELLS (CFG_MATRIX_ROWS * CFG_MATRIX_COLS)
#define CFG_INPUT_NUNCHUK_C CFG_MATRIX_CELLS
#define CFG_INPUT_NUNCHUK_Z (CFG_MATRIX_CELLS + 1)
#define CFG_INPUTS (CFG_MATRIX_CELLS + 2)

/* An input maps to a set of outputs: a 24-bit mask stored as 3 bytes (LE). */
#define ACT_NONE 0u
#define ACT_UP (1u << 0)
#define ACT_DOWN (1u << 1)
#define ACT_LEFT (1u << 2)
#define ACT_RIGHT (1u << 3)
#define ACT_BUTTON_BASE 4
#define ACT_BUTTON_COUNT 16
#define ACT_BUTTON(n) (1u << (ACT_BUTTON_BASE + (n))) /* n 0-based: button n+1 */
#define ACT_VALID_MASK 0x0fffffu /* bits 20-23 are reserved */
#define KEY_NONE 0xffu
#define GAMEPAD_MODE_HID 0u
#define GAMEPAD_MODE_XINPUT 1u

typedef struct {
  char name[CFG_NAME_LEN];
  uint8_t color[3]; /* RGB shown on the board LED */
  uint8_t action[CFG_INPUTS * 3];
} cfg_profile_t;

typedef struct {
  uint8_t min, center, max, deadzone, saturation;
} cfg_axis_t;

/* Serialized byte-for-byte as the protocol blob and the flash payload. */
typedef struct {
  uint8_t active;
  /* Fixed profile-switch keys, shared by all profiles (input index or
   * KEY_NONE). They produce no gamepad output: their action must be 0. */
  uint8_t next_key, prev_key;
  uint8_t gamepad_mode; /* zero in protocol-v2 records: HID */
  cfg_profile_t profile[CFG_PROFILES];
  cfg_axis_t axis[2]; /* X, Y; raw input and percentage thresholds */
} cfg_t;
#define CFG_BLOB_SIZE sizeof(cfg_t)
_Static_assert(sizeof(cfg_t) == 4 + CFG_PROFILES * (CFG_NAME_LEN + 3 + CFG_INPUTS * 3) + 10,
               "cfg_t must be packed without padding");
_Static_assert(sizeof(cfg_t) == 986, "protocol blob size");

static inline uint32_t cfg_action(const cfg_profile_t *p, unsigned input) {
  const uint8_t *a = &p->action[input * 3];
  return a[0] | (uint32_t)a[1] << 8 | (uint32_t)a[2] << 16;
}
static inline void cfg_set_action(cfg_profile_t *p, unsigned input, uint32_t m) {
  uint8_t *a = &p->action[input * 3];
  a[0] = (uint8_t)m; a[1] = (uint8_t)(m >> 8); a[2] = (uint8_t)(m >> 16);
}

uint32_t cfg_crc32(const void *data, size_t length);
void cfg_default(cfg_t *cfg);
/* True if (row,col) has a physical key in QMK rev3. */
bool cfg_cell_exists(unsigned row, unsigned col);
bool cfg_action_valid(uint32_t action);
bool cfg_name_valid(const char name[CFG_NAME_LEN]);
/* Full validation of a blob; the blob must be CFG_BLOB_SIZE bytes. */
bool cfg_validate(const cfg_t *cfg);
#endif
