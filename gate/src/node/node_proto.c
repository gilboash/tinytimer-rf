/* GPL-3.0-or-later. */
#include <string.h>
#include "node_proto.h"

void np_ring_init(np_ring_t *r) {
    memset(r, 0, sizeof(*r));
    r->next_seq = 1;
}

void np_ring_push(np_ring_t *r, uint8_t pilot, uint32_t pass_ms, uint8_t peak) {
    if (r->n == NP_RING) {
        r->head = (uint8_t)((r->head + 1) % NP_RING);
        r->n--;
        r->dropped++;
    }
    np_entry_t *e = &r->e[(r->head + r->n) % NP_RING];
    e->seq = r->next_seq;
    e->pilot = pilot;
    e->peak = peak;
    e->pass_ms = pass_ms;
    r->n++;
    r->next_seq = r->next_seq == 255 ? 1 : (uint8_t)(r->next_seq + 1);
}

void np_ring_ack(np_ring_t *r, uint8_t my_boot, const nw_req_t *req) {
    if (!(req->flags & NW_REQ_ACK) || req->ack_boot != my_boot) return;
    while (r->n && !nw_seq_after(r->e[r->head].seq, req->ack_seq)) {
        r->head = (uint8_t)((r->head + 1) % NP_RING);
        r->n--;
    }
}

bool np_parse_req(const uint8_t *buf, size_t len, nw_req_cfg_t *out, bool *has_cfg) {
    *has_cfg = false;
    if (len < sizeof(nw_req_t) || buf[0] != NW_REQ_MAGIC) return false;
    memset(out, 0, sizeof(*out));
    memcpy(&out->hdr, buf, sizeof(nw_req_t));
    if (nw_crc8(buf, sizeof(nw_req_t) - 1) != out->hdr.crc) return false;
    if (!(out->hdr.flags & NW_REQ_CFG)) return len == sizeof(nw_req_t);
    if (len != sizeof(nw_req_cfg_t)) return false;
    memcpy(out, buf, sizeof(*out));
    if (nw_crc8(buf, sizeof(nw_req_cfg_t) - 1) != out->crc) return false;
    *has_cfg = true;
    return true;
}

void np_build_resp(const np_ring_t *r, uint8_t req_id, uint8_t boot, uint8_t cfg_rev, uint32_t now_ms,
                   const uint8_t level[NW_SEATS], const uint8_t hold[NW_SEATS], uint8_t crossing,
                   uint8_t scanning, nw_resp_t *out) {
    memset(out, 0, sizeof(*out));
    out->magic = NW_RESP_MAGIC;
    out->req_id = req_id;
    out->boot = boot;
    out->cfg_rev = cfg_rev;
    for (unsigned k = 0; k < r->n && k < NW_PASSES; k++) {
        const np_entry_t *e = &r->e[(r->head + k) % NP_RING];
        uint32_t age = now_ms - e->pass_ms;
        out->p[k] = (nw_pass_t){e->seq, e->pilot, (uint16_t)(age > 65535 ? 65535 : age), e->peak};
        out->n++;
    }
    memcpy(out->level, level, NW_SEATS);
    memcpy(out->hold, hold, NW_SEATS);
    out->crossing = crossing;
    out->scanning = scanning;
    out->crc = nw_crc8(out, sizeof(*out) - 1);
}

size_t np_build_req(uint8_t req_id, const np_peer_t *peer, const nw_req_cfg_t *cfg, uint8_t flags, uint8_t *out) {
    nw_req_t h = {NW_REQ_MAGIC, req_id, flags, 0, 0, 0};
    if (peer && peer->have) {
        h.flags |= NW_REQ_ACK;
        h.ack_seq = peer->last_seq;
        h.ack_boot = peer->boot;
    }
    if (cfg) h.flags |= NW_REQ_CFG;
    h.crc = nw_crc8(&h, sizeof(h) - 1);
    if (!cfg) {
        memcpy(out, &h, sizeof(h));
        return sizeof(h);
    }
    nw_req_cfg_t c = *cfg;
    c.hdr = h;
    c.crc = nw_crc8(&c, sizeof(c) - 1);
    memcpy(out, &c, sizeof(c));
    return sizeof(c);
}

int np_check_resp(const uint8_t *buf, size_t len, uint8_t req_id, nw_resp_t *out) {
    if (len != sizeof(nw_resp_t) || buf[0] != NW_RESP_MAGIC) return -1;
    memcpy(out, buf, sizeof(*out));
    if (nw_crc8(buf, sizeof(*out) - 1) != out->crc || !out->boot || out->n > NW_PASSES) return -1;
    if (out->req_id != req_id) return -2;
    return 0;
}

unsigned np_take(np_peer_t *peer, const nw_resp_t *resp, uint32_t now_ms, np_got_t out[NW_PASSES]) {
    if (!peer->have || peer->boot != resp->boot) {  /* first contact or the node rebooted */
        peer->have = false;
        peer->boot = resp->boot;
    }
    unsigned got = 0;
    for (unsigned k = 0; k < resp->n; k++) {
        const nw_pass_t *p = &resp->p[k];
        if (!p->seq || p->pilot < 1 || p->pilot > NW_SEATS) continue;
        if (peer->have && !nw_seq_after(p->seq, peer->last_seq)) continue;  /* already taken */
        out[got++] = (np_got_t){p->pilot, p->peak, now_ms - p->age_ms};
        peer->last_seq = p->seq;
        peer->have = true;
    }
    return got;
}
