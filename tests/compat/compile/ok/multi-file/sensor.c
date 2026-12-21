/* The second source file of the multi-file probe: see main.c. */
#include "wokwi-api.h"

static uint8_t buffer[2];

static void on_select(void *user_data, pin_t pin, uint32_t value) {
  (void)user_data;
  (void)pin;
  (void)value;
}

void sensor_setup(pin_t cs) {
  const spi_config_t spi = { 0, pin_init("SCK", INPUT), pin_init("MOSI", INPUT), pin_init("MISO", OUTPUT), 0, 0 };
  const pin_watch_config_t watch = { 0, BOTH, on_select };
  const uart_config_t uart = { 0, pin_init("RX2", INPUT), pin_init("TX2", OUTPUT), 9600, 0, 0 };
  spi_start(spi_init(&spi), buffer, sizeof buffer);
  pin_watch(cs, &watch);
  uart_write(uart_init(&uart), buffer, sizeof buffer);
}
