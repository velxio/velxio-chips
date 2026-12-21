/*
 * Wokwi-compat fixture: the SPI select. Wokwi's spi_config_t has no select
 * line; the compat hands the host the first pin the chip registered under a
 * select's name (CS, CSN, SS, nCS, /CS, CS#...), else none, and the bus
 * clocks the chip only while that pin is low.
 *
 * This chip registers DC first (not a select), then a pin named by the
 * "select" string attribute (CS when unset), then, when "second_select" is
 * set, a pin of that name, and last SCK / MOSI / MISO. It arms a transfer at
 * once and again after each one, always answering A5 5A, so whether it is
 * clocked is the bus's decision alone.
 *
 * spi_config_t is written with positional initializers:
 * { user_data, sck, mosi, miso, mode, done }.
 */
#include "wokwi-api.h"

#define HOOK(name) __attribute__((export_name(#name)))

typedef struct {
  spi_dev_t spi;
  uint32_t done;
  uint32_t last_count;
  uint8_t mosi[2];
  uint8_t buffer[2];
} spi_ctx_t;

static spi_ctx_t ctx;

static void arm(spi_ctx_t *c) {
  c->buffer[0] = 0xA5;
  c->buffer[1] = 0x5A;
  spi_start(c->spi, c->buffer, sizeof c->buffer);
}

static void on_done(void *user_data, uint8_t *buffer, uint32_t count) {
  spi_ctx_t *c = (spi_ctx_t *)user_data;
  if (c != &ctx) return;
  c->done++;
  c->last_count = count;
  c->mosi[0] = buffer[0];
  c->mosi[1] = buffer[1];
  arm(c);
}

/* Registers a pin under the name a string attribute holds, else `fallback`. */
static void pin_named_by(string_t attribute, const char *fallback) {
  char name[16];
  if (string_read(attribute, name, sizeof name) > 0) {
    pin_init(name, INPUT);
  } else if (fallback) {
    pin_init(fallback, INPUT);
  }
}

void chip_init(void) {
  string_t select = attr_string_init("select");
  string_t second_select = attr_string_init("second_select");
  pin_t sck, mosi, miso;
  pin_init("DC", INPUT);
  pin_named_by(select, "CS");
  pin_named_by(second_select, 0);
  sck = pin_init("SCK", INPUT);
  mosi = pin_init("MOSI", INPUT);
  miso = pin_init("MISO", OUTPUT);
  const spi_config_t config = { &ctx, sck, mosi, miso, 0, on_done };
  ctx.spi = spi_init(&config);
  arm(&ctx);
}

HOOK(test_done) uint32_t test_done(void) { return ctx.done; }
HOOK(test_last_count) uint32_t test_last_count(void) { return ctx.last_count; }
HOOK(test_mosi) uint32_t test_mosi(uint32_t i) { return i < 2u ? ctx.mosi[i] : 0u; }
