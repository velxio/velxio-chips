/*
 * Wokwi-compat fixture: one watch per pin. chip_init watches IN; the suite
 * then asks for a second watch on IN (refused: false), stops the watch, and
 * watches again (accepted). Each watch logs into its own record, so the
 * suite sees which callbacks ran for an edge, and how many times.
 */
#include "wokwi-api.h"

#define HOOK(name) __attribute__((export_name(#name)))

typedef struct {
  uint32_t calls;
  uint32_t last_value;
  pin_t last_pin;
} watch_log_t;

static watch_log_t first_log;
static watch_log_t second_log;
static watch_log_t other_log;
static pin_t in;
static pin_t other;
static bool first_watch;

static void on_change(void *user_data, pin_t pin, uint32_t value) {
  watch_log_t *log = (watch_log_t *)user_data;
  log->calls++;
  log->last_pin = pin;
  log->last_value = value;
}

static bool watch(pin_t pin, watch_log_t *log) {
  const pin_watch_config_t config = {
    .user_data = log,
    .edge = BOTH,
    .pin_change = on_change,
  };
  return pin_watch(pin, &config);
}

void chip_init(void) {
  in = pin_init("IN", INPUT);
  other = pin_init("OTHER", INPUT);
  first_watch = watch(in, &first_log);
}

HOOK(test_first_watch) bool test_first_watch(void) { return first_watch; }
HOOK(test_watch_again) bool test_watch_again(void) { return watch(in, &second_log); }
HOOK(test_watch_other) bool test_watch_other(void) { return watch(other, &other_log); }
HOOK(test_watch_no_pin) bool test_watch_no_pin(void) { return watch(NO_PIN, &other_log); }
HOOK(test_stop) void test_stop(void) { pin_watch_stop(in); }

HOOK(test_first_calls) uint32_t test_first_calls(void) { return first_log.calls; }
HOOK(test_second_calls) uint32_t test_second_calls(void) { return second_log.calls; }
HOOK(test_other_calls) uint32_t test_other_calls(void) { return other_log.calls; }
HOOK(test_second_last_value) uint32_t test_second_last_value(void) { return second_log.last_value; }
HOOK(test_second_last_pin) pin_t test_second_last_pin(void) { return second_log.last_pin; }
HOOK(test_in_pin) pin_t test_in_pin(void) { return in; }
