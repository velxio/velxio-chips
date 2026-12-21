/*
 * The C++ form of positional-configs.c: the four config structs and
 * pin_watch_config_t with positional (aggregate) initializers. In C++ a
 * pointer in the wrong field is an error, not a warning.
 */
#include "wokwi-api.h"

namespace {

struct Chip {
  uint8_t last = 0;
  uint8_t spi_buffer[4] = {};
};

Chip chip;

bool on_connect(void *, uint32_t address, bool) { return address == 0x42; }
uint8_t on_read(void *user_data) { return static_cast<Chip *>(user_data)->last; }
bool on_write(void *user_data, uint8_t data) {
  static_cast<Chip *>(user_data)->last = data;
  return true;
}
void on_disconnect(void *) {}
void on_rx(void *user_data, uint8_t byte) { static_cast<Chip *>(user_data)->last = byte; }
void on_write_done(void *) {}
void on_spi_done(void *user_data, uint8_t *buffer, uint32_t) { static_cast<Chip *>(user_data)->last = buffer[0]; }
void on_timer(void *) {}
void on_pin(void *user_data, pin_t, uint32_t value) { static_cast<Chip *>(user_data)->last = static_cast<uint8_t>(value); }

}  // namespace

void chip_init(void) {
  pin_t scl = pin_init("SCL", INPUT);
  pin_t sda = pin_init("SDA", INPUT);
  pin_t rx = pin_init("RX", INPUT);
  pin_t tx = pin_init("TX", OUTPUT);
  pin_t cs = pin_init("CS", INPUT);
  pin_t sck = pin_init("SCK", INPUT);
  pin_t mosi = pin_init("MOSI", INPUT);
  pin_t miso = pin_init("MISO", OUTPUT);

  const i2c_config_t i2c = {&chip, 0x42, scl, sda, on_connect, on_read, on_write, on_disconnect};
  const uart_config_t uart = {&chip, rx, tx, 115200, on_rx, on_write_done};
  const spi_config_t spi = {&chip, sck, mosi, miso, 0, on_spi_done};
  const timer_config_t timer = {&chip, on_timer};
  const pin_watch_config_t watch = {&chip, FALLING, on_pin};

  i2c_init(&i2c);
  uart_init(&uart);
  spi_dev_t spi_dev = spi_init(&spi);
  timer_t timer_dev = timer_init(&timer);
  pin_watch(cs, &watch);
  spi_start(spi_dev, chip.spi_buffer, sizeof chip.spi_buffer);
  timer_start(timer_dev, 100, true);
}
