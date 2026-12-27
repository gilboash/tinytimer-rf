/* Calibration runs, see calib.h. GPL-3.0-or-later. */
#include <string.h>
#include "esp_timer.h"
#include "calib.h"
#include "cal.h"
#include "link.h"
#include "node_link.h"

/* Receiver calibration. The transmitter can be on any channel: three coarse steps cover the band
 * every 12 MHz, a fine one finds its centre, then every receiver measures that one frequency. */
#define COARSE_STEPS 3
#define COARSE_FIRST_MHZ 5650
#define COARSE_SEAT_MHZ 37
#define COARSE_STEP_MHZ 12
#define FINE_STEP_MHZ 3
#define BAND_LO_MHZ 5645
#define BAND_HI_MHZ 5945
#define SETTLE_MS 500      /* every receiver has the new frequencies (polled every 50 ms) and a level */
#define SEARCH_MS 700
#define MIN_LEVEL 40       /* codes, 10 dB at the low gain: weaker is not a transmitter near the gate */

static uint8_t kind;
static volatile bool active;
static uint32_t end_ms, measure_ms;
static uint8_t step;       /* 0..COARSE_STEPS-1 coarse, then fine, then the measurement */
static bool settling;
static uint16_t freq[GATE_SEATS], best_mhz;
static uint32_t best_sum;

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static bool tune(void) {
    settling = true;
    end_ms = now_ms() + SETTLE_MS;
    return gate_sweep(freq);
}

static void set_coarse(void) {
    for (unsigned j = 0; j < GATE_SEATS; j++)
        freq[j] = (uint16_t)(COARSE_FIRST_MHZ + step * COARSE_STEP_MHZ + j * COARSE_SEAT_MHZ);
}

bool calib_start(uint8_t k, unsigned secs, uint8_t pilots) {
    if (active || node_link_role()) return false;
    kind = k;
    uint32_t ms = secs * 1000;
    switch (k) {
    case LL_CAL_NOISE:
    case LL_CAL_PEAK:
        gate_cal_start();
        end_ms = now_ms() + (!ms ? 4000 : ms > 10000 ? 10000 : ms);
        break;
    case LL_CAL_AUTO:
        if (!gate_fly_start(pilots)) return false;
        end_ms = now_ms() + (!ms || ms > LL_CAL_AUTO_MAX_S * 1000 ? LL_CAL_AUTO_MAX_S * 1000 : ms);
        break;
    case LL_CAL_RX:
        if (!gate_metric_is_snr()) return false;
        measure_ms = !ms ? 8000 : ms > 10000 ? 10000 : ms;
        step = 0;
        best_sum = best_mhz = 0;
        set_coarse();
        if (!tune()) return false;
        break;
    case LL_CAL_RX_RESET:
        gate_set_trims((const int8_t[GATE_RECEIVERS]){0});
        end_ms = now_ms();
        break;
    default:
        return false;
    }
    active = true;
    return true;
}

bool calib_active(void) { return active; }

/* The strongest seat of this step, summed over the receivers. */
static void take_best(void) {
    for (unsigned j = 0; j < GATE_SEATS; j++) {
        if (!freq[j]) continue;
        uint32_t sum = 0;
        for (unsigned r = 0; r < GATE_RECEIVERS; r++) sum += gate_sweep_mean(r, j);
        if (sum > best_sum) {
            best_sum = sum;
            best_mhz = freq[j];
        }
    }
}

static void finish_rx(ll_rxcal_t *o) {
    int8_t trim[GATE_RECEIVERS];
    gate_get_trims(trim);
    int sum = 0, n = 0;
    for (unsigned r = 0; r < GATE_RECEIVERS; r++) {
        o->raw[r] = gate_sweep_mean(r, 0);
        if (o->raw[r] < MIN_LEVEL) continue;
        o->ok |= (uint8_t)(1u << r);
        sum += o->raw[r];
        n++;
    }
    gate_sweep(NULL);
    if (n) {
        int ref = (sum + n / 2) / n;
        o->freq_mhz = best_mhz;
        for (unsigned r = 0; r < GATE_RECEIVERS; r++) {
            if (!((o->ok >> r) & 1)) continue;
            int t = ref - o->raw[r];
            if (t > CAL_TRIM_MAX || t < -CAL_TRIM_MAX) o->ok &= (uint8_t)~(1u << r);  /* a fault, not a tolerance: say so */
            else trim[r] = (int8_t)t;
        }
        gate_set_trims(trim);
    }
}

static bool tick_rx(uint32_t now) {
    if (settling) {
        settling = false;
        gate_sweep_clear();
        end_ms = now + (step > COARSE_STEPS ? measure_ms : SEARCH_MS);
        return false;
    }
    if (step > COARSE_STEPS) return true;
    if (step == COARSE_STEPS) best_sum = 0;  /* the fine step decides on its own */
    take_best();
    step++;
    if (step < COARSE_STEPS) set_coarse();
    else {
        uint16_t mid = best_mhz;
        for (unsigned j = 0; j < GATE_SEATS; j++) {
            int f = step == COARSE_STEPS ? mid + ((int)j - 4) * FINE_STEP_MHZ : j ? 0 : mid;
            freq[j] = f < BAND_LO_MHZ || f > BAND_HI_MHZ ? 0 : (uint16_t)f;
        }
    }
    tune();
    return false;
}

static void print_result(const gate_cal_t *c, const ll_rxcal_t *o) {
    if (kind >= LL_CAL_RX) {
        link_printf("CALRES {\"kind\":%u,\"freq\":%u,\"raw\":[%u,%u,%u,%u,%u],\"trim\":[%d,%d,%d,%d,%d],\"ok\":%u,\"online\":%u}\n", kind,
                    o->freq_mhz, o->raw[0], o->raw[1], o->raw[2], o->raw[3], o->raw[4], o->trim[0], o->trim[1],
                    o->trim[2], o->trim[3], o->trim[4], o->ok, o->online);
        return;
    }
#define A8(a) a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]
    link_printf("CALRES {\"kind\":%u,\"lo\":[%u,%u,%u,%u,%u,%u,%u,%u],\"avg\":[%u,%u,%u,%u,%u,%u,%u,%u],\"hi\":[%u,%u,%u,%u,%u,%u,%u,%u]}\n",
                kind, A8(c->lo), A8(c->avg), A8(c->hi));
}

bool calib_tick(uint8_t *k, gate_cal_t *res, ll_rxcal_t *rx) {
    if (!active) return false;
    uint32_t now = now_ms();
    bool over = (int32_t)(now - end_ms) >= 0;
    if (kind == LL_CAL_AUTO) {
        static uint32_t next;
        if (!over && (int32_t)(now - next) < 0) return false;
        next = now + 100;
        if (!gate_fly_done() && !over) return false;
        gate_fly_finish(res);
    } else {
        if (!over) return false;
        if (kind == LL_CAL_RX && !tick_rx(now)) return false;
        if (kind >= LL_CAL_RX) {
            memset(rx, 0, sizeof(*rx));
            if (kind == LL_CAL_RX) finish_rx(rx);
            rx->kind = kind;
            gate_get_trims(rx->trim);
            rx->online = (uint8_t)(node_link_online_mask() << 1 | 1);
        } else gate_cal_finish(res);
    }
    *k = kind;
    print_result(res, rx);
    active = false;
    return true;
}
