#include "config.h"
#include "layout_mask.h"
#include <string.h>

uint32_t cfg_crc32(const void *data, size_t length) {
  const uint8_t *p = data;
  uint32_t crc = 0xffffffffu;
  while (length--) {
    crc ^= *p++;
    for (int i = 0; i < 8; ++i)
      crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

bool cfg_cell_exists(unsigned row, unsigned col) {
  static const uint16_t masks[CFG_MATRIX_ROWS] = LAYOUT_ROW_MASKS;
  return row < CFG_MATRIX_ROWS && col < CFG_MATRIX_COLS &&
         (masks[row] >> col & 1u);
}

void cfg_default(cfg_t *cfg) {
  memset(cfg, 0, sizeof *cfg);
  cfg->gamepad_mode = GAMEPAD_MODE_XINPUT;
  for (unsigned i = 0; i < 2; ++i)
    cfg->axis[i] = (cfg_axis_t){43, 128, 213, 10, 100};
  cfg->next_key = 0; /* (0,0): next profile; shared by all profiles */
  cfg->prev_key = KEY_NONE;
  static const char *const names[CFG_PROFILES] = {"Default", "Profile 2",
                                                  "Profile 3", "Profile 4"};
  static const uint8_t colors[CFG_PROFILES][3] = {
      {0, 80, 255}, {0, 200, 60}, {255, 120, 0}, {220, 0, 160}};
  for (unsigned p = 0; p < CFG_PROFILES; ++p) {
    cfg_profile_t *f = &cfg->profile[p];
    strcpy(f->name, names[p]);
    memcpy(f->color, colors[p], 3);
    cfg_set_action(f, 1 * CFG_MATRIX_COLS + 3, ACT_UP);
    cfg_set_action(f, 2 * CFG_MATRIX_COLS + 2, ACT_LEFT);
    cfg_set_action(f, 2 * CFG_MATRIX_COLS + 3, ACT_DOWN);
    cfg_set_action(f, 2 * CFG_MATRIX_COLS + 4, ACT_RIGHT);
    static const struct { uint8_t row, col, button; } keys[] = {
        {0,11,12}, {0,12,6}, {0,13,7}, {1,9,2}, {1,10,3},
        {1,11,4}, {1,12,5}, {2,9,0}, {2,10,1}, {2,11,10},
        {2,12,11}, {3,12,8}, {3,13,9}, {4,5,4}, {4,6,10},
        {4,8,0}, {4,9,1}};
    for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; ++i)
      cfg_set_action(f, keys[i].row * CFG_MATRIX_COLS + keys[i].col,
                     ACT_BUTTON(keys[i].button));
    cfg_set_action(f, CFG_INPUT_NUNCHUK_C, ACT_BUTTON(4));
    cfg_set_action(f, CFG_INPUT_NUNCHUK_Z, ACT_BUTTON(10));
  }
}

bool cfg_action_valid(uint32_t a) { return (a & ~ACT_VALID_MASK) == 0; }

/* Non-empty, NUL-terminated within the field, NUL-padded, strict UTF-8
 * without control characters. */
bool cfg_name_valid(const char name[CFG_NAME_LEN]) {
  const uint8_t *s = (const uint8_t *)name;
  size_t n = 0;
  while (n < CFG_NAME_LEN && s[n])
    ++n;
  if (n == 0 || n == CFG_NAME_LEN)
    return false;
  for (size_t i = n; i < CFG_NAME_LEN; ++i)
    if (s[i])
      return false;
  for (size_t i = 0; i < n;) {
    uint8_t c = s[i];
    unsigned extra;
    uint32_t cp;
    if (c < 0x80) {
      if (c < 0x20 || c == 0x7f)
        return false;
      ++i;
      continue;
    } else if (c >= 0xc2 && c <= 0xdf) {
      extra = 1, cp = c & 0x1f;
    } else if (c >= 0xe0 && c <= 0xef) {
      extra = 2, cp = c & 0x0f;
    } else if (c >= 0xf0 && c <= 0xf4) {
      extra = 3, cp = c & 0x07;
    } else {
      return false;
    }
    if (i + extra >= n)
      return false;
    for (unsigned k = 1; k <= extra; ++k) {
      if ((s[i + k] & 0xc0) != 0x80)
        return false;
      cp = (cp << 6) | (s[i + k] & 0x3f);
    }
    if ((extra == 2 && cp < 0x800) || (extra == 3 && cp < 0x10000) ||
        cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff) ||
        (cp >= 0x80 && cp < 0xa0))
      return false;
    i += extra + 1;
  }
  return true;
}

bool cfg_validate(const cfg_t *cfg) {
  if (cfg->active >= CFG_PROFILES)
    return false;
  if (cfg->gamepad_mode > GAMEPAD_MODE_XINPUT)
    return false;
  for (unsigned i = 0; i < 2; ++i) {
    const cfg_axis_t *a = &cfg->axis[i];
    if (!(a->min < a->center && a->center < a->max &&
          a->deadzone < a->saturation && a->saturation <= 100))
      return false;
  }
  for (unsigned k = 0; k < 2; ++k) {
    uint8_t key = k ? cfg->prev_key : cfg->next_key;
    if (key != KEY_NONE &&
        (key >= CFG_INPUTS ||
         (key < CFG_MATRIX_CELLS &&
          !cfg_cell_exists(key / CFG_MATRIX_COLS, key % CFG_MATRIX_COLS))))
      return false;
  }
  if (cfg->next_key != KEY_NONE && cfg->next_key == cfg->prev_key)
    return false;
  for (unsigned p = 0; p < CFG_PROFILES; ++p) {
    const cfg_profile_t *f = &cfg->profile[p];
    if (!cfg_name_valid(f->name))
      return false;
    for (unsigned i = 0; i < CFG_INPUTS; ++i) {
      uint32_t m = cfg_action(f, i);
      if (m && (i == cfg->next_key || i == cfg->prev_key))
        return false; /* switch keys carry no per-profile output */
      if (!cfg_action_valid(m))
        return false;
      if (i < CFG_MATRIX_CELLS && m &&
          !cfg_cell_exists(i / CFG_MATRIX_COLS, i % CFG_MATRIX_COLS))
        return false;
    }
  }
  return true;
}
