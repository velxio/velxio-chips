/*
 * A chip of two source files that both include wokwi-api.h, linked into one
 * module. Each file carries the compat's weak chip_setup and its weak state
 * (the select pin, the watched pins, the UART slots); the link keeps one of
 * each instead of failing on a duplicate symbol. The suite
 * tests/compat/multi-file.test.js runs a chip built this way.
 */
#include "wokwi-api.h"

void sensor_setup(pin_t cs);

void chip_init(void) {
  pin_t cs = pin_init("CS", INPUT);
  const uart_config_t uart = { 0, pin_init("RX", INPUT), pin_init("TX", OUTPUT), 9600, 0, 0 };
  uart_init(&uart);
  sensor_setup(cs);
}
