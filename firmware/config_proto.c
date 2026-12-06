#include "config_proto.h"
#include <string.h>

static uint32_t rd32(const uint8_t *b) {
  return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}
static void wr32(uint8_t *b, uint32_t v) {
  for (int i = 0; i < 4; ++i)
    b[i] = (uint8_t)(v >> (8 * i));
}

void proto_init(proto_t *p, const store_ops_t *ops) {
  memset(p, 0, sizeof *p);
  p->ops = ops;
  p->storage = store_load(ops, &p->live, &p->revision);
  p->running = p->live.active;
}

void proto_handle(proto_t *p, const uint8_t *req, uint8_t *resp) {
  uint8_t cmd = req[0];
  memset(resp, 0, PROTO_PACKET);
  resp[0] = cmd;
  resp[1] = req[1];
  uint8_t status = ST_OK;
  switch (cmd) {
  case CMD_STICK:
    resp[3] = p->stick_valid ? 1 : 0;
    if (p->stick_valid) { resp[4] = p->stick_x; resp[5] = p->stick_y; }
    break;
  case CMD_HELLO:
    resp[3] = PROTO_VERSION;
    resp[4] = CFG_PROFILES;
    resp[5] = CFG_NAME_LEN;
    resp[6] = CFG_MATRIX_ROWS;
    resp[7] = CFG_MATRIX_COLS;
    resp[8] = p->live.active;
    resp[9] = p->storage;
    resp[10] = (uint8_t)(CFG_BLOB_SIZE & 0xff);
    resp[11] = (uint8_t)(CFG_BLOB_SIZE >> 8);
    wr32(resp + 12, p->revision);
    resp[16] = PROTO_MAX_CHUNK;
    resp[17] = p->running;
    break;
  case CMD_READ: {
    unsigned off = req[2] | req[3] << 8, len = req[4];
    if (len == 0 || len > PROTO_MAX_CHUNK || off + len > CFG_BLOB_SIZE) {
      status = ST_BAD_ARG;
      break;
    }
    resp[3] = req[2];
    resp[4] = req[3];
    resp[5] = (uint8_t)len;
    memcpy(resp + 6, (const uint8_t *)&p->live + off, len);
    break;
  }
  case CMD_BEGIN:
    if (rd32(req + 2) != p->revision) {
      status = ST_STALE;
      break;
    }
    p->staged = 0;
    p->staging_open = true;
    break;
  case CMD_WRITE: {
    unsigned off = req[2] | req[3] << 8, len = req[4];
    if (!p->staging_open) {
      status = ST_BAD_STATE;
    } else if (len == 0 || len > PROTO_MAX_CHUNK ||
               off != p->staged || off + len > CFG_BLOB_SIZE) {
      status = ST_BAD_ARG;
    } else {
      memcpy(p->staging + off, req + 5, len);
      p->staged = (uint16_t)(off + len);
    }
    break;
  }
  case CMD_COMMIT: {
    unsigned len = req[6] | req[7] << 8;
    if (!p->staging_open) {
      status = ST_BAD_STATE;
    } else if (rd32(req + 2) != p->revision) {
      status = ST_STALE;
    } else if (len != CFG_BLOB_SIZE || p->staged != CFG_BLOB_SIZE ||
               rd32(req + 8) != cfg_crc32(p->staging, CFG_BLOB_SIZE)) {
      status = ST_BAD_ARG;
    } else {
      cfg_t next;
      memcpy(&next, p->staging, sizeof next);
      uint32_t rev;
      if (!cfg_validate(&next)) {
        status = ST_INVALID;
      } else if (!store_save(p->ops, &next, &rev)) {
        status = ST_FLASH;
      } else {
        p->live = next;
        p->revision = rev;
        p->staging_open = false;
        wr32(resp + 3, rev);
      }
    }
    break;
  }
  case CMD_SET_ACTIVE: {
    if (rd32(req + 2) != p->revision) {
      status = ST_STALE;
    } else if (req[6] >= CFG_PROFILES) {
      status = ST_BAD_ARG;
    } else {
      cfg_t next = p->live;
      next.active = req[6];
      uint32_t rev;
      if (!store_save(p->ops, &next, &rev)) {
        status = ST_FLASH;
      } else {
        p->live = next;
        p->running = next.active;
        p->revision = rev;
        wr32(resp + 3, rev);
      }
    }
    break;
  }
  default:
    status = ST_BAD_CMD;
  }
  resp[2] = status;
  if (status != ST_OK) /* error responses carry no payload */
    memset(resp + 3, 0, PROTO_PACKET - 3);
}
