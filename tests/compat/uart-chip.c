/*
 * Wokwi-compat fixture: the UART contract. uart_write returns false, and
 * sends nothing, while an earlier write is still going out; write_done comes
 * once the write has gone out (count * 10 bits at the baud), after
 * uart_write has returned. The chip can also send a message in chunks, each
 * from the previous chunk's write_done, the way Wokwi's docs suggest: that
 * must not recurse.
 *
 * uart_config_t is written with positional initializers:
 * { user_data, rx, tx, baud_rate, rx_data, write_done }. The baud comes from
 * the "baud" attribute.
 */
#include "wokwi-api.h"

#define HOOK(name) __attribute__((export_name(#name)))

typedef struct {
  uart_dev_t uart;
  uint32_t sent;              /* bytes of the payload handed to uart_write */
  uint32_t done;              /* write_done calls */
  uint32_t depth;             /* write_done calls in progress */
  uint32_t max_depth;
  uint32_t done_inside_write; /* write_done calls made before uart_write returned */
  uint32_t chunks_left;
  uint32_t chunk_size;
  uint32_t refused;           /* chunks uart_write refused inside write_done */
  uint64_t last_done_at;
  uint32_t rx_count;
  uint32_t last_rx;
  bool in_write;
} uart_ctx_t;

static uart_ctx_t ctx;
static uint8_t payload[256];

static bool write_chunk(uart_ctx_t *c, uint32_t count) {
  bool ok;
  c->in_write = true;
  ok = uart_write(c->uart, payload + c->sent % 128u, count);
  c->in_write = false;
  if (ok) c->sent += count;
  return ok;
}

static void on_write_done(void *user_data) {
  uart_ctx_t *c = (uart_ctx_t *)user_data;
  if (c != &ctx) return; /* not its user_data: leave every count alone */
  if (c->in_write) c->done_inside_write++;
  c->depth++;
  if (c->depth > c->max_depth) c->max_depth = c->depth;
  c->done++;
  c->last_done_at = get_sim_nanos();
  if (c->chunks_left) {
    c->chunks_left--;
    if (!write_chunk(c, c->chunk_size)) c->refused++;
  }
  c->depth--;
}

static void on_rx(void *user_data, uint8_t byte) {
  uart_ctx_t *c = (uart_ctx_t *)user_data;
  if (c != &ctx) return;
  c->rx_count++;
  c->last_rx = byte;
}

void chip_init(void) {
  uint32_t baud = attr_init("baud", 9600);
  for (uint32_t i = 0; i < sizeof payload; i++) payload[i] = (uint8_t)('A' + i % 26u);
  const uart_config_t config = {
    &ctx, pin_init("RX", INPUT), pin_init("TX", OUTPUT), attr_read(baud), on_rx, on_write_done,
  };
  ctx.uart = uart_init(&config);
}

HOOK(test_write) bool test_write(uint32_t count) { return write_chunk(&ctx, count); }

/* Sends `chunks` chunks of `size` bytes: the first now, each next one from
 * the previous one's write_done. */
HOOK(test_send_chunks) bool test_send_chunks(uint32_t chunks, uint32_t size) {
  ctx.chunks_left = chunks ? chunks - 1u : 0u;
  ctx.chunk_size = size;
  return write_chunk(&ctx, size);
}

HOOK(test_done) uint32_t test_done(void) { return ctx.done; }
HOOK(test_max_depth) uint32_t test_max_depth(void) { return ctx.max_depth; }
HOOK(test_done_inside_write) uint32_t test_done_inside_write(void) { return ctx.done_inside_write; }
HOOK(test_refused) uint32_t test_refused(void) { return ctx.refused; }
HOOK(test_last_done_at) uint64_t test_last_done_at(void) { return ctx.last_done_at; }
HOOK(test_rx_count) uint32_t test_rx_count(void) { return ctx.rx_count; }
HOOK(test_last_rx) uint32_t test_last_rx(void) { return ctx.last_rx; }
HOOK(test_uart_handle) uart_dev_t test_uart_handle(void) { return ctx.uart; }
