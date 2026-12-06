#include "config_store.h"
#include <string.h>

#define MAGIC 0x43505353u /* "SSPC" */
#define VERSION 3u
#define V2_VERSION 2u
#define V2_BLOB 976u
#define V1_VERSION 1u
#define V1_STRIDE 512u

typedef struct {
  uint32_t magic;
  uint16_t version, size;
  uint32_t seq;
  cfg_t cfg;
  uint8_t pad[STORE_RECORD_SIZE - 12 - sizeof(cfg_t) - 4];
  uint32_t crc;
} record_t;
_Static_assert(sizeof(record_t) == STORE_RECORD_SIZE, "record size");

/* Protocol-v1 firmware: 512-byte records holding 4 x (name[24], action[72]). */
#define V1_BLOB 388u
typedef struct {
  uint32_t magic;
  uint16_t version, size;
  uint32_t seq;
  uint8_t blob[V1_BLOB];
  uint8_t pad[V1_STRIDE - 12 - V1_BLOB - 4];
  uint32_t crc;
} record_v1_t;
_Static_assert(sizeof(record_v1_t) == V1_STRIDE, "v1 record size");

static bool blank(const uint8_t *p, size_t n) {
  for (size_t i = 0; i < n; ++i)
    if (p[i] != 0xff)
      return false;
  return true;
}

static bool record_valid(const record_t *r) {
  return r->magic == MAGIC && r->version == VERSION &&
         r->size == sizeof(cfg_t) && r->seq != 0 && r->seq != 0xffffffffu &&
         r->crc == cfg_crc32(r, offsetof(record_t, crc)) &&
         cfg_validate(&r->cfg);
}

/* v2 records have the same record size and CRC position but shorter payload. */
static bool v2_convert(const record_t *r, cfg_t *out) {
  if (r->magic != MAGIC || r->version != V2_VERSION || r->size != V2_BLOB ||
      r->seq == 0 || r->seq == 0xffffffffu ||
      r->crc != cfg_crc32(r, offsetof(record_t, crc))) return false;
  cfg_default(out);
  memcpy(out, &r->cfg, V2_BLOB);
  return cfg_validate(out);
}

static uint32_t v1_action(uint8_t a) {
  if (a >= 1 && a <= 4)
    return 1u << (a - 1); /* up, down, left, right keep their order */
  if (a >= 0x10 && a < 0x20)
    return ACT_BUTTON(a - 0x10);
  return 0;
}

/* Converts a v1 record; false if it is not a valid v1 record. */
static bool v1_convert(const record_v1_t *r, cfg_t *out) {
  if (r->magic != MAGIC || r->version != V1_VERSION || r->size != V1_BLOB ||
      r->seq == 0 || r->seq == 0xffffffffu ||
      r->crc != cfg_crc32(r, offsetof(record_v1_t, crc)))
    return false;
  cfg_default(out);
  out->gamepad_mode = GAMEPAD_MODE_HID; /* v1 had no mode selection */
  out->next_key = out->prev_key = KEY_NONE; /* v1 had no profile-switch keys */
  if (r->blob[0] >= CFG_PROFILES)
    return false;
  out->active = r->blob[0];
  for (unsigned p = 0; p < CFG_PROFILES; ++p) {
    const uint8_t *src = r->blob + 4 + p * (CFG_NAME_LEN + CFG_INPUTS);
    cfg_profile_t *f = &out->profile[p];
    memcpy(f->name, src, CFG_NAME_LEN);
    memset(f->action, 0, sizeof f->action);
    for (unsigned i = 0; i < CFG_INPUTS; ++i)
      cfg_set_action(f, i, v1_action(src[CFG_NAME_LEN + i]));
  }
  return cfg_validate(out);
}

typedef struct {
  bool found, any_data;
  unsigned sector;
  uint32_t end; /* first byte after the newest record, within its sector */
  uint32_t seq;
  cfg_t cfg;
} scan_t;

static void scan(const store_ops_t *ops, scan_t *s) {
  memset(s, 0, sizeof *s);
  for (unsigned sec = 0; sec < STORE_SECTORS; ++sec) {
    const uint8_t *base = ops->base + sec * STORE_SECTOR_SIZE;
    for (unsigned off = 0; off < STORE_SECTOR_SIZE; off += V1_STRIDE) {
      if (!blank(base + off, V1_STRIDE))
        s->any_data = true;
      cfg_t c = {0};
      uint32_t seq = 0, end = 0;
      if (off % STORE_RECORD_SIZE == 0) {
        static record_t r; /* static: keeps the 1 KiB off the small stack */
        memcpy(&r, base + off, sizeof r);
        if (record_valid(&r)) {
          c = r.cfg, seq = r.seq, end = off + STORE_RECORD_SIZE;
        } else if (v2_convert(&r, &c)) {
          seq = r.seq, end = off + STORE_RECORD_SIZE;
        }
      }
      if (!seq) {
        static record_v1_t r1;
        memcpy(&r1, base + off, sizeof r1);
        if (v1_convert(&r1, &c))
          seq = r1.seq, end = off + V1_STRIDE;
      }
      if (seq && (!s->found || seq > s->seq)) {
        s->found = true;
        s->sector = sec;
        s->end = end;
        s->seq = seq;
        s->cfg = c;
      }
    }
  }
}

store_state_t store_load(const store_ops_t *ops, cfg_t *cfg,
                         uint32_t *revision) {
  scan_t s;
  scan(ops, &s);
  if (s.found) {
    *cfg = s.cfg;
    *revision = s.seq;
    return STORE_LOADED;
  }
  cfg_default(cfg);
  *revision = 0;
  return s.any_data ? STORE_RECOVERED : STORE_EMPTY;
}

static bool slot_blank(const store_ops_t *ops, unsigned sec, unsigned slot) {
  return blank(ops->base + sec * STORE_SECTOR_SIZE + slot * STORE_RECORD_SIZE,
               STORE_RECORD_SIZE);
}

bool store_save(const store_ops_t *ops, const cfg_t *cfg, uint32_t *revision) {
  if (!cfg_validate(cfg))
    return false;
  scan_t s;
  scan(ops, &s);
  if (s.found && s.seq >= 0xfffffffeu)
    return false;
  unsigned sec = 0, slot = 0;
  bool target = false;
  if (s.found) {
    sec = s.sector;
    for (slot = (s.end + STORE_RECORD_SIZE - 1) / STORE_RECORD_SIZE;
         slot < STORE_SLOTS; ++slot)
      if (slot_blank(ops, sec, slot)) {
        target = true;
        break;
      }
    if (!target) {
      /* Current sector full: the newest record stays until the other sector
       * has been erased and its first record is complete. */
      sec = (s.sector + 1) % STORE_SECTORS;
      slot = 0;
      if (!ops->erase(ops->ctx, sec * STORE_SECTOR_SIZE))
        return false;
      if (!slot_blank(ops, sec, 0))
        return false;
      target = true;
    }
  } else {
    for (sec = 0; sec < STORE_SECTORS && !target; ++sec)
      for (slot = 0; slot < STORE_SLOTS; ++slot)
        if (slot_blank(ops, sec, slot)) {
          target = true;
          break;
        }
    if (target) {
      --sec; /* the loop incremented once more after the break */
    } else {
      sec = 0;
      slot = 0;
      if (!ops->erase(ops->ctx, 0) || !slot_blank(ops, 0, 0))
        return false;
    }
  }
  record_t r;
  memset(&r, 0, sizeof r);
  r.magic = MAGIC;
  r.version = VERSION;
  r.size = sizeof(cfg_t);
  r.seq = s.found ? s.seq + 1 : 1;
  r.cfg = *cfg;
  r.crc = cfg_crc32(&r, offsetof(record_t, crc));
  uint32_t offset = sec * STORE_SECTOR_SIZE + slot * STORE_RECORD_SIZE;
  if (!ops->program(ops->ctx, offset, (const uint8_t *)&r, sizeof r))
    return false;
  if (memcmp(ops->base + offset, &r, sizeof r) != 0)
    return false;
  *revision = r.seq;
  return true;
}
