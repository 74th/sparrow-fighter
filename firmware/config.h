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

/* Action codes. */
#define ACT_NONE 0
#define ACT_UP 1
#define ACT_DOWN 2
#define ACT_LEFT 3
#define ACT_RIGHT 4
#define ACT_BUTTON_BASE 0x10
#define ACT_BUTTON_COUNT 16
#define ACT_BUTTON(n) (ACT_BUTTON_BASE + (n)) /* n is 0-based: button n+1 */

typedef struct {
  char name[CFG_NAME_LEN];
  uint8_t action[CFG_INPUTS];
} cfg_profile_t;

/* Serialized byte-for-byte as the protocol blob and the flash payload. */
typedef struct {
  uint8_t active;
  uint8_t reserved[3];
  cfg_profile_t profile[CFG_PROFILES];
} cfg_t;
#define CFG_BLOB_SIZE sizeof(cfg_t)
_Static_assert(sizeof(cfg_t) == 4 + CFG_PROFILES * (CFG_NAME_LEN + CFG_INPUTS),
               "cfg_t must be packed without padding");

uint32_t cfg_crc32(const void *data, size_t length);
void cfg_default(cfg_t *cfg);
/* True if (row,col) has a physical key in QMK rev3. */
bool cfg_cell_exists(unsigned row, unsigned col);
bool cfg_action_valid(uint8_t action);
bool cfg_name_valid(const char name[CFG_NAME_LEN]);
/* Full validation of a blob; the blob must be CFG_BLOB_SIZE bytes. */
bool cfg_validate(const cfg_t *cfg);
#endif
