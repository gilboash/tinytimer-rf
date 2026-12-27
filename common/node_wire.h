/* I2C wire format between the master gate (the C5 with the LoRa module) and its receiver nodes
 * (more C5s, each scanning the pilots the master assigns to it). Plain C, packed, little-endian.
 *
 * One poll is one I2C transaction: the master writes a request and, after a repeated start,
 * reads a fixed-size response. The node holds SCL low (clock stretching) until its response is
 * ready, so it is always built after the request was applied.
 *
 * Passes are not lost or doubled: every pass gets a per-node sequence number; the node repeats
 * its oldest unacknowledged passes in every response until the master's next request
 * acknowledges them, and the master ignores a sequence number it has already taken. A node's
 * boot id changes on every boot, so a rebooted node's restarted numbering is not mistaken for
 * repeats.
 *
 * Timing: a node reports each pass's age (node clock now minus pass time) and the master puts
 * it on its own clock as (master now - age). No clock sync, and the error is the few ms the
 * transaction takes.
 *
 * Settings: the master owns them all (they are kept in its flash and changed from the base or
 * USB). It sends a node the whole seat table, with frequency 0 for the pilots that node does not
 * scan, whenever the node reports a different config revision than the one the master holds. */
#pragma once
#include <stdint.h>
#include <stddef.h>

#define NW_SEATS        8
#define NW_MAX_NODES    4      /* receivers 1..4 */
#define NW_ADDR_BASE    0x10   /* receiver n answers at I2C address 0x10 + n */
#define NW_GAIN_AUTO    255
#define NW_PASSES       3      /* passes per response */

#define NW_REQ_MAGIC    0xA5
#define NW_RESP_MAGIC   0x5A

/* request flags */
#define NW_REQ_ACK      0x01   /* ack_seq / ack_boot are valid */
#define NW_REQ_CFG      0x02   /* the request carries the seat table */
#define NW_REQ_RESYNC   0x04   /* a write-only request: the node restarts its I2C device (clears a
                                * half-read response left in its transmit buffer) */
#define NW_REQ_SIM_SHIFT 4     /* flags bits 4-7: a pilot (1..8) to inject a test pass for, as if
                                * the node had detected it (0 = none) */

#pragma pack(push, 1)

typedef struct {
    uint16_t freq_mhz;  /* 0 = this node does not scan the pilot */
    uint8_t  enter_at;
    uint8_t  exit_at;
} nw_seat_t;

typedef struct {
    uint8_t  magic;     /* NW_REQ_MAGIC */
    uint8_t  req_id;    /* echoed in the response */
    uint8_t  flags;
    uint8_t  ack_seq;   /* the last pass sequence the master took ... */
    uint8_t  ack_boot;  /* ... from the node boot with this id */
    uint8_t  crc;       /* CRC-8 of the bytes before it */
} nw_req_t;

typedef struct {
    nw_req_t hdr;       /* hdr.crc covers only the header */
    uint8_t  cfg_rev;   /* revision of this table (the node echoes what it applied) */
    uint16_t min_lap_ms;
    uint8_t  gain;      /* radio gain index, NW_GAIN_AUTO = automatic: the same on every receiver */
    nw_seat_t seat[NW_SEATS];
    uint8_t  crc;       /* CRC-8 of the bytes before it, header included */
} nw_req_cfg_t;

typedef struct {
    uint8_t  seq;       /* 1..255, never 0 */
    uint8_t  pilot;     /* 1..8 */
    uint16_t age_ms;    /* node clock now minus the pass time, capped at 65535 */
    uint8_t  peak;
} nw_pass_t;

typedef struct {
    uint8_t  magic;     /* NW_RESP_MAGIC */
    uint8_t  req_id;    /* the request's */
    uint8_t  boot;      /* random per node boot, never 0 */
    uint8_t  cfg_rev;   /* the seat table revision in use (0 = none yet) */
    uint8_t  n;         /* passes in p[] */
    nw_pass_t p[NW_PASSES];
    uint8_t  level[NW_SEATS], hold[NW_SEATS]; /* filtered level now and the highest since the last poll */
    uint8_t  crossing;  /* bit per seat: inside a crossing */
    uint8_t  scanning;  /* bit per seat: this node scans it */
    uint8_t  crc;
} nw_resp_t;

#pragma pack(pop)

_Static_assert(sizeof(nw_req_t) == 6, "nw_req_t layout");
_Static_assert(sizeof(nw_req_cfg_t) == 43, "nw_req_cfg_t layout");
_Static_assert(sizeof(nw_resp_t) == 39, "nw_resp_t layout");

/* CRC-8, polynomial 0x07 (CRC-8/ATM), initial 0. */
static inline uint8_t nw_crc8(const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    uint8_t c = 0;
    while (len--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = (uint8_t)((c & 0x80) ? (c << 1) ^ 0x07 : c << 1);
    }
    return c;
}

/* a comes after b in a wrapping 1..255 sequence (half the space ahead counts as after) */
static inline int nw_seq_after(uint8_t a, uint8_t b) { return (int8_t)(uint8_t)(a - b) > 0; }
