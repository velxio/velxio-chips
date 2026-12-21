/*
 * Wokwi-compat fixture: timer_config_t written the way many Wokwi chips
 * write it, with positional initializers: { user_data, callback }. Two
 * timers share one callback and tell themselves apart by their user_data.
 * Also timer_start_ns_d and get_sim_nanos / get_sim_nanos_d, read inside
 * the callback.
 */
#include "wokwi-api.h"

#define HOOK(name) __attribute__((export_name(#name)))

typedef struct {
  uint32_t fired;
  uint64_t at;
  double at_d;
} tick_t;

static tick_t tick_a;
static tick_t tick_b;
static timer_t timer_a;
static timer_t timer_b;

static void on_tick(void *user_data) {
  tick_t *tick = (tick_t *)user_data;
  tick->fired++;
  tick->at = get_sim_nanos();
  tick->at_d = get_sim_nanos_d();
}

void chip_init(void) {
  const timer_config_t a = { &tick_a, on_tick };
  const timer_config_t b = { &tick_b, on_tick };
  timer_a = timer_init(&a);
  timer_b = timer_init(&b);
  timer_start(timer_a, 250, false); /* 250 us */
}

HOOK(test_start_b_ns_d) void test_start_b_ns_d(double nanos) { timer_start_ns_d(timer_b, nanos, false); }
HOOK(test_fired_a) uint32_t test_fired_a(void) { return tick_a.fired; }
HOOK(test_fired_b) uint32_t test_fired_b(void) { return tick_b.fired; }
HOOK(test_at_a) uint64_t test_at_a(void) { return tick_a.at; }
HOOK(test_at_b) uint64_t test_at_b(void) { return tick_b.at; }
HOOK(test_at_b_d) double test_at_b_d(void) { return tick_b.at_d; }
