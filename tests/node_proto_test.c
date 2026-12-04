/* Host test of the receiver-node protocol (gate/src/node/node_proto.c): a master and a node
 * talk through a simulated bus that loses requests, loses responses and hands the master
 * stale ones. Every pass must arrive exactly once, in order, on the master's clock.
 *
 * cc -std=gnu11 -Icommon -Igate/src/node tests/node_proto_test.c gate/src/node/node_proto.c -o /tmp/node_proto_test && /tmp/node_proto_test */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "node_proto.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef struct {
    np_ring_t ring;
    uint8_t boot, cfg_rev;
    nw_seat_t seat[NW_SEATS];
    int32_t clock_offset;  /* node clock = master clock + offset */
    nw_resp_t last;        /* left in its transmit buffer if the master never read it */
    int have_last;
} node_t;

static uint32_t node_now(const node_t *n, uint32_t master_now) { return master_now + (uint32_t)n->clock_offset; }

/* The node side of one transaction. Returns 0 if the node never saw the request. */
static int node_handle(node_t *n, const uint8_t *req, size_t len, uint32_t master_now) {
    nw_req_cfg_t r;
    bool has_cfg;
    if (!np_parse_req(req, len, &r, &has_cfg)) return 0;
    np_ring_ack(&n->ring, n->boot, &r.hdr);
    if (has_cfg) {
        memcpy(n->seat, r.seat, sizeof(n->seat));
        n->cfg_rev = r.cfg_rev;
    }
    uint8_t lv[NW_SEATS] = {0}, hd[NW_SEATS] = {0};
    np_build_resp(&n->ring, r.hdr.req_id, n->boot, n->cfg_rev, node_now(n, master_now), lv, hd, 0, 0, &n->last);
    n->have_last = 1;
    return 1;
}

typedef struct {
    np_peer_t peer;
    uint8_t req_id;
    uint8_t cfg_rev;
    np_got_t got[4096];
    unsigned ngot;
    unsigned bad, stale;
} master_t;

/* One poll. Loss: 1 = request lost, 2 = response lost, 3 = master reads a stale response. */
static void poll(master_t *m, node_t *n, uint32_t now, int loss) {
    uint8_t buf[sizeof(nw_req_cfg_t)];
    nw_req_cfg_t cfg = {0};
    cfg.cfg_rev = m->cfg_rev;
    cfg.min_lap_ms = 3000;
    cfg.seat[2] = (nw_seat_t){5732, 64, 32};
    m->req_id++;
    size_t len = np_build_req(m->req_id, &m->peer, n->cfg_rev != m->cfg_rev ? &cfg : NULL, 0, buf);
    nw_resp_t stale = n->last;
    int stale_ok = n->have_last;
    if (loss == 1) return;
    node_handle(n, buf, len, now);
    if (loss == 2) return;
    nw_resp_t resp;
    const nw_resp_t *wire = loss == 3 && stale_ok ? &stale : &n->last;
    int r = np_check_resp((const uint8_t *)wire, sizeof(*wire), m->req_id, &resp);
    if (r == -2) { m->stale++; return; }
    if (r) { m->bad++; return; }
    m->ngot += np_take(&m->peer, &resp, now, m->got + m->ngot);
}

static void test_lossy_bus(void) {
    srand(7);
    node_t n = {0};
    np_ring_init(&n.ring);
    n.boot = 0x3C;
    n.clock_offset = 123456;
    master_t m = {0};
    m.cfg_rev = 1;
    uint32_t expect_t[2000];
    uint8_t expect_p[2000];
    unsigned nexp = 0;
    uint32_t now = 1000;
    for (int step = 0; step < 20000; step++) {
        now += 10;
        if (rand() % 12 == 0 && nexp < 2000) {  /* a pass a little in the past, node clock */
            uint32_t back = (uint32_t)(rand() % 40);
            uint8_t pilot = (uint8_t)(1 + rand() % 8);
            np_ring_push(&n.ring, pilot, node_now(&n, now) - back, 150);
            expect_t[nexp] = now - back;
            expect_p[nexp++] = pilot;
        }
        if (step % 5 == 0) {  /* poll every 50 ms */
            int r = rand() % 10, loss = r == 0 ? 1 : r == 1 ? 2 : r == 2 ? 3 : 0;
            poll(&m, &n, now, loss);
        }
    }
    for (int k = 0; k < 20; k++) poll(&m, &n, now += 50, 0);  /* drain */
    CHECK(n.ring.dropped == 0, "ring overflowed (%u)", (unsigned)n.ring.dropped);
    CHECK(m.ngot == nexp, "got %u passes, expected %u", m.ngot, nexp);
    unsigned bad = 0;
    for (unsigned k = 0; k < nexp && k < m.ngot; k++)
        if (m.got[k].pilot != expect_p[k] || m.got[k].pass_ms != expect_t[k]) bad++;
    CHECK(bad == 0, "%u passes with the wrong pilot or time", bad);
    CHECK(n.cfg_rev == 1 && n.seat[2].freq_mhz == 5732, "config not applied");
    CHECK(m.stale > 0, "the test never produced a stale response");
    printf("lossy bus: %u passes, %u stale responses caught\n", m.ngot, m.stale);
}

static void test_node_reboot(void) {
    node_t n = {0};
    np_ring_init(&n.ring);
    n.boot = 9;
    master_t m = {0};
    m.cfg_rev = 1;
    np_ring_push(&n.ring, 1, 100, 1);
    np_ring_push(&n.ring, 2, 100, 1);
    poll(&m, &n, 200, 0);
    poll(&m, &n, 250, 0);
    CHECK(m.ngot == 2 && n.ring.n == 0, "before reboot: got %u, ring %u", m.ngot, n.ring.n);
    /* reboot: numbering restarts at 1, which the master took already under the old boot id */
    np_ring_init(&n.ring);
    n.boot = 77;
    n.cfg_rev = 0;
    np_ring_push(&n.ring, 3, 300, 1);
    poll(&m, &n, 400, 0);
    CHECK(m.ngot == 3 && m.got[2].pilot == 3, "after reboot: got %u", m.ngot);
    CHECK(n.cfg_rev == 1, "config not re-sent after the reboot");
}

static void test_ring_overflow(void) {
    np_ring_t r;
    np_ring_init(&r);
    for (int k = 0; k < NP_RING + 5; k++) np_ring_push(&r, 1, (uint32_t)k, 1);
    CHECK(r.n == NP_RING && r.dropped == 5, "n %u dropped %u", r.n, (unsigned)r.dropped);
    CHECK(r.e[r.head].pass_ms == 5, "oldest kept is %u", (unsigned)r.e[r.head].pass_ms);
}

static void test_seq_wrap(void) {
    np_ring_t r;
    np_ring_init(&r);
    np_peer_t peer = {0};
    nw_resp_t resp;
    uint8_t lv[NW_SEATS] = {0};
    unsigned total = 0;
    for (int k = 0; k < 600; k++) {
        np_ring_push(&r, 1, (uint32_t)k, 1);
        np_build_resp(&r, 1, 5, 1, (uint32_t)k, lv, lv, 0, 0, &resp);
        np_got_t got[NW_PASSES];
        total += np_take(&peer, &resp, (uint32_t)k, got);
        nw_req_t ack = {NW_REQ_MAGIC, 1, NW_REQ_ACK, peer.last_seq, peer.boot, 0};
        np_ring_ack(&r, 5, &ack);
        CHECK(r.n == 0, "not acknowledged at %d", k);
    }
    CHECK(total == 600, "took %u of 600 across the sequence wrap", total);
}

static void test_corrupt(void) {
    uint8_t buf[sizeof(nw_req_cfg_t)];
    nw_req_cfg_t cfg = {0};
    size_t len = np_build_req(1, NULL, &cfg, 0, buf);
    nw_req_cfg_t out;
    bool has;
    CHECK(np_parse_req(buf, len, &out, &has) && has, "a good request was refused");
    buf[20] ^= 1;
    CHECK(!np_parse_req(buf, len, &out, &has), "a corrupt request was taken");
    CHECK(!np_parse_req(buf, 5, &out, &has), "a short request was taken");
    np_ring_t r;
    np_ring_init(&r);
    nw_resp_t resp, chk;
    uint8_t lv[NW_SEATS] = {0};
    np_build_resp(&r, 4, 1, 0, 0, lv, lv, 0, 0, &resp);
    CHECK(np_check_resp((uint8_t *)&resp, sizeof(resp), 4, &chk) == 0, "a good response was refused");
    ((uint8_t *)&resp)[10] ^= 0x40;
    CHECK(np_check_resp((uint8_t *)&resp, sizeof(resp), 4, &chk) == -1, "a corrupt response was taken");
}

int main(void) {
    test_lossy_bus();
    test_node_reboot();
    test_ring_overflow();
    test_seq_wrap();
    test_corrupt();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
