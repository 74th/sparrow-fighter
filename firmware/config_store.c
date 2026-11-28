#include "config_store.h"
#include <string.h>

#define MAGIC 0x43505353u /* "SSPC" */
#define VERSION 1u

typedef struct {
  uint32_t magic;
  uint16_t version, size;
  uint32_t seq;
  cfg_t cfg;
  uint8_t pad[STORE_RECORD_SIZE - 12 - sizeof(cfg_t) - 4];
  uint32_t crc;
} record_t;
_Static_assert(sizeof(record_t) == STORE_RECORD_SIZE, "record size");

static bool blank(const uint8_t *p) {
  for (size_t i = 0; i < STORE_RECORD_SIZE; ++i)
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

typedef struct {
  bool found, any_data;
  unsigned sector, slot;
  uint32_t seq;
  record_t rec;
} scan_t;

static void scan(const store_ops_t *ops, scan_t *s) {
  memset(s, 0, sizeof *s);
  for (unsigned sec = 0; sec < STORE_SECTORS; ++sec)
    for (unsigned slot = 0; slot < STORE_SLOTS; ++slot) {
      const uint8_t *p = ops->base + sec * STORE_SECTOR_SIZE +
                         slot * STORE_RECORD_SIZE;
      if (blank(p))
        continue;
      s->any_data = true;
      record_t r;
      memcpy(&r, p, sizeof r);
      if (record_valid(&r) && (!s->found || r.seq > s->seq)) {
        s->found = true;
        s->sector = sec;
        s->slot = slot;
        s->seq = r.seq;
        s->rec = r;
      }
    }
}

store_state_t store_load(const store_ops_t *ops, cfg_t *cfg,
                         uint32_t *revision) {
  scan_t s;
  scan(ops, &s);
  if (s.found) {
    *cfg = s.rec.cfg;
    *revision = s.seq;
    return STORE_LOADED;
  }
  cfg_default(cfg);
  *revision = 0;
  return s.any_data ? STORE_RECOVERED : STORE_EMPTY;
}

static bool slot_blank(const store_ops_t *ops, unsigned sec, unsigned slot) {
  return blank(ops->base + sec * STORE_SECTOR_SIZE + slot * STORE_RECORD_SIZE);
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
    for (slot = s.slot + 1; slot < STORE_SLOTS; ++slot)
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
