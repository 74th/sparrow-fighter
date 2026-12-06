#ifndef CONFIG_PROTO_H
#define CONFIG_PROTO_H
#include "config_store.h"

#define PROTO_VERSION 4
#define PROTO_PACKET 64
#define PROTO_MAX_CHUNK 48
#define PROTO_USAGE_PAGE 0xFF5F
#define PROTO_USAGE 0x01

enum { CMD_HELLO = 1, CMD_READ, CMD_BEGIN, CMD_WRITE, CMD_COMMIT, CMD_SET_ACTIVE, CMD_STICK };
enum {
  ST_OK = 0, ST_BAD_CMD, ST_BAD_ARG, ST_BAD_STATE, ST_STALE, ST_INVALID,
  ST_FLASH
};

typedef struct {
  cfg_t live;
  uint32_t revision;
  uint8_t storage; /* store_state_t at boot */
  uint8_t running; /* profile in use now (RAM only); boots to live.active */
  bool stick_valid;
  uint8_t stick_x, stick_y;
  uint8_t staging[CFG_BLOB_SIZE];
  uint16_t staged;
  bool staging_open;
  const store_ops_t *ops;
} proto_t;

void proto_init(proto_t *p, const store_ops_t *ops);
/* Always fills a PROTO_PACKET response for a PROTO_PACKET request. */
void proto_handle(proto_t *p, const uint8_t *req, uint8_t *resp);
#endif
