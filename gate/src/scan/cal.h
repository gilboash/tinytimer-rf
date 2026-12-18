/* Fly-by threshold calibration for one seat (after Chorus32's "threshold setup"). Target
 * independent. GPL-3.0-or-later.
 *
 * Fed the seat's filtered level code (4 codes per dB above the noise floor): noise is the
 * highest level seen while waiting that stayed below the rise gate (noise + CAL_RISE_MIN).
 * A pass starts after CAL_SUSTAIN samples in a row at or above the gate (a single noisy
 * sample is not a pilot), peak is the highest level since, and the pass is over after
 * CAL_SUSTAIN samples in a row below halfway between noise and peak. A span under
 * 2 * CAL_RISE_MIN was not a pilot: back to waiting. */
#pragma once
#include <stdint.h>

#define CAL_RISE_MIN 8 /* codes = 2 dB: smaller bumps are noise, not a pilot */
#define CAL_SUSTAIN  3 /* samples in a row (~60 ms at 50 samples/s) */

typedef enum { CAL_WAIT_RISE, CAL_PASSING, CAL_DONE } cal_state_t;
typedef struct { uint8_t noise, peak, n; cal_state_t state; /* n: samples in a row for the next change */ } cal_auto_t;

void cal_auto_init(cal_auto_t *st, uint8_t level);
cal_state_t cal_auto_step(cal_auto_t *st, uint8_t level);
