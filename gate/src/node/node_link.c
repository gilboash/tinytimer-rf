/* GPL-3.0-or-later. */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/i2c_slave.h"
#include "esp_attr.h"
#include "esp_random.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include "link.h"
#include "node_link.h"
#include "node_proto.h"
#include "lora_link.h"

/* XIAO ESP32-C5 pins. The master's D0-D4 and D8-D10 belong to the LoRa module. D6 is the
 * UART TX pin the boot ROM prints its log on: as SCL that is harmless (no START without SDA
 * moving), as SDA it could look like a START to the nodes. */
#define MASTER_SDA 12 /* D7 */
#define MASTER_SCL 11 /* D6 */
/* Receivers use the same two pins as the master, so every board is wired the same way. */
#define NODE_SDA MASTER_SDA
#define NODE_SCL MASTER_SCL
#define BUS_HZ 100000
#define POLL_MS 50
#define PROBE_EVERY 20     /* polls between visits to a receiver with no pilots (once a second) */
#define OFFLINE_AFTER 3    /* failed polls in a row */
#define XFER_TIMEOUT_MS 30
#define NODE_SILENT_MS 3000  /* receiver: restart its I2C side after this long without the master */
#define RECOVER_GAP_MS 5000  /* master: at most one stuck-bus recovery this often */
#define NVS_NAMESPACE "node"
#define NVS_KEY_ROLE "role"

static uint8_t role;
static bool node_swapped;  /* ROLE NODE n SWAP: this receiver's SDA and SCL wires are the other way round */

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

uint8_t node_link_load_role(void) {
    nvs_handle_t h;
    uint8_t v = 0;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_u8(h, NVS_KEY_ROLE, &v) != ESP_OK || (v & 0x7F) > GATE_MAX_NODES) v = 0;
        nvs_close(h);
    }
    role = v & 0x7F;
    node_swapped = role && (v & 0x80);
    return role;
}

esp_err_t node_link_save_role(uint8_t r) {
    if ((r & 0x7F) > GATE_MAX_NODES) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h;
    esp_err_t e = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_set_u8(h, NVS_KEY_ROLE, r);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e;
}

uint8_t node_link_role(void) { return role; }
bool node_link_node_swapped(void) { return node_swapped; }


/* ======================================================================= node ==== */

static i2c_slave_dev_handle_t slv;
static QueueHandle_t evq, passq;
static uint8_t rx_buf[sizeof(nw_req_cfg_t) + 8];
static esp_err_t slave_err = ESP_ERR_INVALID_STATE;  /* not started */
static bool node_task_up;
static volatile uint32_t n_rx, n_tx, n_bad;  /* requests received / reads answered / requests refused */
static volatile uint32_t n_heal;  /* times this receiver let go of a stuck bus */
uint32_t node_link_node_heals(void) { return n_heal; }
void node_link_node_status(const char **i2c, bool *task, uint32_t *rx, uint32_t *tx, uint32_t *bad) {
    *i2c = esp_err_to_name(slave_err);
    *task = node_task_up;
    *rx = n_rx;
    *tx = n_tx;
    *bad = n_bad;
}
static volatile size_t rx_len;
enum { EV_RX = 1, EV_TX = 2 };

static IRAM_ATTR bool on_receive(i2c_slave_dev_handle_t h, const i2c_slave_rx_done_event_data_t *e, void *arg) {
    (void)h;
    (void)arg;
    size_t n = e->length < sizeof(rx_buf) ? e->length : sizeof(rx_buf);
    for (size_t k = 0; k < n; k++) rx_buf[k] = e->buffer[k];
    rx_len = n;
    uint8_t ev = EV_RX;
    n_rx++;
    BaseType_t woken = pdFALSE;
    xQueueSendFromISR(evq, &ev, &woken);
    return woken == pdTRUE;
}

static IRAM_ATTR bool on_request(i2c_slave_dev_handle_t h, const i2c_slave_request_event_data_t *e, void *arg) {
    (void)h;
    (void)e;
    (void)arg;
    uint8_t ev = EV_TX;
    n_tx++;
    BaseType_t woken = pdFALSE;
    xQueueSendFromISR(evq, &ev, &woken);
    return woken == pdTRUE;
}

static esp_err_t slave_open(void) {
    i2c_slave_config_t c = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = node_swapped ? NODE_SCL : NODE_SDA,
        .scl_io_num = node_swapped ? NODE_SDA : NODE_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .send_buf_depth = 128,
        .receive_buf_depth = 128,
        .slave_addr = NW_ADDR_BASE + role,
        .addr_bit_len = I2C_ADDR_BIT_LEN_7,
    };
    c.flags.enable_internal_pullup = 1;
    esp_err_t e = i2c_new_slave_device(&c, &slv);
    if (e != ESP_OK) return e;
    i2c_slave_event_callbacks_t cb = {.on_request = on_request, .on_receive = on_receive};
    return i2c_slave_register_event_callbacks(slv, &cb, NULL);
}

static void apply_cfg(const nw_req_cfg_t *c) {
    gate_set_min_lap_ms(c->min_lap_ms);
    for (unsigned j = 0; j < NW_SEATS; j++) {
        ll_pilot_cfg_t p = {c->seat[j].freq_mhz, c->seat[j].enter_at, c->seat[j].exit_at};
        if (!gate_set_pilot(j + 1, &p)) {  /* bad thresholds: keep the channel off */
            ll_pilot_cfg_t off;
            gate_get_pilot(j + 1, &off);
            off.freq_mhz = 0;
            gate_set_pilot(j + 1, &off);
        }
    }
}

static void node_task(void *arg) {
    (void)arg;
    np_ring_t *ring = calloc(1, sizeof(np_ring_t));
    np_ring_init(ring);
    uint8_t boot;
    do boot = (uint8_t)esp_random(); while (!boot);
    uint8_t cfg_rev = 0, req_id = 0;
    uint32_t last_req_ms = 0;  /* 0 = no request from the master yet */
    for (;;) {
        uint8_t ev;
        bool got = xQueueReceive(evq, &ev, pdMS_TO_TICKS(20)) == pdTRUE;
        gate_pass_t p;
        while (xQueueReceive(passq, &p, 0) == pdTRUE) np_ring_push(ring, p.pilot, p.pass_ms, p.peak);
        if (!got) {
            /* The master asks every receiver at least once a second. Silence for longer, after it
             * has been talking to us, means our I2C side may be hung holding SDA (a transfer cut
             * off by a master restart): that blocks the whole bus and only a restart of this
             * device clears it. Harmless when the master is simply gone. */
            uint32_t now = now_ms();
            if (last_req_ms && now - last_req_ms >= NODE_SILENT_MS) {
                last_req_ms = now;
                n_heal++;
                i2c_del_slave_device(slv);
                slave_open();
                xQueueReset(evq);
            }
            continue;
        }
        last_req_ms = now_ms() | 1;
        if (ev == EV_RX) {
            uint8_t buf[sizeof(rx_buf)];
            size_t len = rx_len;
            memcpy(buf, rx_buf, len);
            nw_req_cfg_t r;
            bool has_cfg;
            if (!np_parse_req(buf, len, &r, &has_cfg)) {
                n_bad++;
                continue;
            }
            req_id = r.hdr.req_id;
            np_ring_ack(ring, boot, &r.hdr);
            if (has_cfg && r.cfg_rev != cfg_rev) {
                apply_cfg(&r);
                cfg_rev = r.cfg_rev;
            }
            uint8_t sim = r.hdr.flags >> NW_REQ_SIM_SHIFT;
            if (sim >= 1 && sim <= NW_SEATS) gate_sim_pass(sim);  /* reaches the master like a real pass */
            if (r.hdr.flags & NW_REQ_RESYNC) {  /* drop a half-read response: restart the device */
                i2c_del_slave_device(slv);
                slave_open();
                xQueueReset(evq);
            }
        } else {  /* the master is reading: answer now (it waits, SCL held low) */
            gate_view_t v;
            gate_view(&v);
            nw_resp_t resp;
            np_build_resp(ring, req_id, boot, cfg_rev, now_ms(), v.level, v.hold, v.crossing, v.enabled, &resp);
            const uint8_t *d = (const uint8_t *)&resp;
            uint32_t done = 0, w = 0;
            while (done < sizeof(resp) && i2c_slave_write(slv, d + done, sizeof(resp) - done, &w, 50) == ESP_OK && w)
                done += w;
        }
    }
}

void node_link_push_pass(const gate_pass_t *p) {
    if (passq) xQueueSend(passq, p, 0);
}

/* ===================================================================== master ==== */

typedef struct {
    i2c_master_dev_handle_t dev;
    np_peer_t peer;
    uint8_t rev, node_rev;      /* table revision we hold / the node reports */
    nw_seat_t sent[NW_SEATS];
    uint16_t sent_min_lap;
    uint8_t fails;
    volatile uint8_t sim;  /* pilot to inject a test pass for at the next poll (0 = none) */
    node_status_t st;
} peer_t;

static i2c_master_bus_handle_t bus;
static bool swapped;  /* SDA on D6, SCL on D7: wired the other way round (NODES SWAP) */
static peer_t *peers;  /* [GATE_MAX_NODES + 1], heap (the C5's static RAM is nearly full) */
static portMUX_TYPE smux = portMUX_INITIALIZER_UNLOCKED;
static uint16_t recoveries;   /* stuck-bus recoveries since boot */
static uint16_t boot_wait_ms; /* how long the boot wait for the receivers took (0 = not run) */
static bool boot_probe;       /* during the boot wait: ask every receiver every cycle */
static esp_err_t master_open(void);

static void mark_failed(unsigned n) {
    peer_t *q = &peers[n];
    portENTER_CRITICAL(&smux);
    q->st.errors++;
    if (++q->fails >= OFFLINE_AFTER) q->st.online = false;
    bool off = !q->st.online;
    portEXIT_CRITICAL(&smux);
    if (off)
        for (unsigned j = 0; j < GATE_SEATS; j++)
            if (gate_get_rx(j + 1) == n) gate_remote_levels(j, 0, 0, false, false);
}

static bool poll_node(unsigned n, uint8_t *req_id) {
    peer_t *q = &peers[n];
    /* The table this node should scan: its pilots, every other pilot off. */
    nw_req_cfg_t cfg = {0};
    cfg.min_lap_ms = gate_min_lap_ms();
    for (unsigned j = 0; j < NW_SEATS; j++) {
        ll_pilot_cfg_t p;
        gate_get_pilot(j + 1, &p);
        cfg.seat[j] = (nw_seat_t){gate_get_rx(j + 1) == n ? p.freq_mhz : 0, p.enter_at, p.exit_at};
    }
    if (memcmp(cfg.seat, q->sent, sizeof(q->sent)) || cfg.min_lap_ms != q->sent_min_lap) {
        memcpy(q->sent, cfg.seat, sizeof(q->sent));
        q->sent_min_lap = cfg.min_lap_ms;
        q->rev = q->rev == 255 ? 1 : q->rev + 1;
    }
    cfg.cfg_rev = q->rev;
    uint8_t out[sizeof(nw_req_cfg_t)], in[sizeof(nw_resp_t)];
    uint8_t id = ++*req_id;
    uint8_t sim = q->sim;
    size_t len = np_build_req(id, &q->peer, q->node_rev != q->rev ? &cfg : NULL, (uint8_t)(sim << NW_REQ_SIM_SHIFT), out);
    esp_err_t e = i2c_master_transmit_receive(q->dev, out, len, in, sizeof(in), XFER_TIMEOUT_MS);
    uint32_t now = now_ms();
    if (e != ESP_OK) {
        if (e == ESP_ERR_TIMEOUT) i2c_master_bus_reset(bus);
        mark_failed(n);
        return false;
    }
    nw_resp_t r;
    int c = np_check_resp(in, sizeof(in), id, &r);
    if (c) {
        /* Half a response from an earlier poll is still in the node's buffer: have it start over. */
        uint8_t rs[sizeof(nw_req_t)];
        size_t rl = np_build_req(++*req_id, NULL, NULL, NW_REQ_RESYNC, rs);
        i2c_master_transmit(q->dev, rs, rl, XFER_TIMEOUT_MS);
        mark_failed(n);
        return false;
    }
    if (sim && q->sim == sim) q->sim = 0;  /* delivered */
    np_got_t got[NW_PASSES];
    unsigned ng = np_take(&q->peer, &r, now, got);
    for (unsigned k = 0; k < ng; k++)
        if (gate_get_rx(got[k].pilot) == n) gate_remote_pass(got[k].pilot - 1, got[k].pass_ms, got[k].peak);
    for (unsigned j = 0; j < GATE_SEATS; j++)
        if (gate_get_rx(j + 1) == n)
            gate_remote_levels(j, r.level[j], r.hold[j], (r.crossing >> j) & 1, (r.scanning >> j) & 1);
    portENTER_CRITICAL(&smux);
    q->node_rev = r.cfg_rev;
    q->fails = 0;
    q->st.online = true;
    q->st.ok++;
    q->st.last_ok_ms = now | 1;
    q->st.scanning = r.scanning;
    portEXIT_CRITICAL(&smux);
    return true;
}

static int sda_pin(void) { return swapped ? MASTER_SCL : MASTER_SDA; }
static int scl_pin(void) { return swapped ? MASTER_SDA : MASTER_SCL; }

/* A receiver that restarted (flashed, reset, plugged in) in the middle of a transfer can keep
 * SDA low, waiting for clocks that never come, and then nothing on the bus answers. Clock SCL by
 * hand until it lets go (the rest of a byte and its ACK: 9 pulses, 16 for margin), send a STOP,
 * and open the bus again. */
static void bus_recover(void) {
    i2c_master_bus_handle_t b = bus;
    bus = NULL;
    if (b) {
        for (unsigned n = 1; n <= GATE_MAX_NODES; n++)
            if (peers[n].dev) i2c_master_bus_rm_device(peers[n].dev);
        i2c_del_master_bus(b);
    }
    int sda = sda_pin(), scl = scl_pin();
    gpio_reset_pin(sda);
    gpio_reset_pin(scl);
    gpio_set_direction(sda, GPIO_MODE_INPUT_OUTPUT_OD);
    gpio_set_direction(scl, GPIO_MODE_INPUT_OUTPUT_OD);
    gpio_set_pull_mode(sda, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(scl, GPIO_PULLUP_ONLY);
    gpio_set_level(sda, 1);
    gpio_set_level(scl, 1);
    esp_rom_delay_us(10);
    if (gpio_get_level(sda)) {  /* not stuck: just reopen */
        master_open();
        return;
    }
    for (int k = 0; k < 16 && !gpio_get_level(sda); k++) {
        gpio_set_level(scl, 0);
        esp_rom_delay_us(5);
        gpio_set_level(scl, 1);
        esp_rom_delay_us(5);
    }
    gpio_set_level(scl, 0);  /* STOP: SDA rises while SCL is high */
    esp_rom_delay_us(5);
    gpio_set_level(sda, 0);
    esp_rom_delay_us(5);
    gpio_set_level(scl, 1);
    esp_rom_delay_us(5);
    gpio_set_level(sda, 1);
    esp_rom_delay_us(5);
    recoveries++;
    master_open();
}

/* One receiver slot per call, each slot POLL_MS / GATE_MAX_NODES apart, so every receiver is
 * polled every POLL_MS and a call blocks for one transaction at most (~10 ms). Runs from the
 * LoRa task's loop: the master has no heap left for a task of its own. */
void node_link_master_tick(void) {
    static uint8_t req_id, slot;
    static uint32_t cycle, next_ms;
    if (!peers || !bus) return;
    uint32_t now = now_ms();
    if ((int32_t)(now - next_ms) < 0) return;
    next_ms = now + POLL_MS / GATE_MAX_NODES;
    slot = slot % GATE_MAX_NODES + 1;
    if (slot == 1) cycle++;
    bool assigned = false;
    for (unsigned p = 1; p <= GATE_SEATS; p++)
        if (gate_get_rx(p) == slot) assigned = true;
    peers[slot].st.assigned = assigned;
    if (!(assigned || boot_probe || cycle % PROBE_EVERY == slot)) return;
    static uint32_t last_recover, last_any_ok;
    if (poll_node(slot, &req_id)) {
        last_any_ok = now;
    } else if (now - last_any_ok >= 2000 && now - last_recover >= RECOVER_GAP_MS) {
        /* Nothing on the bus has answered for 2 s: check for a stuck SDA and clock it free. */
        last_recover = now;
        bus_recover();
    }
}

/* Uptime marks for the boot wait: never done before BOOT_MIN_MS (receivers boot about as fast
 * as the master), done once no new receiver turned up for BOOT_SETTLE_MS and every receiver
 * with pilots answers, given up at BOOT_MAX_MS. */
#define BOOT_MIN_MS 3000
#define BOOT_SETTLE_MS 1000
#define BOOT_MAX_MS 8000
void node_link_boot_wait(void) {
    while (!peers || !bus) {
        if (now_ms() >= BOOT_MAX_MS) return;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    boot_probe = true;
    uint8_t seen = 0;
    uint32_t last_new = now_ms();
    for (;;) {
        node_link_master_tick();
        uint32_t now = now_ms();
        uint8_t m = node_link_online_mask();
        if (m & ~seen) {
            seen |= m;
            last_new = now;
        }
        bool missing = false;
        for (unsigned n = 1; n <= GATE_MAX_NODES; n++)
            if (peers[n].st.assigned && !(m & (1u << (n - 1)))) missing = true;
        if ((now >= BOOT_MIN_MS && !missing && now - last_new >= BOOT_SETTLE_MS) || now >= BOOT_MAX_MS) {
            boot_wait_ms = (uint16_t)now;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    boot_probe = false;
}

void node_link_bus_info(unsigned *recov, unsigned *boot_ms) {
    *recov = recoveries;
    *boot_ms = boot_wait_ms;
}

static void master_task(void *arg) {  /* only when the LoRa task is not running */
    (void)arg;
    for (;;) {
        node_link_master_tick();
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

static esp_err_t master_open(void) {
    i2c_master_bus_config_t bc = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = swapped ? MASTER_SCL : MASTER_SDA,
        .scl_io_num = swapped ? MASTER_SDA : MASTER_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
    };
    bc.flags.enable_internal_pullup = 1;
    esp_err_t e = i2c_new_master_bus(&bc, &bus);
    if (e != ESP_OK) {
        bus = NULL;
        return e;
    }
    for (unsigned n = 1; n <= GATE_MAX_NODES; n++) {
        i2c_device_config_t dc = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = NW_ADDR_BASE + n,
            .scl_speed_hz = BUS_HZ,
            .scl_wait_us = 20000, /* the node stretches SCL while it builds its answer */
        };
        i2c_master_bus_add_device(bus, &dc, &peers[n].dev);
    }
    return ESP_OK;
}

/* Master: swap SDA and SCL (diagnostic for a cable wired the other way round). */
void node_link_swap(void) {
    if (!peers) return;
    i2c_master_bus_handle_t b = bus;
    bus = NULL;  /* the LoRa task's tick skips from now on; the wait lets a poll in flight finish */
    vTaskDelay(pdMS_TO_TICKS(60));
    if (b) {
        for (unsigned n = 1; n <= GATE_MAX_NODES; n++)
            if (peers[n].dev) i2c_master_bus_rm_device(peers[n].dev);
        i2c_del_master_bus(b);
    }
    swapped = !swapped;
    esp_err_t e = master_open();
    link_printf("SWAP {\"sda\":\"%s\",\"scl\":\"%s\",\"ok\":%d}\n", swapped ? "D6" : "D7", swapped ? "D7" : "D6", e == ESP_OK);
}

/* Master: is a powered receiver on each wire? Release the bus, drive the line low, let go with
 * no pull on this side and time the rise: a receiver's pull-up brings it high within
 * microseconds, an open wire stays low (nothing charges it). -1 = still low after 2 ms. */
static int rise_us(int pin) {
    gpio_reset_pin(pin);
    gpio_set_pull_mode(pin, GPIO_FLOATING);
    gpio_set_direction(pin, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_level(pin, 0);
    esp_rom_delay_us(200);
    int64_t t0 = esp_timer_get_time();
    gpio_set_direction(pin, GPIO_MODE_INPUT);
    while (esp_timer_get_time() - t0 < 2000)
        if (gpio_get_level(pin)) return (int)(esp_timer_get_time() - t0);
    return -1;
}

void node_link_lines(void) {
    if (!peers) return;
    i2c_master_bus_handle_t b = bus;
    bus = NULL;
    vTaskDelay(pdMS_TO_TICKS(60));
    if (b) {
        for (unsigned n = 1; n <= GATE_MAX_NODES; n++)
            if (peers[n].dev) i2c_master_bus_rm_device(peers[n].dev);
        i2c_del_master_bus(b);
    }
    int r[2][3];
    for (int k = 0; k < 3; k++) {
        r[0][k] = rise_us(MASTER_SDA);
        r[1][k] = rise_us(MASTER_SCL);
    }
    /* Control: D5 (GPIO24) is unused on the master (the LoRa module leaves it free): an open pin. */
    int ctl = rise_us(24);
    gpio_reset_pin(24);
    master_open();
    link_printf("LINES {\"D7_rise_us\":[%d,%d,%d],\"D6_rise_us\":[%d,%d,%d],\"open_pin_D5_rise_us\":%d,"
                "\"note\":\"fast = a powered board pulls it up, -1 = nothing on it\"}\n",
                r[0][0], r[0][1], r[0][2], r[1][0], r[1][1], r[1][2], ctl);
}

/* Master: the I2C lines' levels now (both should idle high) and the addresses that answer. */
void node_link_scan(void) {
    if (!bus) { link_text("SCAN {\"err\":\"no i2c master\"}\n"); return; }
    int sda = gpio_get_level(swapped ? MASTER_SCL : MASTER_SDA), scl = gpio_get_level(swapped ? MASTER_SDA : MASTER_SCL);
    char found[96];
    size_t n = 0;
    found[0] = 0;
    for (uint16_t a = 0x08; a < 0x78; a++)
        if (i2c_master_probe(bus, a, 20) == ESP_OK)
            n += (size_t)snprintf(found + n, sizeof(found) - n, "%s\"0x%02x\"", n ? "," : "", a);
    link_printf("SCAN {\"sda\":%d,\"scl\":%d,\"found\":[%s]}\n", sda, scl, found);
}

bool node_link_sim(unsigned n, unsigned pilot) {
    if (!peers || n < 1 || n > GATE_MAX_NODES || pilot < 1 || pilot > NW_SEATS) return false;
    peers[n].sim = (uint8_t)pilot;
    return true;
}

void node_link_status(node_status_t out[GATE_MAX_NODES + 1]) {
    memset(out, 0, sizeof(node_status_t) * (GATE_MAX_NODES + 1));
    if (!peers) return;
    portENTER_CRITICAL(&smux);
    for (unsigned n = 1; n <= GATE_MAX_NODES; n++) out[n] = peers[n].st;
    portEXIT_CRITICAL(&smux);
}

uint8_t node_link_online_mask(void) {
    uint8_t m = 0;
    if (!peers) return 0;
    portENTER_CRITICAL(&smux);
    for (unsigned n = 1; n <= GATE_MAX_NODES; n++)
        if (peers[n].st.online) m |= (uint8_t)(1u << (n - 1));
    portEXIT_CRITICAL(&smux);
    return m;
}

/* ====================================================================== start ==== */

esp_err_t node_link_start(void) {
    if (role) {
        evq = xQueueCreate(8, 1);
        passq = xQueueCreate(16, sizeof(gate_pass_t));
        if (!evq || !passq) return ESP_ERR_NO_MEM;
        slave_err = slave_open();
        if (slave_err != ESP_OK) return ESP_OK;  /* ROLE? reports it */
        node_task_up = xTaskCreate(node_task, "node", 3072, NULL, 6, NULL) == pdPASS;
        return ESP_OK;
    }
    peers = calloc(GATE_MAX_NODES + 1, sizeof(peer_t));
    if (!peers) return ESP_ERR_NO_MEM;
    esp_err_t e = master_open();
    if (e != ESP_OK) {
        link_printf("NODE {\"err\":\"i2c master %s\"}\n", esp_err_to_name(e));
        return ESP_OK;
    }
    lora_stats_t ls;
    lora_link_stats(&ls);
    if (!ls.up) xTaskCreate(master_task, "nodes", 3072, NULL, 5, NULL);  /* else lora_task ticks it */
    return ESP_OK;
}
