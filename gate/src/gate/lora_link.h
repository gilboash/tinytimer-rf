/* LoRa uplink of the gate: queues passes, retransmits until ACKed, sends a
 * periodic STATUS, applies CFG from the base. GPL-3.0-or-later. */
#pragma once
#include "esp_err.h"
#include <stdint.h>
#include "gate.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int up;             /* radio initialised */
    int err;            /* RadioLib status of the failed step, 0 if none */
    float freq_mhz;
    int sf;
    unsigned tx, acked, retries, dropped, pending, rx, cfg_rx;
    int last_rssi, last_snr; /* of the last ACK: the uplink as the base saw it */
    unsigned other_net;      /* frames heard from another network (another set nearby) */
} lora_stats_t;

typedef struct {
    uint8_t net;         /* 0 = the open network (not paired) */
    uint8_t region;      /* LL_REGION_* */
    unsigned pair_left_s; /* seconds left in a pairing window opened here, 0 = closed */
} lora_net_t;

/* Never fails the boot: a missing module just leaves `up` at 0. */
esp_err_t lora_link_init(void);
void lora_link_queue_pass(const gate_pass_t *p);
void lora_link_stats(lora_stats_t *s);
/* Print a raw reset/BUSY/SPI probe of the radio chip (LORA DIAG). */
void lora_link_diag(void);
/* Send a STATUS now (rate limited). */
void lora_link_request_status(void);
/* Print the channel's instantaneous signal level (min/avg/max dBm over 2 s): LORA RSSI. */
void lora_link_rssi(void);
/* Pairing (lap_link.h): the network and region in use, and a pairing window. */
void lora_link_net(lora_net_t *n);
/* Move to a network / region now (saved). net 0 = unpair. */
void lora_link_set_net(uint8_t net, uint8_t region);
/* Take the next base's pairing offer for `secs` seconds (0 = stop). A gate on the
 * open network takes one any time. */
void lora_link_pair(unsigned secs);

#ifdef __cplusplus
}
#endif
