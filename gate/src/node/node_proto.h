/* Receiver-node protocol logic (node_wire.h), with no ESP-IDF dependency so the host test in
 * tests/node_proto_test.c runs it end to end. node_link.c is the I2C glue around it.
 * GPL-3.0-or-later. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "node_wire.h"

#define NP_RING 16  /* passes a node keeps until the master acknowledges them */

/* ---- node side ---- */
typedef struct {
    uint8_t seq, pilot, peak;
    uint32_t pass_ms;  /* node clock */
} np_entry_t;

typedef struct {
    np_entry_t e[NP_RING];
    uint8_t head, n;
    uint8_t next_seq;
    uint32_t dropped;  /* overwritten before the master took them */
} np_ring_t;

void np_ring_init(np_ring_t *r);
/* A detected pass. A full ring loses its oldest entry. */
void np_ring_push(np_ring_t *r, uint8_t pilot, uint32_t pass_ms, uint8_t peak);
/* Drop what the request acknowledges (only if it acknowledges this boot). */
void np_ring_ack(np_ring_t *r, uint8_t my_boot, const nw_req_t *req);
/* Checks a received request. Returns false if it is not a valid one; *has_cfg says whether
 * out->cfg_rev, min_lap_ms and seat[] are filled in. */
bool np_parse_req(const uint8_t *buf, size_t len, nw_req_cfg_t *out, bool *has_cfg);
/* The response to the current request: the oldest unacknowledged passes and the levels. */
void np_build_resp(const np_ring_t *r, uint8_t req_id, uint8_t boot, uint8_t cfg_rev, uint32_t now_ms,
                   const uint8_t level[NW_SEATS], const uint8_t hold[NW_SEATS], uint8_t crossing,
                   uint8_t scanning, nw_resp_t *out);

/* ---- master side ---- */
typedef struct {
    bool have;          /* took something from this node since its boot id was last seen */
    uint8_t boot, last_seq;
} np_peer_t;

typedef struct {
    uint8_t pilot, peak;
    uint32_t pass_ms;   /* master clock */
} np_got_t;

/* A request into out (room for sizeof(nw_req_cfg_t)); cfg NULL for the short form. Returns its
 * length. */
size_t np_build_req(uint8_t req_id, const np_peer_t *peer, const nw_req_cfg_t *cfg, uint8_t flags, uint8_t *out);
/* 0 = good, -1 = not a response (magic/CRC), -2 = a response to another request. */
int np_check_resp(const uint8_t *buf, size_t len, uint8_t req_id, nw_resp_t *out);
/* Takes the passes not seen yet, on the master's clock (now_ms when the response arrived).
 * Returns how many were written to out. */
unsigned np_take(np_peer_t *peer, const nw_resp_t *resp, uint32_t now_ms, np_got_t out[NW_PASSES]);
