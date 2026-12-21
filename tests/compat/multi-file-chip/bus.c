/* The second source file of multi-file-chip: see main.c. */
#include "wokwi-api.h"
#include "bus.h"

#define HOOK(name) __attribute__((export_name(#name)))

static uint32_t bus_in_calls;
static bool bus_watch;
static uart_dev_t bus_uart;

static void on_in_too(void *user_data, pin_t pin, uint32_t value) {
  (void)user_data;
  (void)pin;
  (void)value;
  bus_in_calls++;
}

void bus_setup(pin_t in) {
  const spi_config_t spi = { 0, pin_init("SCK", INPUT), pin_init("MOSI", INPUT), pin_init("MISO", OUTPUT), 0, 0 };
  const pin_watch_config_t watch = { 0, BOTH, on_in_too };
  const uart_config_t uart = { 0, pin_init("RX2", INPUT), pin_init("TX2", OUTPUT), 9600, 0, 0 };
  spi_init(&spi);
  bus_watch = pin_watch(in, &watch);
  bus_uart = uart_init(&uart);
}

HOOK(test_bus_watch) bool test_bus_watch(void) { return bus_watch; }
HOOK(test_bus_uart) uart_dev_t test_bus_uart(void) { return bus_uart; }
HOOK(test_bus_in_calls) uint32_t test_bus_in_calls(void) { return bus_in_calls; }
