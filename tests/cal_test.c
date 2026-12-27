/* Host test: fly-by detection and receiver trims (gate/src/scan/cal.c).
 * cc -std=gnu11 -Igate/src/scan tests/cal_test.c gate/src/scan/cal.c -lm -o /tmp/cal_test && /tmp/cal_test */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "cal.h"
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static uint32_t t;
static bool done;
/* `ms` of a level (+-1 dB of noise) every `dt` ms, asking for the verdict as the firmware does */
static void run(cal_fly_t *s, int ms, int dt, int level, int other) {
    for (int k = 0; k < ms; k += dt, t += (uint32_t)dt) {
        int v = level + rand() % 9 - 4;
        cal_fly_step(s, t, (uint8_t)(v < 1 ? 1 : v > 254 ? 254 : v), (uint8_t)other);
        done = cal_fly_done(s, t);
    }
}
/* A crossing: up to peak and down again, 6 dB lower for every doubling of the distance. */
static void pass(cal_fly_t *s, int dt, int peak, int half_ms) {
    for (int k = -1500; k <= 1500; k += dt, t += (uint32_t)dt) {
        double d = sqrt(1.0 + (double)k * k / ((double)half_ms * half_ms));
        int v = (int)(peak - 80.0 * log10(d));
        cal_fly_step(s, t, (uint8_t)(v < 6 ? 6 : v), 0);
        done = cal_fly_done(s, t);
    }
}

int main(void) {
    cal_fly_t s;
    static const int rates[] = {2, 10, 50};  /* the gate's own seats; receivers are polled every 50 ms */
    for (unsigned r = 0; r < 3; r++) {
        int dt = rates[r];
        cal_fly_init(&s); done = false; run(&s, 8000, dt, 6, 0); CHECK(!done);  /* noise only */
        pass(&s, dt, 170, 100); run(&s, 1500, dt, 6, 0);
        CHECK(done); CHECK(s.peak >= 158 && s.peak <= 170); CHECK(s.quiet <= 24);
        /* passing by, 15 dB weaker, before the real pass: the real one wins */
        cal_fly_init(&s); run(&s, 6000, dt, 6, 0); pass(&s, dt, 110, 400); run(&s, 2000, dt, 6, 0);
        pass(&s, dt, 170, 100); run(&s, 1500, dt, 6, 0); CHECK(done && s.peak >= 158);
        /* an 8 dB bump is nothing */
        cal_fly_init(&s); run(&s, 6000, dt, 6, 0); run(&s, 1000, dt, 38, 0); run(&s, 3000, dt, 6, 0); CHECK(!done);
        /* switched on and left on in the gate: not a pass until it leaves */
        cal_fly_init(&s); run(&s, 20000, dt, 6, 0); run(&s, 3000, dt, 160, 0); CHECK(!done);
        run(&s, 1500, dt, 6, 0); CHECK(done);
        /* another pilot's pass leaking in 30 dB down */
        cal_fly_init(&s); run(&s, 6000, dt, 6, 0); run(&s, 400, dt, 60, 180); run(&s, 3000, dt, 6, 0); CHECK(!done);
    }
    cal_fly_init(&s); run(&s, 5000, 50, 6, 0);  /* one sample spike */
    cal_fly_step(&s, t, 180, 0); t += 50; run(&s, 3000, 50, 6, 0); CHECK(!done);
    cal_fly_init(&s); CHECK(!cal_fly_done(&s, 5));  /* nothing fed */

    uint8_t en, ex;
    cal_thresholds(10, 170, &en, &ex); CHECK(en == 106 && ex == 66);

    uint8_t m[256];
    cal_trim_map(m, 0); for (int v = 0; v < 255; v++) CHECK(m[v] == v);
    for (int trim = -CAL_TRIM_MAX; trim <= CAL_TRIM_MAX; trim += 4) {
        cal_trim_map(m, trim);
        CHECK(m[0] == 0 && m[1] >= 1);
        for (int v = 1; v < 256; v++) CHECK(m[v] >= m[v - 1] && m[v] <= 254);
        CHECK(abs(m[150] - (150 + trim)) <= 1);               /* strong: the full trim */
        if (abs(trim) <= 12) CHECK(abs(m[4] - 4) <= 5);       /* 1 dB of noise: about nothing */
        for (int lv = 20; lv < 200; lv++) {                   /* a threshold means the same on both scales */
            uint8_t raw = cal_trim_unmap(m, (uint8_t)lv);
            if (m[raw] >= lv) CHECK(m[raw - 1] < lv);
        }
    }
    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
