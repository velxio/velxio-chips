/*
 * The four config structs, and pin_watch_config_t, with positional
 * initializers, as many Wokwi chips write them. They compile only if the
 * fields are in Wokwi's order and of its types:
 *   i2c_config_t   { user_data, address, scl, sda, connect, read, write, disconnect, reserved }
 *   uart_config_t  { user_data, rx, tx, baud_rate, rx_data, write_done, reserved }
 *   spi_config_t   { user_data, sck, mosi, miso, mode, done, reserved }
 *   timer_config_t { user_data, callback, reserved }
 * The checker fails a probe that compiles with a warning, which is what a
 * pointer landing in the wrong field gives in C.
 */
#include "wokwi-api.h"

typedef struct {
  uint8_t last;
  uint8_t spi_buffer[4];
} chip_t;

static chip_t chip;

static bool on_connect(void *user_data, uint32_t address, bool read) {
  (void)user_data;
  (void)read;
  return address == 0x42;
}
static uint8_t on_read(void *user_data) { return ((chip_t *)user_data)->last; }
static bool on_write(void *user_data, uint8_t data) {
  ((chip_t *)user_data)->last = data;
  return true;
}
static void on_disconnect(void *user_data) { (void)user_data; }
static void on_rx(void *user_data, uint8_t byte) { ((chip_t *)user_data)->last = byte; }
static void on_write_done(void *user_data) { (void)user_data; }
static void on_spi_done(void *user_data, uint8_t *buffer, uint32_t count) {
  (void)count;
  ((chip_t *)user_data)->last = buffer[0];
}
static void on_timer(void *user_data) { (void)user_data; }
static void on_pin(void *user_data, pin_t pin, uint32_t value) {
  (void)pin;
  ((chip_t *)user_data)->last = (uint8_t)value;
}

void chip_init(void) {
  pin_t scl = pin_init("SCL", INPUT);
  pin_t sda = pin_init("SDA", INPUT);
  pin_t rx = pin_init("RX", INPUT);
  pin_t tx = pin_init("TX", OUTPUT);
  pin_t cs = pin_init("CS", INPUT);
  pin_t sck = pin_init("SCK", INPUT);
  pin_t mosi = pin_init("MOSI", INPUT);
  pin_t miso = pin_init("MISO", OUTPUT);

  const i2c_config_t i2c = { &chip, 0x42, scl, sda, on_connect, on_read, on_write, on_disconnect };
  const uart_config_t uart = { &chip, rx, tx, 115200, on_rx, on_write_done };
  const spi_config_t spi = { &chip, sck, mosi, miso, 0, on_spi_done };
  const timer_config_t timer = { &chip, on_timer };
  const pin_watch_config_t watch = { &chip, FALLING, on_pin };

  i2c_dev_t i2c_dev = i2c_init(&i2c);
  uart_dev_t uart_dev = uart_init(&uart);
  spi_dev_t spi_dev = spi_init(&spi);
  timer_t timer_dev = timer_init(&timer);
  (void)i2c_dev;
  (void)uart_dev;
  pin_watch(cs, &watch);
  spi_start(spi_dev, chip.spi_buffer, sizeof chip.spi_buffer);
  timer_start(timer_dev, 100, true);
}
