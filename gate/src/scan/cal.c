/* Calibration maths, see cal.h. GPL-3.0-or-later. */
#include <math.h>
#include <string.h>
#include "cal.h"
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#else
#define IRAM_ATTR /* host builds (tests/) */
#endif

void cal_fly_init(cal_fly_t *s) { memset(s, 0, sizeof(*s)); }

IRAM_ATTR void cal_fly_step(cal_fly_t *s, uint32_t t_ms, uint8_t level, uint8_t other) {
    if (!level) return;
    if (++s->hist[level >> 2] == UINT16_MAX)
        for (unsigned k = 0; k < 64; k++) s->hist[k] >>= 1;
    if (!s->any) {
        s->any = true;
        s->slot_ms = s->above_ms = t_ms;
        s->slot_min = level;
        s->slot_other = other;
        return;
    }
    if (t_ms - s->slot_ms >= CAL_SLOT_MS) {  /* slot over: what both it and the one before held */
        uint8_t held = s->slot_min < s->prev_min ? s->slot_min : s->prev_min;
        uint8_t o = s->slot_other > s->prev_other ? s->slot_other : s->prev_other;
        if (held > s->peak && (int)o < held + CAL_LEAK) s->peak = held;
        if (2 * (int)s->slot_min >= s->quiet + s->peak) s->above_ms = t_ms;
        s->prev_min = s->slot_min;
        s->prev_other = s->slot_other;
        s->slot_min = level;
        s->slot_other = other;
        s->slot_ms = t_ms;
    } else {
        if (level < s->slot_min) s->slot_min = level;
        if (other > s->slot_other) s->slot_other = other;
    }
}

bool cal_fly_done(cal_fly_t *s, uint32_t now_ms) {
    uint32_t n = 0, c = 0;
    for (unsigned k = 0; k < 64; k++) n += s->hist[k];
    if (!n) return false;
    unsigned k = 0;
    for (; k < 63; k++) {
        c += s->hist[k];
        if (c * 100 >= n * CAL_QUIET_PCT) break;
    }
    s->quiet = (uint8_t)(k * 4 + 3);
    return s->peak >= s->quiet + CAL_MIN_SPAN && (int32_t)(now_ms - s->above_ms) >= CAL_OVER_MS;
}

void cal_thresholds(uint8_t quiet, uint8_t peak, uint8_t *enter, uint8_t *exit_) {
    int span = peak > quiet ? peak - quiet : 0;
    *enter = (uint8_t)(quiet + (span * 60 + 50) / 100);
    *exit_ = (uint8_t)(quiet + (span * 35 + 50) / 100);
}

void cal_trim_map(uint8_t map[256], int trim) {
    float g = powf(10.0f, (float)trim / 40.0f);
    map[0] = 0;
    for (int v = 1; v < 256; v++) {
        int out = v;
        if (trim) {
            float sn = powf(10.0f, (float)v / 40.0f) - 1.0f;  /* S/N from (S+N)/N */
            out = (int)lroundf(40.0f * log10f(1.0f + g * sn));
        }
        map[v] = (uint8_t)(out < 1 ? 1 : out > 254 ? 254 : out);
    }
}

uint8_t cal_trim_unmap(const uint8_t map[256], uint8_t level) {
    for (int v = 1; v < 254; v++)
        if (map[v] >= level) return (uint8_t)v;
    return 254;
}
