#ifndef CONFIG_STORE_H
#define CONFIG_STORE_H
#include "config.h"

#define STORE_SECTOR_SIZE 4096u
#define STORE_SECTORS 2u
#define STORE_RECORD_SIZE 1024u
#define STORE_SLOTS (STORE_SECTOR_SIZE / STORE_RECORD_SIZE)

/* Offsets are relative to the start of the 2-sector region. */
typedef struct {
  const uint8_t *base; /* readable (memory-mapped) view of the region */
  bool (*erase)(void *ctx, uint32_t offset); /* erase one 4 KiB sector */
  bool (*program)(void *ctx, uint32_t offset, const uint8_t *data,
                  size_t length); /* offset/length are multiples of 256 */
  void *ctx;
} store_ops_t;

typedef enum {
  STORE_LOADED,           /* a valid record was found */
  STORE_EMPTY,            /* region blank: defaults */
  STORE_RECOVERED,        /* data present but nothing valid: defaults */
} store_state_t;

/* Loads the newest valid record into *cfg, or defaults. */
store_state_t store_load(const store_ops_t *ops, cfg_t *cfg, uint32_t *revision);
/* Appends a record. On false, flash holds the old or the new record. */
bool store_save(const store_ops_t *ops, const cfg_t *cfg, uint32_t *revision);
#endif
