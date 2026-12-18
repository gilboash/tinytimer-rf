/* Fly-by threshold calibration for one seat (after Chorus32's "threshold setup"). Target
 * independent. GPL-3.0-or-later.
 *
 * Fed the seat's filtered level code (4 codes per dB above the noise floor): the floor is
 * the lowest level seen before the pass, the rise gate is floor + CAL_RISE_MIN, the peak
 * is the highest level since the rise, and the pass is over once the level falls below
 * halfway between floor and peak. */
#pragma once
#include <stdint.h>

#define CAL_RISE_MIN 8 /* codes = 2 dB: smaller bumps are noise, not a pilot */

typedef enum { CAL_WAIT_RISE, CAL_PASSING, CAL_DONE } cal_state_t;
typedef struct { uint8_t floor, peak; cal_state_t state; } cal_auto_t;

void cal_auto_init(cal_auto_t *st, uint8_t level);
cal_state_t cal_auto_step(cal_auto_t *st, uint8_t level);
