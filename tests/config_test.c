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
  assert(sizeof(cfg_t) == 986);
  /* every mapped default cell exists physically */
  cfg_t bad = c;
  cfg_set_action(&bad.profile[0], 4 * 14 + 0, ACT_UP); /* no key at (4,0) */
  assert(!cfg_validate(&bad));
  bad = c; cfg_set_action(&bad.profile[2], 0, 1u << 22); assert(!cfg_validate(&bad)); /* reserved bit */
  bad = c; cfg_set_action(&bad.profile[2], 0, 1u << 20); assert(!cfg_validate(&bad));
  bad = c; cfg_set_action(&bad.profile[2], 0, ACT_UP | ACT_BUTTON(5)); assert(cfg_validate(&bad));
  assert(c.next_key == KEY_NONE && c.prev_key == KEY_NONE);
  /* fixed switch keys: must exist, differ, and carry no per-profile output */
  bad = c; bad.next_key = 4; bad.prev_key = 5; assert(cfg_validate(&bad));
  bad.next_key = CFG_INPUT_NUNCHUK_C; assert(!cfg_validate(&bad)); /* C still has B13 */
  for (unsigned i = 0; i < CFG_PROFILES; ++i) cfg_set_action(&bad.profile[i], CFG_INPUT_NUNCHUK_C, 0);
  assert(cfg_validate(&bad));
  bad = c; bad.next_key = 4 * 14; assert(!cfg_validate(&bad));        /* no key at (4,0) */
  bad = c; bad.next_key = 72; assert(!cfg_validate(&bad));
  bad = c; bad.next_key = bad.prev_key = 4; assert(!cfg_validate(&bad));
  bad = c; bad.gamepad_mode = GAMEPAD_MODE_XINPUT; assert(cfg_validate(&bad));
  bad.gamepad_mode = 2; assert(!cfg_validate(&bad));
  bad = c; bad.axis[0].min = bad.axis[0].center; assert(!cfg_validate(&bad));
  bad = c; bad.axis[1].saturation = bad.axis[1].deadzone; assert(!cfg_validate(&bad));
  bad = c; bad.axis[1].saturation = 101; assert(!cfg_validate(&bad));
  bad = c; bad.prev_key = 2 * 14 + 2; assert(!cfg_validate(&bad));    /* has a D-pad action */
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
  assert(l.gamepad_mode == GAMEPAD_MODE_XINPUT && c.gamepad_mode == GAMEPAD_MODE_XINPUT);
  for (unsigned i = 1; i <= 40; ++i) { /* crosses sector switches repeatedly */
    c.active = i % 4;
    c.gamepad_mode = i % 2;
    cfg_set_action(&c.profile[0], 0, i % 5);
    assert(store_save(&ops, &c, &rev) && rev == i);
    assert(store_load(&ops, &l, &rev) == STORE_LOADED && rev == i);
    assert(memcmp(&l, &c, sizeof c) == 0);
  }
  assert(s.erases >= 8 && s.erases <= 11);
  cfg_t invalid = c; invalid.active = 9;
  assert(!store_save(&ops, &invalid, &rev));
}

/* Interrupt a save at every possible point and check old-or-new. */
static void test_store_power_loss(void) {
  for (int prefill = 0; prefill < 20; ++prefill)
    for (long budget = 0; budget <= 1040; budget += (budget < 20 || budget > 1000) ? 1 : 13) {
      sim_t s; sim_blank(&s);
      store_ops_t ops = ops_for(&s);
      cfg_t old, nw, l; uint32_t rev;
      cfg_default(&old);
      old.gamepad_mode = GAMEPAD_MODE_HID;
      for (int i = 0; i < prefill; ++i) { old.active = i % 4; assert(store_save(&ops, &old, &rev)); }
      nw = old; nw.active = (old.active + 1) % 4; nw.gamepad_mode = GAMEPAD_MODE_XINPUT; set_name(nw.profile[2].name, "new");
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
  s.mem[1024 + 100] ^= 1; /* flip a bit in newest record */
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


/* A v2 record keeps the same journal CRC location and old 976-byte payload. */
static void test_v2_migration(void) {
  sim_t s; sim_blank(&s); store_ops_t ops = ops_for(&s);
  cfg_t old, loaded; cfg_default(&old);
  old.gamepad_mode = GAMEPAD_MODE_HID;
  strcpy(old.profile[0].name, "Legacy");
  uint8_t record[STORE_RECORD_SIZE] = {0};
  record[0] = 0x53; record[1] = 0x53; record[2] = 0x50; record[3] = 0x43;
  record[4] = 2; record[6] = 0xd0; record[7] = 0x03; record[8] = 1;
  memcpy(record + 12, &old, 976);
  uint32_t crc = cfg_crc32(record, STORE_RECORD_SIZE - 4);
  for (unsigned i = 0; i < 4; ++i) record[STORE_RECORD_SIZE - 4 + i] = (uint8_t)(crc >> (8 * i));
  memcpy(s.mem, record, sizeof record);
  uint32_t revision;
  assert(store_load(&ops, &loaded, &revision) == STORE_LOADED && revision == 1);
  assert(!strcmp(loaded.profile[0].name, "Legacy") && loaded.gamepad_mode == GAMEPAD_MODE_HID);
  assert(loaded.axis[0].min == 43 && loaded.axis[0].center == 128 && loaded.axis[0].max == 213 && loaded.axis[0].deadzone == 10);
  assert(store_save(&ops, &loaded, &revision) && revision == 2);
  assert(store_load(&ops, &old, &revision) == STORE_LOADED && !memcmp(&old, &loaded, sizeof old));
}

/* ---- v1 migration ---- */
typedef struct {
  uint32_t magic; uint16_t version, size; uint32_t seq;
  uint8_t blob[388]; uint8_t pad[512 - 12 - 388 - 4]; uint32_t crc;
} v1rec_t;
static void put_v1(sim_t *s, unsigned off, uint32_t seq, unsigned active, const char *name0, uint8_t a0, uint8_t a1) {
  v1rec_t r; memset(&r, 0, sizeof r);
  r.magic = 0x43505353u; r.version = 1; r.size = 388; r.seq = seq;
  r.blob[0] = active;
  for (unsigned p = 0; p < 4; ++p) {
    uint8_t *f = r.blob + 4 + p * 96;
    strcpy((char *)f, p == 0 ? name0 : "Profile");
    f[24 + 0] = a0; f[24 + 1] = a1; f[24 + 16] = 0x10;   /* v1 actions: bytes */
    f[24 + 70] = 0x1c; f[24 + 71] = 0x1d;
  }
  r.crc = cfg_crc32(&r, 508);
  memcpy(s->mem + off, &r, sizeof r);
}
static void test_migration(void) {
  sim_t s; sim_blank(&s);
  store_ops_t ops = ops_for(&s);
  put_v1(&s, 0, 1, 0, "old", 0, 0);
  put_v1(&s, 512, 2, 3, "Fighting", 1, 0x1f); /* newest: up, button 16 */
  put_v1(&s, 1024, 3, 1, "torn", 3, 3); s.mem[1024 + 50] ^= 0xff; /* corrupt */
  cfg_t l; uint32_t rev;
  assert(store_load(&ops, &l, &rev) == STORE_LOADED && rev == 2 && l.active == 3);
  assert(!strcmp(l.profile[0].name, "Fighting"));
  assert(cfg_action(&l.profile[0], 0) == ACT_UP);
  assert(cfg_action(&l.profile[0], 1) == ACT_BUTTON(15));
  assert(cfg_action(&l.profile[0], 16) == ACT_BUTTON(0));
  assert(cfg_action(&l.profile[0], CFG_INPUT_NUNCHUK_C) == ACT_BUTTON(12));
  assert(cfg_action(&l.profile[0], CFG_INPUT_NUNCHUK_Z) == ACT_BUTTON(13));
  assert(l.profile[0].color[2] == 255 && l.profile[1].color[1] == 200); /* default colours */
  assert(l.gamepad_mode == GAMEPAD_MODE_HID);
  assert(cfg_validate(&l) && l.next_key == KEY_NONE && l.prev_key == KEY_NONE);
  /* the next save is v2, newer, and does not disturb the v1 data's fallback */
  l.profile[1].color[0] = 77;
  assert(store_save(&ops, &l, &rev) && rev == 3);
  cfg_t l2; assert(store_load(&ops, &l2, &rev) == STORE_LOADED && rev == 3 && !memcmp(&l, &l2, sizeof l));
  /* v2 record must sit in a blank, 1 KiB-aligned slot after the v1 data */
  assert(!memcmp(s.mem + 2048 + 12, &l, sizeof l) || !memcmp(s.mem + 1024 + 12, &l, sizeof l));
  /* power loss while saving over a migrated store keeps the converted config */
  for (long b = 0; b <= 1030; b += 17) {
    sim_t t; sim_blank(&t); store_ops_t o = ops_for(&t);
    put_v1(&t, 0, 5, 2, "keep", 1, 2);
    cfg_t base; store_load(&o, &base, &rev);
    cfg_t nw = base; nw.active = 1; t.budget = b;
    bool ok = store_save(&o, &nw, &rev);
    t.budget = -1; t.dead = false;
    cfg_t got; assert(store_load(&o, &got, &rev) == STORE_LOADED);
    assert(!memcmp(&got, ok ? &nw : &base, sizeof got) || !memcmp(&got, &nw, sizeof got));
  }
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
  assert(call(&p, r, CMD_STICK, 0, 0) == ST_OK && r[3] == 0 && r[4] == 0 && r[5] == 0);
  p.stick_valid = true; p.stick_x = 20; p.stick_y = 240;
  assert(call(&p, r, CMD_STICK, 0, 0) == ST_OK && r[3] == 1 && r[4] == 20 && r[5] == 240);
  p.stick_valid = false;
  assert(call(&p, r, CMD_HELLO, 0, 0) == ST_OK);
  assert(r[3] == PROTO_VERSION && r[17] == 0 && r[4] == 4 && r[5] == 24 && r[6] == 5 && r[7] == 14 && r[8] == 0 &&
         r[9] == STORE_EMPTY && r[10] + (r[11] << 8) == CFG_BLOB_SIZE && g32(r + 12) == 0 && r[16] == 48);
  /* read whole blob */
  cfg_t def; cfg_default(&def);
  uint8_t blob[CFG_BLOB_SIZE];
  for (unsigned off = 0; off < CFG_BLOB_SIZE; off += 48) {
    unsigned n = CFG_BLOB_SIZE - off < 48 ? CFG_BLOB_SIZE - off : 48;
    uint8_t a[3] = {off & 0xff, off >> 8, n};
    assert(call(&p, r, CMD_READ, a, 3) == ST_OK && r[5] == n);
    memcpy(blob + off, r + 6, n);
  }
  assert(!memcmp(blob, &def, CFG_BLOB_SIZE));
  /* bounds */
  { uint8_t a[3] = {0, 0, 0}; assert(call(&p, r, CMD_READ, a, 3) == ST_BAD_ARG);
    a[2] = 49; assert(call(&p, r, CMD_READ, a, 3) == ST_BAD_ARG);
    a[0] = CFG_BLOB_SIZE & 255; a[1] = CFG_BLOB_SIZE >> 8; a[2] = 1; assert(call(&p, r, CMD_READ, a, 3) == ST_BAD_ARG); /* past the end */
    a[0] = 0xff; a[1] = 0xff; a[2] = 48; assert(call(&p, r, CMD_READ, a, 3) == ST_BAD_ARG); }
  assert(call(&p, r, 99, 0, 0) == ST_BAD_CMD);
  { uint8_t d[1] = {0}; assert(write_chunk(&p, 0, d, 1) == ST_BAD_STATE); }
  /* save */
  cfg_t c = def; c.active = 1; set_name(c.profile[1].name, "Fighting");
  cfg_set_action(&c.profile[1], 0, ACT_BUTTON(3) | ACT_BUTTON(4));
  c.next_key = 5; c.prev_key = 20;
  c.profile[2].color[0] = 9; c.profile[2].color[1] = 8; c.profile[2].color[2] = 7;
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
    uint8_t cm[10] = {0}; p32(cm, p.revision); cm[4] = CFG_BLOB_SIZE & 255; cm[5] = CFG_BLOB_SIZE >> 8;
    assert(call(&p, r, CMD_COMMIT, cm, 10) == ST_BAD_ARG); /* incomplete */ }
  /* invalid contents / bad crc */
  { cfg_t bad = c; cfg_set_action(&bad.profile[0], 3, 1u << 23);
    assert(save_blob(&p, &bad, p.revision, p.revision) == ST_INVALID);
    uint8_t a[16] = {0}; p32(a, p.revision); assert(call(&p, r, CMD_BEGIN, a, 4) == ST_OK);
    for (unsigned off = 0; off < CFG_BLOB_SIZE; off += 48) { unsigned n = CFG_BLOB_SIZE - off < 48 ? CFG_BLOB_SIZE - off : 48; write_chunk(&p, off, (uint8_t *)&c + off, n); }
    p32(a, p.revision); a[4] = CFG_BLOB_SIZE & 255; a[5] = CFG_BLOB_SIZE >> 8; p32(a + 6, 1234);
    assert(call(&p, r, CMD_COMMIT, a, 10) == ST_BAD_ARG); }
  /* set active */
  { uint8_t a[5]; uint32_t rev = p.revision; p32(a, rev); a[4] = 7;
    assert(call(&p, r, CMD_SET_ACTIVE, a, 5) == ST_BAD_ARG);
    a[4] = 2; assert(call(&p, r, CMD_SET_ACTIVE, a, 5) == ST_OK && g32(r + 3) == rev + 1);
    assert(p.live.active == 2 && p.running == 2);
    p.running = 1; assert(call(&p, r, CMD_HELLO, 0, 0) == ST_OK && r[8] == 2 && r[17] == 1);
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
  test_v2_migration();
  test_migration();
  test_proto();
  puts("config tests passed");
}
