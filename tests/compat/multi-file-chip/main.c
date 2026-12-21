/*
 * Wokwi-compat fixture: a chip made of two source files, main.c and bus.c,
 * that both include wokwi-api.h. The state the compat keeps (the select pin,
 * the watched pins, the UART slots) is weak data, so the two files share one
 * copy of it:
 *   - main.c registers CS, and bus.c's spi_init hands it to the host;
 *   - main.c watches IN, and bus.c's watch on IN is refused;
 *   - main.c's uart_init takes slot 0, and bus.c's takes slot 1.
 * Both files also carry the compat's weak chip_setup; one is kept, and
 * chip_init runs once.
 */
#include "wokwi-api.h"
#include "bus.h"

#define HOOK(name) __attribute__((export_name(#name)))

static uint32_t init_runs;
static uint32_t in_calls;
static bool main_watch;
static uart_dev_t main_uart;

static void on_in(void *user_data, pin_t pin, uint32_t value) {
  (void)user_data;
  (void)pin;
  (void)value;
  in_calls++;
}

void chip_init(void) {
  pin_t in = pin_init("IN", INPUT);
  pin_init("CS", INPUT);
  const pin_watch_config_t watch = { 0, BOTH, on_in };
  const uart_config_t uart = { 0, pin_init("RX", INPUT), pin_init("TX", OUTPUT), 9600, 0, 0 };
  init_runs++;
  main_watch = pin_watch(in, &watch);
  main_uart = uart_init(&uart);
  bus_setup(in);
}

HOOK(test_init_runs) uint32_t test_init_runs(void) { return init_runs; }
HOOK(test_main_watch) bool test_main_watch(void) { return main_watch; }
HOOK(test_main_uart) uart_dev_t test_main_uart(void) { return main_uart; }
HOOK(test_in_calls) uint32_t test_in_calls(void) { return in_calls; }
