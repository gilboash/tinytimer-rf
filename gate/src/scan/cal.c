/* Fly-by calibration state machine, see cal.h. GPL-3.0-or-later. */
#include "cal.h"
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#else
#define IRAM_ATTR /* host builds (test/) */
#endif

IRAM_ATTR void cal_auto_init(cal_auto_t *st, uint8_t level) {
    st->floor = st->peak = level;
    st->state = CAL_WAIT_RISE;
}

IRAM_ATTR cal_state_t cal_auto_step(cal_auto_t *st, uint8_t level) {
    switch (st->state) {
    case CAL_WAIT_RISE:
        if (level < st->floor) st->floor = level;
        if (level >= st->floor + CAL_RISE_MIN) { st->state = CAL_PASSING; st->peak = level; }
        break;
    case CAL_PASSING:
        if (level > st->peak) st->peak = level;
        if (2 * (int)level < st->floor + st->peak) st->state = CAL_DONE;
        break;
    case CAL_DONE: break;
    }
    return st->state;
}
