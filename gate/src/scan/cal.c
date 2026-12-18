/* Fly-by calibration state machine, see cal.h. GPL-3.0-or-later. */
#include "cal.h"
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#else
#define IRAM_ATTR /* host builds (test/) */
#endif

IRAM_ATTR void cal_auto_init(cal_auto_t *st, uint8_t level) {
    st->noise = st->peak = level;
    st->n = 0;
    st->state = CAL_WAIT_RISE;
}

IRAM_ATTR cal_state_t cal_auto_step(cal_auto_t *st, uint8_t level) {
    switch (st->state) {
    case CAL_WAIT_RISE:
        if ((int)level >= st->noise + CAL_RISE_MIN) {
            if (!st->n || level > st->peak) st->peak = level;
            if (++st->n >= CAL_SUSTAIN) { st->state = CAL_PASSING; st->n = 0; }
        } else {
            st->n = 0;
            if (level > st->noise) st->noise = level;
        }
        break;
    case CAL_PASSING:
        if (level > st->peak) st->peak = level;
        if (2 * (int)level >= st->noise + st->peak) { st->n = 0; break; }
        if (++st->n < CAL_SUSTAIN) break;
        st->n = 0;
        if (st->peak - st->noise >= 2 * CAL_RISE_MIN) st->state = CAL_DONE;
        else { st->state = CAL_WAIT_RISE; st->noise = st->peak; } /* too small: it was noise */
        break;
    case CAL_DONE: break;
    }
    return st->state;
}
