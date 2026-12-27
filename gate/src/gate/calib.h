/* Calibration runs, started from LoRa (lap_link.h, LL_CAL_*) or USB (CAL ...) and stepped by the
 * master's loop. One at a time. GPL-3.0-or-later. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "gate.h"
#include "lap_link.h"

#ifdef __cplusplus
extern "C" {
#endif

/* secs: how long to measure (0 = the usual); pilots: LL_CAL_AUTO only. False if one is running,
 * or there is nothing to calibrate. */
bool calib_start(uint8_t kind, unsigned secs, uint8_t pilots);
bool calib_active(void);
/* True once, when a run has ended. A receiver run fills rx (all but the packet header), the
 * others res. */
bool calib_tick(uint8_t *kind, gate_cal_t *res, ll_rxcal_t *rx);

#ifdef __cplusplus
}
#endif
