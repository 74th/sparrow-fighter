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
  cfg->next_key = cfg->prev_key = KEY_NONE;
  static const char *const names[CFG_PROFILES] = {"Default", "Profile 2",
                                                  "Profile 3", "Profile 4"};
  static const uint8_t colors[CFG_PROFILES][3] = {
      {0, 80, 255}, {0, 200, 60}, {255, 120, 0}, {220, 0, 160}};
  for (unsigned p = 0; p < CFG_PROFILES; ++p) {
    cfg_profile_t *f = &cfg->profile[p];
    strcpy(f->name, names[p]);
    memcpy(f->color, colors[p], 3);
    /* The original fixed layout. */
    cfg_set_action(f, 1 * CFG_MATRIX_COLS + 2, ACT_UP);
    cfg_set_action(f, 2 * CFG_MATRIX_COLS + 1, ACT_LEFT);
    cfg_set_action(f, 2 * CFG_MATRIX_COLS + 2, ACT_DOWN);
    cfg_set_action(f, 2 * CFG_MATRIX_COLS + 3, ACT_RIGHT);
    for (unsigned row = 0; row < 2; ++row)
      for (unsigned col = 0; col < 6; ++col)
        cfg_set_action(f, row * CFG_MATRIX_COLS + col + 8,
                       ACT_BUTTON(row * 6 + col));
    cfg_set_action(f, CFG_INPUT_NUNCHUK_C, ACT_BUTTON(12));
    cfg_set_action(f, CFG_INPUT_NUNCHUK_Z, ACT_BUTTON(13));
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
