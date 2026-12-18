/* Host test: fly-by calibration state machine (gate/src/scan/cal.c).
 * cc -std=gnu11 -Igate/src/scan tests/cal_auto_test.c gate/src/scan/cal.c -o /tmp/cal_auto_test && /tmp/cal_auto_test */
#include <stdio.h>
#include <stdlib.h>
#include "cal.h"
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static cal_state_t feed(cal_auto_t *s, const int *v, int n) { cal_state_t r = s->state; for (int i = 0; i < n; i++) r = cal_auto_step(s, (uint8_t)v[i]); return r; }
int main(void) {
  cal_auto_t s;
  { /* clean noise, sustained rise, fall */
    int v[] = {10, 9, 10, 11, 30, 60, 90, 60, 30, 10, 10, 10};
    cal_auto_init(&s, 10); CHECK(feed(&s, v, 12) == CAL_DONE); CHECK(s.noise == 11); CHECK(s.peak == 90); }
  { /* single above-gate samples (1, 9, 1 ...) are noise: no rise, no finish */
    cal_auto_init(&s, 1);
    for (int i = 0; i < 200; i++) cal_auto_step(&s, (uint8_t)(i % 2 ? 9 : 1));
    CHECK(s.state == CAL_WAIT_RISE); }
  { /* two in a row is still not enough */
    int v[] = {1, 20, 20, 1, 1}; cal_auto_init(&s, 1); CHECK(feed(&s, v, 5) == CAL_WAIT_RISE); CHECK(s.noise == 1); }
  { /* never rises */
    cal_auto_init(&s, 20); for (int i = 0; i < 1000; i++) cal_auto_step(&s, (uint8_t)(20 + rand() % 4));
    CHECK(s.state == CAL_WAIT_RISE); }
  { /* lo is the top of the noise below the gate, not the minimum */
    int v[] = {10, 4, 15, 12, 4}; cal_auto_init(&s, 10); feed(&s, v, 5); CHECK(s.noise == 15); }
  { /* transient dip during the pass does not end it; a sustained fall does */
    int v[] = {10, 60, 80, 100, 20, 90, 100, 20, 20}; /* half of 10..100 = 55 */
    cal_auto_init(&s, 10); CHECK(feed(&s, v, 8) == CAL_PASSING); CHECK(s.peak == 100);
    CHECK(feed(&s, v + 8, 1) == CAL_PASSING);
    int w[] = {20, 20}; CHECK(feed(&s, w, 2) == CAL_DONE); }
  { /* span under 4 dB: back to waiting, noise takes the peak */
    int v[] = {10, 20, 22, 20, 10, 10, 10}; cal_auto_init(&s, 10);
    CHECK(feed(&s, v, 7) == CAL_WAIT_RISE); CHECK(s.noise == 22); }
  { /* a real pass afterwards is still found */
    int v[] = {60, 80, 90, 80, 30, 30, 30}; CHECK(feed(&s, v, 7) == CAL_DONE); CHECK(s.noise == 22 && s.peak == 90); }
  { /* DONE is final */
    int v[] = {10, 50, 50, 50, 10, 10, 10, 200, 200, 200}; cal_auto_init(&s, 10); feed(&s, v, 10);
    CHECK(s.state == CAL_DONE && s.peak == 50); }
  { /* successive runs: init resets everything */
    int v[] = {10, 50, 50, 50, 10, 10, 10}; cal_auto_init(&s, 10); feed(&s, v, 7); CHECK(s.state == CAL_DONE);
    cal_auto_init(&s, 30); CHECK(s.state == CAL_WAIT_RISE && s.noise == 30 && s.peak == 30 && s.n == 0); }
  { /* extreme codes do not overflow */
    int v[] = {250, 255, 255, 255, 5, 5, 5}; cal_auto_init(&s, 0); CHECK(feed(&s, v, 7) == CAL_DONE); CHECK(s.peak == 255); }
  printf(fails ? "%d FAILED\n" : "all ok\n", fails);
  return fails != 0;
}
