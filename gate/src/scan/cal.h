/* Calibration maths, target independent (tests/cal_test.c). GPL-3.0-or-later.
 *
 * Fly-by (one seat): a pilot flies through the gate once and the seat's quiet level and peak come
 * out. Started from HarelZrihen's port of Chorus32's threshold setup, with what a track needs:
 *   - quiet is the level the seat stays under CAL_QUIET_PCT of the time, so flying near the gate
 *     on the rest of the lap counts as quiet;
 *   - a pass must stand CAL_MIN_SPAN above quiet and be over (back under halfway for CAL_OVER_MS).
 *     A higher peak that comes later replaces it;
 *   - a peak has to last two time slots, so a spike is not one;
 *   - a peak while another pilot is much stronger is that pilot leaking in, not this one.
 *
 * Receiver trim: receivers read the same transmitter a few dB apart (antenna, cable, board). A
 * trim is a gain on the signal: level codes are dB of (S+N)/N, so it moves strong signals by
 * its full value and leaves noise nearly alone. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define CAL_QUIET_PCT 75
#define CAL_MIN_SPAN  40   /* codes, 10 dB */
#define CAL_OVER_MS   1000
#define CAL_SLOT_MS   20
#define CAL_LEAK      24   /* codes, 6 dB: another pilot this much stronger is the real source */

typedef struct {
    uint16_t hist[64];     /* samples per dB */
    uint8_t quiet, peak;
    uint8_t slot_min, prev_min, slot_other, prev_other;
    uint32_t slot_ms, above_ms; /* above_ms: last time at or over halfway */
    bool any;
} cal_fly_t;

void cal_fly_init(cal_fly_t *s);
/* One filtered level (0 = none) at t_ms; other = the strongest other pilot's recent level. */
void cal_fly_step(cal_fly_t *s, uint32_t t_ms, uint8_t level, uint8_t other);
/* Refresh the quiet level; true once a pass has been seen to its end. */
bool cal_fly_done(cal_fly_t *s, uint32_t now_ms);
/* Thresholds from a quiet level and a peak: 60 % and 35 % of the way up. */
void cal_thresholds(uint8_t quiet, uint8_t peak, uint8_t *enter, uint8_t *exit_);

#define CAL_TRIM_MAX 48    /* codes, 12 dB */
/* map[raw level] = level with a trim (codes, 0.25 dB) applied. Never decreasing; 0 stays 0. */
void cal_trim_map(uint8_t map[256], int trim);
/* The lowest raw level that maps to at least `level` (1..254): a threshold on the raw scale. */
uint8_t cal_trim_unmap(const uint8_t map[256], uint8_t level);
