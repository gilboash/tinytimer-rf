/* Receiver nodes over I2C (node_wire.h). One firmware, two roles, kept in flash:
 *   master (role 0, the default): the board with the LoRa module. It scans the pilots assigned to
 *     receiver 0 itself and polls receiver nodes 1..4 for the rest.
 *   node n (role 1..4): scans the pilots the master assigns to it and answers the master's polls
 *     at I2C address 0x10 + n. No LoRa.
 * Every board: SDA on D7, SCL on D6 (a receiver set up with ROLE NODE n SWAP takes them the other
 * way round).
 * GPL-3.0-or-later. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "gate.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The role saved in flash (0 = master, 1..4 = node). Call after nvs_flash_init. */
uint8_t node_link_load_role(void);
/* Save a new role (bit 7 on a node: SDA/SCL swapped); it takes effect at the next boot. */
esp_err_t node_link_save_role(uint8_t role);
uint8_t node_link_role(void);
bool node_link_node_swapped(void);
/* Node: whether the I2C slave and its task started ("ESP_OK"), and the master's requests and
 * reads seen so far (ROLE?). */
void node_link_node_status(const char **i2c, bool *task, uint32_t *rx, uint32_t *tx, uint32_t *bad);
/* Start the I2C side of the role. A missing bus or node never fails the boot. */
esp_err_t node_link_start(void);
/* Master: poll the next receiver if it is due (called from the LoRa task's loop). */
void node_link_master_tick(void);
/* Node: a pass this board detected, for the master. */
void node_link_push_pass(const gate_pass_t *p);

typedef struct {
    bool online;          /* answered recently */
    bool assigned;        /* at least one pilot is assigned to it */
    uint8_t scanning;     /* bit per pilot it reports scanning */
    uint32_t ok, errors;  /* polls answered / failed */
    uint32_t last_ok_ms;  /* master clock, 0 = never */
} node_status_t;
/* Master: receivers 1..4 (index 0 unused). */
void node_link_status(node_status_t out[GATE_MAX_NODES + 1]);
/* Master: print the I2C line levels and every address that answers (NODES SCAN). */
void node_link_scan(void);
/* Master: swap SDA and SCL (NODES SWAP), to test a cable wired the other way round. */
void node_link_swap(void);
/* Master: rise-time test of both lines (NODES LINES): fast = a powered board pulls it up. */
void node_link_lines(void);
/* Master: have receiver node n inject a test pass for a pilot at its next poll. */
bool node_link_sim(unsigned n, unsigned pilot);
/* Master: bit n-1 set when receiver n is online. */
uint8_t node_link_online_mask(void);
/* Master, from the LoRa task before it starts the radio: poll every receiver until those with
 * pilots answer and no new one has turned up for a second (3 to 8 s after boot), so the base's
 * first status already lists them. */
void node_link_boot_wait(void);
/* Master: stuck-bus recoveries since boot, and the uptime (ms) when the boot wait ended. */
void node_link_bus_info(unsigned *recoveries, unsigned *boot_wait_ms);
/* Node: times it restarted its I2C side to let go of a stuck bus. */
uint32_t node_link_node_heals(void);

#ifdef __cplusplus
}
#endif
