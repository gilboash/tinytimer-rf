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
  { /* clean floor, rise, fall */
    int v[] = {10, 9, 10, 11, 30, 60, 90, 60, 30, 10};
    cal_auto_init(&s, 10); CHECK(feed(&s, v, 10) == CAL_DONE); CHECK(s.floor == 9); CHECK(s.peak == 90); }
  { /* spike below the rise gate is ignored */
    int v[] = {10, 10, 17, 10, 10}; /* 17 < 10 + 8 */
    cal_auto_init(&s, 10); CHECK(feed(&s, v, 5) == CAL_WAIT_RISE); CHECK(s.floor == 10); }
  { /* never rises */
    cal_auto_init(&s, 20); for (int i = 0; i < 1000; i++) cal_auto_step(&s, (uint8_t)(20 + rand() % 4));
    CHECK(s.state == CAL_WAIT_RISE); }
  { /* slow drift down of the floor, then a pass: floor follows the drift */
    cal_auto_init(&s, 40); for (int i = 0; i < 30; i++) cal_auto_step(&s, (uint8_t)(40 - i)); /* ends at 11 */
    CHECK(s.state == CAL_WAIT_RISE && s.floor == 11);
    int v[] = {60, 80, 50, 20}; CHECK(feed(&s, v, 4) == CAL_DONE); CHECK(s.floor == 11 && s.peak == 80); }
  { /* slow drift up never trips the gate when each step is small, but the floor stays at the minimum */
    cal_auto_init(&s, 10); for (int i = 0; i < 7; i++) cal_auto_step(&s, (uint8_t)(10 + i));
    CHECK(s.state == CAL_WAIT_RISE && s.floor == 10); }
  { /* plateau then fall: stays PASSING on the plateau, dip above half does not end it */
    int v[] = {10, 50, 100, 100, 100, 70, 100, 100, 54}; /* half of 10..100 = 55 */
    cal_auto_init(&s, 10); CHECK(feed(&s, v, 8) == CAL_PASSING); CHECK(s.peak == 100);
    CHECK(feed(&s, v + 8, 1) == CAL_DONE); }
  { /* DONE is final */
    int v[] = {10, 50, 10, 200}; cal_auto_init(&s, 10); feed(&s, v, 4); CHECK(s.state == CAL_DONE && s.peak == 50); }
  printf(fails ? "%d FAILED\n" : "all ok\n", fails);
  return fails != 0;
}
