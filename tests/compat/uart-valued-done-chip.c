/*
 * Wokwi-compat fixture: a write_done declared to return a value. Wokwi's
 * UART docs example declares `static uint8_t on_uart_write_done(void *)`;
 * clang 18 refuses that function in uart_config_t, and a student casts it to
 * get past the error. The host must still call it: called through the
 * void (*)(void *) pointer the cast leaves, wasm traps on the type mismatch.
 *
 * It also sends a message in chunks, each from the last one's write_done.
 */
#include "wokwi-api.h"

#define HOOK(name) __attribute__((export_name(#name)))

static uart_dev_t uart;
static uint32_t done;
static uint32_t chunks_left;
static uint32_t sent;
static uint8_t payload[64];

static uint8_t on_write_done(void *user_data) {
  (void)user_data;
  done++;
  if (chunks_left) {
    chunks_left--;
    if (uart_write(uart, payload + sent % 32u, 2)) sent += 2;
  }
  return 1;
}

void chip_init(void) {
  for (uint32_t i = 0; i < sizeof payload; i++) payload[i] = (uint8_t)('a' + i % 26u);
  const uart_config_t config = {
    .rx = pin_init("RX", INPUT),
    .tx = pin_init("TX", OUTPUT),
    .baud_rate = 9600,
    .write_done = (void (*)(void *))on_write_done,
  };
  uart = uart_init(&config);
}

HOOK(test_send_chunks) bool test_send_chunks(uint32_t chunks) {
  chunks_left = chunks ? chunks - 1u : 0u;
  if (!uart_write(uart, payload + sent % 32u, 2)) return false;
  sent += 2;
  return true;
}

HOOK(test_done) uint32_t test_done(void) { return done; }
