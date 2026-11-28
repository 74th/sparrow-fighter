/* Test helper: runs the real firmware protocol handler over stdin/stdout
 * (64-byte packets) on a simulated flash. Optional argv[1]: flash image file
 * that persists across runs (simulates reboot). Used by tests/web. */
#include "config_proto.h"
#include <stdio.h>
#include <string.h>

static uint8_t mem[STORE_SECTORS * STORE_SECTOR_SIZE];
static bool erase(void *c, uint32_t off) { (void)c; memset(mem + off, 0xff, STORE_SECTOR_SIZE); return true; }
static bool program(void *c, uint32_t off, const uint8_t *d, size_t n) {
  (void)c;
  for (size_t i = 0; i < n; ++i) mem[off + i] &= d[i];
  return true;
}
int main(int argc, char **argv) {
  memset(mem, 0xff, sizeof mem);
  const char *path = argc > 1 ? argv[1] : NULL;
  FILE *f = path ? fopen(path, "rb") : NULL;
  if (f) { if (fread(mem, 1, sizeof mem, f) != sizeof mem) memset(mem, 0xff, sizeof mem); fclose(f); }
  store_ops_t ops = {mem, erase, program, NULL};
  static proto_t p;
  proto_init(&p, &ops);
  uint8_t req[PROTO_PACKET], resp[PROTO_PACKET];
  while (fread(req, 1, sizeof req, stdin) == sizeof req) {
    proto_handle(&p, req, resp);
    if (path && (req[0] == CMD_COMMIT || req[0] == CMD_SET_ACTIVE) && resp[2] == ST_OK) {
      f = fopen(path, "wb");
      if (f) { fwrite(mem, 1, sizeof mem, f); fclose(f); }
    }
    fwrite(resp, 1, sizeof resp, stdout);
    fflush(stdout);
  }
  return 0;
}
