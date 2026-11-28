#include "config_proto.h"
#include "gamepad_logic.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- simulated flash with power-loss injection ---- */
typedef struct {
  uint8_t mem[STORE_SECTORS * STORE_SECTOR_SIZE];
  long budget; /* bytes/erase units until power loss; <0 = unlimited */
  bool dead;
  int erases;
} sim_t;
static void sim_blank(sim_t *s) { memset(s->mem, 0xff, sizeof s->mem); s->budget = -1; s->dead = false; }
static bool sim_erase(void *c, uint32_t off) {
  sim_t *s = c;
  assert(off % STORE_SECTOR_SIZE == 0 && off < sizeof s->mem);
  if (s->dead) return false;
  ++s->erases;
  if (s->budget >= 0 && s->budget < 2) { /* torn erase: garbage */
    for (unsigned i = 0; i < STORE_SECTOR_SIZE; i += 3) s->mem[off + i] = (uint8_t)i;
    s->dead = true;
    return false;
  }
  if (s->budget >= 0) s->budget -= 2;
  memset(s->mem + off, 0xff, STORE_SECTOR_SIZE);
  return true;
}
static bool sim_program(void *c, uint32_t off, const uint8_t *d, size_t n) {
  sim_t *s = c;
  assert(off % 256 == 0 && n % 256 == 0 && off + n <= sizeof s->mem);
  if (s->dead) return false;
  for (size_t i = 0; i < n; ++i) {
    if (s->budget == 0) { s->dead = true; return false; }
    if (s->budget > 0) --s->budget;
    s->mem[off + i] &= d[i]; /* flash can only clear bits */
  }
  return true;
}
static store_ops_t ops_for(sim_t *s) {
  return (store_ops_t){s->mem, sim_erase, sim_program, s};
}

static void set_name(char *n, const char *v) { memset(n, 0, CFG_NAME_LEN); strcpy(n, v); }

static void test_crc_and_defaults(void) {
  assert(cfg_crc32("123456789", 9) == 0xcbf43926u);
  cfg_t c;
  cfg_default(&c);
  assert(cfg_validate(&c));
  assert(sizeof(cfg_t) == 388);
  /* every mapped default cell exists physically */
  cfg_t bad = c;
  bad.profile[0].action[4 * 14 + 0] = ACT_UP; /* no key at (4,0) */
  assert(!cfg_validate(&bad));
  bad = c; bad.profile[2].action[0] = 0x05; assert(!cfg_validate(&bad));
  bad = c; bad.active = 4; assert(!cfg_validate(&bad));
  bad = c; memset(bad.profile[1].name, 'a', CFG_NAME_LEN); assert(!cfg_validate(&bad));
  bad = c; memset(bad.profile[1].name, 0, CFG_NAME_LEN); assert(!cfg_validate(&bad));
  bad = c; bad.profile[1].name[0] = '\n'; assert(!cfg_validate(&bad));
  bad = c; memcpy(bad.profile[1].name, "\xe3\x82", 3); assert(!cfg_validate(&bad)); /* truncated */
  bad = c; memcpy(bad.profile[1].name, "\xc0\x80", 3); assert(!cfg_validate(&bad)); /* overlong */
  bad = c; strcpy(bad.profile[1].name, "a"); bad.profile[1].name[5] = 'x'; assert(!cfg_validate(&bad));
  bad = c; memset(bad.profile[1].name, 0, CFG_NAME_LEN);
  memcpy(bad.profile[1].name, "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e", 10); /* 日本語 */
  assert(cfg_validate(&bad));
}

static void test_store_basic(void) {
  sim_t s; sim_blank(&s);
  store_ops_t ops = ops_for(&s);
  cfg_t c, l; uint32_t rev;
  assert(store_load(&ops, &l, &rev) == STORE_EMPTY && rev == 0);
  cfg_default(&c);
  for (unsigned i = 1; i <= 40; ++i) { /* crosses sector switches repeatedly */
    c.active = i % 4;
    c.profile[0].action[0] = (uint8_t)(i % 5);
    if (c.profile[0].action[0] > 4) c.profile[0].action[0] = 0;
    assert(store_save(&ops, &c, &rev) && rev == i);
    assert(store_load(&ops, &l, &rev) == STORE_LOADED && rev == i);
    assert(memcmp(&l, &c, sizeof c) == 0);
  }
  assert(s.erases >= 4 && s.erases <= 6);
  cfg_t invalid = c; invalid.active = 9;
  assert(!store_save(&ops, &invalid, &rev));
}

/* Interrupt a save at every possible point and check old-or-new. */
static void test_store_power_loss(void) {
  for (int prefill = 0; prefill < 20; ++prefill)
    for (long budget = 0; budget <= 520; budget += (budget < 20 || budget > 500) ? 1 : 7) {
      sim_t s; sim_blank(&s);
      store_ops_t ops = ops_for(&s);
      cfg_t old, nw, l; uint32_t rev;
      cfg_default(&old);
      for (int i = 0; i < prefill; ++i) { old.active = i % 4; assert(store_save(&ops, &old, &rev)); }
      nw = old; nw.active = (old.active + 1) % 4; set_name(nw.profile[2].name, "new");
      s.budget = budget;
      bool ok = store_save(&ops, &nw, &rev);
      s.budget = -1; s.dead = false;
      uint32_t r2; 
      store_state_t st = store_load(&ops, &l, &r2);
      if (prefill == 0 && !ok) {
        assert(st != STORE_LOADED || memcmp(&l, &nw, sizeof l) == 0);
        if (st != STORE_LOADED) { cfg_t d; cfg_default(&d); assert(!memcmp(&l, &d, sizeof d)); }
      } else {
        assert(st == STORE_LOADED);
        assert(!memcmp(&l, ok ? &nw : &old, sizeof l) || !memcmp(&l, &nw, sizeof l) || !memcmp(&l, &old, sizeof l));
        if (ok) assert(!memcmp(&l, &nw, sizeof l));
      }
      /* and the store still works afterwards */
      cfg_t again = nw; again.profile[3].name[0] = 'Z';
      if (!store_save(&ops, &again, &rev)) { fprintf(stderr, "prefill %d budget %ld ok %d\n", prefill, budget, ok); abort(); }
      assert(store_load(&ops, &l, &r2) == STORE_LOADED && !memcmp(&l, &again, sizeof l));
    }
}

static void test_store_corruption(void) {
  sim_t s; sim_blank(&s);
  store_ops_t ops = ops_for(&s);
  cfg_t c, l; uint32_t rev;
  cfg_default(&c);
  assert(store_save(&ops, &c, &rev));
  c.active = 2; assert(store_save(&ops, &c, &rev) && rev == 2);
  s.mem[512 + 100] ^= 1; /* flip a bit in newest record */
  assert(store_load(&ops, &l, &rev) == STORE_LOADED && rev == 1 && l.active == 0);
  s.mem[100] ^= 1;
  assert(store_load(&ops, &l, &rev) == STORE_RECOVERED);
  cfg_t d; cfg_default(&d); assert(!memcmp(&l, &d, sizeof d));
  assert(store_save(&ops, &c, &rev)); /* writes after corrupt slots */
  assert(store_load(&ops, &l, &rev) == STORE_LOADED && !memcmp(&l, &c, sizeof c));
  memset(s.mem, 0x5a, sizeof s.mem); /* all garbage */
  assert(store_load(&ops, &l, &rev) == STORE_RECOVERED);
  assert(store_save(&ops, &c, &rev));
  assert(store_load(&ops, &l, &rev) == STORE_LOADED);
}

/* ---- protocol ---- */
static uint32_t g32(const uint8_t *b) { return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24; }
static void p32(uint8_t *b, uint32_t v) { for (int i = 0; i < 4; ++i) b[i] = v >> (8 * i); }
static uint8_t seq;
static uint8_t call(proto_t *p, uint8_t *resp, uint8_t cmd, const uint8_t *args, unsigned n) {
  uint8_t req[64] = {0};
  req[0] = cmd; req[1] = ++seq;
  if (n) memcpy(req + 2, args, n);
  proto_handle(p, req, resp);
  assert(resp[0] == cmd && resp[1] == seq);
  return resp[2];
}
static uint8_t write_chunk(proto_t *p, unsigned off, const uint8_t *data, unsigned len) {
  uint8_t a[62] = {off & 0xff, off >> 8, len}, r[64];
  memcpy(a + 3, data, len > 48 ? 48 : len);
  return call(p, r, CMD_WRITE, a, 3 + len);
}
static uint8_t save_blob(proto_t *p, const cfg_t *c, uint32_t rev, uint32_t commit_rev) {
  uint8_t a[16] = {0}, r[64];
  p32(a, rev);
  uint8_t st = call(p, r, CMD_BEGIN, a, 4);
  if (st) return st;
  for (unsigned off = 0; off < sizeof *c; off += 48) {
    unsigned n = sizeof *c - off < 48 ? sizeof *c - off : 48;
    st = write_chunk(p, off, (const uint8_t *)c + off, n);
    if (st) return st;
  }
  p32(a, commit_rev);
  a[4] = sizeof *c & 0xff; a[5] = sizeof *c >> 8;
  p32(a + 6, cfg_crc32(c, sizeof *c));
  return call(p, r, CMD_COMMIT, a, 10);
}

static void test_proto(void) {
  sim_t s; sim_blank(&s);
  store_ops_t ops = ops_for(&s);
  proto_t p; proto_init(&p, &ops);
  uint8_t r[64];
  assert(call(&p, r, CMD_HELLO, 0, 0) == ST_OK);
  assert(r[3] == 1 && r[4] == 4 && r[5] == 24 && r[6] == 5 && r[7] == 14 && r[8] == 0 &&
         r[9] == STORE_EMPTY && r[10] + (r[11] << 8) == 388 && g32(r + 12) == 0 && r[16] == 48);
  /* read whole blob */
  cfg_t def; cfg_default(&def);
  uint8_t blob[388];
  for (unsigned off = 0; off < 388; off += 48) {
    unsigned n = 388 - off < 48 ? 388 - off : 48;
    uint8_t a[3] = {off & 0xff, off >> 8, n};
    assert(call(&p, r, CMD_READ, a, 3) == ST_OK && r[5] == n);
    memcpy(blob + off, r + 6, n);
  }
  assert(!memcmp(blob, &def, 388));
  /* bounds */
  { uint8_t a[3] = {0, 0, 0}; assert(call(&p, r, CMD_READ, a, 3) == ST_BAD_ARG);
    a[2] = 49; assert(call(&p, r, CMD_READ, a, 3) == ST_BAD_ARG);
    a[0] = 0x80; a[1] = 1; a[2] = 48; assert(call(&p, r, CMD_READ, a, 3) == ST_BAD_ARG); /* 384+48>388 */
    a[0] = 0xff; a[1] = 0xff; a[2] = 48; assert(call(&p, r, CMD_READ, a, 3) == ST_BAD_ARG); }
  assert(call(&p, r, 99, 0, 0) == ST_BAD_CMD);
  { uint8_t d[1] = {0}; assert(write_chunk(&p, 0, d, 1) == ST_BAD_STATE); }
  /* save */
  cfg_t c = def; c.active = 1; set_name(c.profile[1].name, "Fighting");
  c.profile[1].action[0] = ACT_BUTTON(3);
  assert(save_blob(&p, &c, 0, 0) == ST_OK && g32(r) == g32(r));
  assert(p.revision == 1 && !memcmp(&p.live, &c, sizeof c));
  proto_t p2; proto_init(&p2, &ops); /* reboot */
  assert(!memcmp(&p2.live, &c, sizeof c) && p2.revision == 1 && p2.storage == STORE_LOADED);
  /* stale */
  cfg_t c2 = c; c2.active = 3;
  assert(save_blob(&p, &c2, 0, 0) == ST_STALE);
  assert(p.revision == 1 && p.live.active == 1);
  { uint8_t a[4]; p32(a, 1); assert(call(&p, r, CMD_BEGIN, a, 4) == ST_OK);
  }
  assert(save_blob(&p, &c2, 1, 1) == ST_OK && p.revision == 2);
  assert(save_blob(&p, &c, 1, 1) == ST_STALE && p.live.active == 3); /* old tab */
  { uint8_t a[4]; p32(a, 1); assert(call(&p, r, CMD_BEGIN, a, 4) == ST_STALE); }
  /* sequence/length errors */
  { uint8_t a[4]; p32(a, p.revision); assert(call(&p, r, CMD_BEGIN, a, 4) == ST_OK);
    uint8_t d[48] = {0};
    assert(write_chunk(&p, 48, d, 48) == ST_BAD_ARG);   /* gap */
    assert(write_chunk(&p, 0, d, 49) == ST_BAD_ARG);    /* oversize */
    assert(write_chunk(&p, 0, d, 0) == ST_BAD_ARG);
    uint8_t cm[10] = {0}; p32(cm, p.revision); cm[4] = 132; cm[5] = 1;
    assert(call(&p, r, CMD_COMMIT, cm, 10) == ST_BAD_ARG); /* incomplete */ }
  /* invalid contents / bad crc */
  { cfg_t bad = c; bad.profile[0].action[3] = 0x77;
    assert(save_blob(&p, &bad, p.revision, p.revision) == ST_INVALID);
    uint8_t a[16] = {0}; p32(a, p.revision); assert(call(&p, r, CMD_BEGIN, a, 4) == ST_OK);
    for (unsigned off = 0; off < 388; off += 48) { unsigned n = 388 - off < 48 ? 388 - off : 48; write_chunk(&p, off, (uint8_t *)&c + off, n); }
    p32(a, p.revision); a[4] = 132; a[5] = 1; p32(a + 6, 1234);
    assert(call(&p, r, CMD_COMMIT, a, 10) == ST_BAD_ARG); }
  /* set active */
  { uint8_t a[5]; uint32_t rev = p.revision; p32(a, rev); a[4] = 7;
    assert(call(&p, r, CMD_SET_ACTIVE, a, 5) == ST_BAD_ARG);
    a[4] = 2; assert(call(&p, r, CMD_SET_ACTIVE, a, 5) == ST_OK && g32(r + 3) == rev + 1);
    assert(p.live.active == 2);
    p32(a, rev); assert(call(&p, r, CMD_SET_ACTIVE, a, 5) == ST_STALE); }
  /* flash failure leaves live untouched */
  { cfg_t before = p.live; s.budget = 10;
    assert(save_blob(&p, &c, p.revision, p.revision) == ST_FLASH);
    assert(!memcmp(&before, &p.live, sizeof before)); }
}

int main(void) {
  test_crc_and_defaults();
  test_store_basic();
  test_store_power_loss();
  test_store_corruption();
  test_proto();
  puts("config tests passed");
}
