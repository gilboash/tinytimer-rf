/* LoRa wire format between a gate node (ESP32-C5) and the base station.
 * Shared by gate/ (C/C++, ESP-IDF) and base/ (C++, Arduino). Plain C, packed,
 * little-endian (both ends are little-endian MCUs).
 *
 * Division of labour: the gate only knows pilot NUMBERS (1..8, one per scanned
 * channel), per-pilot thresholds and pass timestamps from its own clock. Names,
 * lap aggregation, best laps and call-outs live on the server.
 *
 * Timing: a pass is stamped with the gate's millisecond clock (`pass_ms`). Every
 * PASS packet also carries the gate clock at the moment it was handed to the
 * radio (`sent_ms`), so the receiver can place a pass on its own timeline as
 *     pass_time = rx_time - time_on_air - (sent_ms - pass_ms)
 * without a separate clock-sync exchange, and a retransmission still resolves
 * to the same instant. `lap_ms` is computed on the gate from two of its own
 * timestamps, so it carries no radio jitter at all.
 */
#pragma once
#include <stdint.h>

#define LL_VERSION       4   /* 2: every frame starts with the network byte (see Pairing);
                              * 3: receivers per pilot (RXMAP, SYNC.rx, STATUS.nodes);
                              * 4: fly-by and receiver calibration (CAL.pilots, RXCAL, SYNC.trim) */
#define LL_MAX_PILOTS    8

/* Pairing. Every LoRa frame is one network byte followed by one of the packets below, and a
 * board drops frames from any other network, so two sets at one field don't hear each other.
 * Network 0 is the open network every board starts on: a fresh gate and a fresh base work
 * together with nothing set up. Pressing Pair on a base gives it a random network (1..254,
 * kept) and it offers that network on network 0 for a while; a gate that is still on network 0,
 * or whose own page opened a pairing window, takes the first offer, answers on network 0 and
 * moves. A base moves its gates to another network or region with a NET packet on the current
 * network, ACKed like CFG; the gate moves once its ACK is out, the base when it hears it.
 *
 * The region picks the frequency and bandwidth: EU 868.1 MHz / 250 kHz (SRD band, 1 % duty
 * cycle), US 915.0 MHz / 500 kHz (a 500 kHz LoRa signal counts as wideband digital under FCC
 * 15.247). Pairing only works between boards on the same region. */
#define LL_NET_OPEN      0
#define LL_REGION_EU868  0
#define LL_REGION_US915  1
#define LL_REGIONS       2
#ifndef LL_REGION_DEFAULT
#define LL_REGION_DEFAULT LL_REGION_EU868 /* -DLL_REGION_DEFAULT=1 for a US build */
#endif
static inline float ll_region_mhz(uint8_t r) { return r == LL_REGION_US915 ? 915.0f : 868.1f; }
static inline float ll_region_bw_khz(uint8_t r) { return r == LL_REGION_US915 ? 500.0f : 250.0f; }
static inline const char *ll_region_name(uint8_t r) { return r == LL_REGION_US915 ? "US915" : "EU868"; }

#define LL_MAGIC_PASS    'L' /* gate -> base: one or more pilot passes   */
#define LL_MAGIC_ACK     'K' /* base -> gate: acknowledges a PASS        */
#define LL_MAGIC_STATUS  'H' /* gate -> base: periodic config + health   */
#define LL_MAGIC_CFG     'C' /* base -> gate: set one pilot's settings   */
#define LL_MAGIC_CAL     'M' /* base -> gate: measure noise or peak levels */
#define LL_MAGIC_CALRES  'R' /* gate -> base: the measurement             */
#define LL_MAGIC_LIVEREQ 'V' /* base -> gate: start/stop streaming live levels */
#define LL_MAGIC_LIVE    'S' /* gate -> base: one live level sample          */
#define LL_MAGIC_NAME    'N' /* base -> gate: set a pilot's name (ACKed like CFG) */
#define LL_MAGIC_SET     'T' /* base -> gate: set the race options (ACKed like CFG) */
#define LL_MAGIC_SYNCREQ 'Q' /* base -> gate: send me your names and race options  */
#define LL_MAGIC_SYNC    'Y' /* gate -> base: names and race options             */
#define LL_MAGIC_PAIR    'P' /* base -> gates, on network 0: join my network       */
#define LL_MAGIC_PAIRACK 'A' /* gate -> base, on network 0: joined                 */
#define LL_MAGIC_NET     'W' /* base -> gate: move to this network / region (ACKed like CFG) */
#define LL_MAGIC_RXMAP   'X' /* base -> gate: which receiver scans each pilot (ACKed like CFG) */
#define LL_MAGIC_SIM     'Z' /* base -> gate: a test pass for a pilot, through its receiver (ACKed) */

#define LL_MAGIC_RXCAL   'B' /* gate -> base: the receiver calibration's result    */

#define LL_PASSES_PER_PACKET 3

#pragma pack(push, 1)

typedef struct {
    uint8_t  pilot;     /* 1..8                                          */
    uint8_t  count;     /* passes by this pilot since the gate was armed */
    uint32_t pass_ms;   /* gate clock at the middle of the crossing's peak */
    uint32_t lap_ms;    /* pass_ms minus the pilot's previous pass; 0 for the first */
    uint8_t  peak;      /* peak level code of the crossing (0.25 dB steps) */
    uint8_t  xp;        /* strongest OTHER pilot around the crossing (1..8, 0 = none) ... */
    uint8_t  xl;        /* ... and its recent peak level code: tells leakage from a real pass */
} ll_pass_t;

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_PASS */
    uint8_t  version;
    uint8_t  gate_id;
    uint16_t seq;       /* per-packet counter; a retransmission gets a new one */
    uint32_t sent_ms;   /* gate clock when this packet was queued to the radio */
    uint8_t  n;         /* number of entries in p[] (1..LL_PASSES_PER_PACKET) */
    ll_pass_t p[LL_PASSES_PER_PACKET];
} ll_pass_pkt_t;

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_ACK */
    uint8_t  version;
    uint8_t  gate_id;
    uint16_t seq;       /* echoes the PASS or STATUS seq being acknowledged */
    int16_t  rssi_dbm;  /* uplink RSSI as the base saw it */
    int8_t   snr_db;
} ll_ack_pkt_t;

typedef struct {
    uint16_t freq_mhz;  /* 0 = pilot disabled (not scanned)  */
    uint8_t  enter_at;  /* level code, crossing starts here  */
    uint8_t  exit_at;   /* level code, crossing ends here    */
} ll_pilot_cfg_t;

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_STATUS */
    uint8_t  version;
    uint8_t  gate_id;
    uint16_t seq;
    uint32_t sent_ms;
    uint16_t min_lap_ms_div10; /* minimum lap time, in 10 ms units */
    uint16_t dropped;   /* pass entries given up on after retries */
    ll_pilot_cfg_t pilot[LL_MAX_PILOTS];
    uint8_t  flags;     /* LL_STATUS_SNR: level codes are dB above the noise floor, not RSSI */
    uint8_t  meta_rev;  /* changes whenever the names, race options or receivers change: ask for a SYNC */
    uint8_t  nodes;     /* bit n-1: receiver node n answers the gate (common/node_wire.h) */
} ll_status_pkt_t;
#define LL_STATUS_SNR 0x01

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_CFG */
    uint8_t  version;
    uint8_t  gate_id;   /* 0xFF = every gate */
    uint16_t seq;       /* base-side counter, a repeat is ignored        */
    uint8_t  pilot;     /* 1..8 */
    ll_pilot_cfg_t cfg;
    uint8_t  flags;     /* LL_CFG_SAVE: also persist to the gate's NVS   */
} ll_cfg_pkt_t;

/* The gate answers a CFG with an ll_ack_pkt_t carrying the CFG's seq (the base
 * retransmits the CFG until it hears it), and a CAL with an ll_cal_res_t after
 * `secs` seconds of measuring: per pilot the lowest, average and highest filtered
 * level code seen. Thresholds are then worked out on the base side. */
typedef struct {
    uint8_t  magic;     /* LL_MAGIC_CAL */
    uint8_t  version;
    uint8_t  gate_id;   /* 0xFF = every gate */
    uint16_t seq;
    uint8_t  kind;      /* LL_CAL_* (echoed in the result) */
    uint8_t  secs;      /* 1..10, up to LL_CAL_AUTO_MAX_S for LL_CAL_AUTO */
    uint8_t  pilots;    /* LL_CAL_AUTO: bit n-1 = pilot n, 0 = every scanned pilot */
} ll_cal_req_t;

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_CALRES */
    uint8_t  version;
    uint8_t  gate_id;
    uint16_t seq;       /* the request's seq */
    uint8_t  kind;
    uint8_t  lo[LL_MAX_PILOTS], avg[LL_MAX_PILOTS], hi[LL_MAX_PILOTS]; /* 0 = pilot not scanned */
} ll_cal_res_t;

/* The answer to LL_CAL_RX and LL_CAL_RX_RESET: what each receiver (0 = the gate itself, 1..4 =
 * node) read from the same transmitter, and the trim that makes them agree (level codes, 0.25 dB). */
#define LL_RECEIVERS 5
typedef struct {
    uint8_t  magic;     /* LL_MAGIC_RXCAL */
    uint8_t  version;
    uint8_t  gate_id;
    uint16_t seq;       /* the request's seq */
    uint8_t  kind;
    uint16_t freq_mhz;  /* where the transmitter was found, 0 = none found: nothing was changed */
    uint8_t  raw[LL_RECEIVERS];   /* mean level without a trim, 0 = none */
    int8_t   trim[LL_RECEIVERS];  /* in use now */
    uint8_t  ok;        /* bit per receiver: measured and trimmed */
    uint8_t  online;    /* bit per receiver: connected (and raw 0: its firmware is too old for this) */
} ll_rxcal_t;

/* Live levels over LoRa, for tuning thresholds and watching the signal without a USB
 * cable. The base asks for `secs` seconds (0 = stop, refreshed by asking again; the gate
 * caps it at 60) and the gate sends a sample every ~400 ms: the current filtered level of
 * every pilot plus the highest level since the previous sample (short spikes show up). It
 * uses a few percent of the 1 % duty-cycle budget while on, so it is a tuning tool, not
 * something to leave running. */
typedef struct {
    uint8_t  magic;     /* LL_MAGIC_LIVEREQ */
    uint8_t  version;
    uint8_t  gate_id;   /* 0xFF = every gate */
    uint16_t seq;
    uint8_t  secs;
} ll_live_req_t;

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_LIVE */
    uint8_t  version;
    uint8_t  gate_id;
    uint16_t seq;
    uint8_t  crossing;  /* bit per pilot: currently inside a crossing */
    uint8_t  level[LL_MAX_PILOTS], hold[LL_MAX_PILOTS]; /* 0 = pilot not scanned */
} ll_live_pkt_t;

/* Everything a UI needs besides pilot channels and thresholds lives in the gate's flash, so
 * the base, a phone and the Mac all show the same thing. Names are short (UTF-8, NUL padded);
 * the race options are the ones the page used to keep locally. */
#define LL_NAME_LEN 12
#define LL_SET_HOLESHOT 0x01 /* the first crossing is only the hole shot, not a counted lap */

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_NAME */
    uint8_t  version;
    uint8_t  gate_id;   /* 0xFF = every gate */
    uint16_t seq;
    uint8_t  pilot;     /* 1..8 */
    char     name[LL_NAME_LEN];
} ll_name_pkt_t;

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_SET */
    uint8_t  version;
    uint8_t  gate_id;
    uint16_t seq;
    uint8_t  laps;      /* target laps for the finish flag */
    uint8_t  flags;     /* LL_SET_HOLESHOT */
    uint8_t  countdown; /* seconds */
    uint16_t min_lap_ms;
} ll_set_pkt_t;

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_SYNCREQ */
    uint8_t  version;
    uint8_t  gate_id;
    uint16_t seq;
} ll_syncreq_pkt_t;

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_SYNC */
    uint8_t  version;
    uint8_t  gate_id;
    uint16_t seq;       /* the request's seq */
    uint8_t  meta_rev;
    uint8_t  laps, flags, countdown;
    uint16_t min_lap_ms;
    char     name[LL_MAX_PILOTS][LL_NAME_LEN];
    uint8_t  rx[LL_MAX_PILOTS];  /* receiver per pilot: 0 = the gate itself, 1..4 = node */
    int8_t   trim[LL_RECEIVERS]; /* receiver trims, see ll_rxcal_t */
} ll_sync_pkt_t;

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_RXMAP */
    uint8_t  version;
    uint8_t  gate_id;
    uint16_t seq;
    uint8_t  rx[LL_MAX_PILOTS];
} ll_rxmap_pkt_t;

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_PAIR */
    uint8_t  version;
    uint8_t  net;       /* the network to join, 1..254 */
    uint8_t  region;    /* the region the base is on (the gate hears it, so it is already on it) */
    uint16_t tag;       /* random per pairing session: a repeated offer is answered, not re-applied */
} ll_pair_pkt_t;

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_PAIRACK */
    uint8_t  version;
    uint8_t  gate_id;
    uint8_t  net;       /* the network joined */
    uint16_t tag;       /* the offer's tag */
} ll_pairack_pkt_t;

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_NET */
    uint8_t  version;
    uint8_t  gate_id;   /* 0xFF = every gate */
    uint16_t seq;
    uint8_t  net;       /* 0 = back to the open network */
    uint8_t  region;
} ll_net_pkt_t;

typedef struct {
    uint8_t  magic;     /* LL_MAGIC_SIM */
    uint8_t  version;
    uint8_t  gate_id;
    uint16_t seq;
    uint8_t  pilot;     /* 1..8: starts on whichever receiver scans this pilot */
} ll_sim_pkt_t;

#pragma pack(pop)

#define LL_CAL_NOISE 0
#define LL_CAL_PEAK  1
/* Fly-by: each pilot flies through the gate once. The gate sets the thresholds of every pilot it
 * saw pass and answers lo = its quiet level, hi = the pass's peak, avg = 1 if the pass was
 * seen and the thresholds were set, 0 if not. Ends early once every pilot asked for is done. */
#define LL_CAL_AUTO  2
#define LL_CAL_AUTO_MAX_S 60
/* Receivers: one transmitter, on any channel, near the gate. The gate finds it, reads it on every
 * receiver and trims them to their average. Answered with an ll_rxcal_t. */
#define LL_CAL_RX       3
#define LL_CAL_RX_RESET 4  /* all trims back to 0 */

#define LL_CFG_SAVE 0x01

_Static_assert(sizeof(ll_pass_t) == 13, "ll_pass_t layout");
_Static_assert(sizeof(ll_pass_pkt_t) == 49, "ll_pass_pkt_t layout");
_Static_assert(sizeof(ll_ack_pkt_t) == 8, "ll_ack_pkt_t layout");
_Static_assert(sizeof(ll_status_pkt_t) == 48, "ll_status_pkt_t layout");
_Static_assert(sizeof(ll_cfg_pkt_t) == 11, "ll_cfg_pkt_t layout");
_Static_assert(sizeof(ll_cal_req_t) == 8, "ll_cal_req_t layout");
_Static_assert(sizeof(ll_cal_res_t) == 30, "ll_cal_res_t layout");
_Static_assert(sizeof(ll_rxcal_t) == 20, "ll_rxcal_t layout");
_Static_assert(sizeof(ll_live_req_t) == 6, "ll_live_req_t layout");
_Static_assert(sizeof(ll_live_pkt_t) == 22, "ll_live_pkt_t layout");
_Static_assert(sizeof(ll_name_pkt_t) == 18, "ll_name_pkt_t layout");
_Static_assert(sizeof(ll_set_pkt_t) == 10, "ll_set_pkt_t layout");
_Static_assert(sizeof(ll_syncreq_pkt_t) == 5, "ll_syncreq_pkt_t layout");
_Static_assert(sizeof(ll_sync_pkt_t) == 120, "ll_sync_pkt_t layout");
_Static_assert(sizeof(ll_rxmap_pkt_t) == 13, "ll_rxmap_pkt_t layout");
_Static_assert(sizeof(ll_sim_pkt_t) == 6, "ll_sim_pkt_t layout");
_Static_assert(sizeof(ll_pair_pkt_t) == 6, "ll_pair_pkt_t layout");
_Static_assert(sizeof(ll_pairack_pkt_t) == 6, "ll_pairack_pkt_t layout");
_Static_assert(sizeof(ll_net_pkt_t) == 7, "ll_net_pkt_t layout");
