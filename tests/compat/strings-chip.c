/*
 * Wokwi-compat fixture: the string API. A string attribute is read back with
 * string_get_length / string_read, and with the names an earlier version of
 * the layer gave them (attr_string_get_length / attr_string_read, kept as
 * aliases that take a string_t); STRING_NULL reads as nothing.
 *
 * A numeric attribute is registered first, so the string attributes do not
 * get the first Velxio handles: a string_t that were the bare Velxio handle,
 * not the handle plus one, would read the numeric attribute instead.
 */
#include "wokwi-api.h"

/* Exported so the suite can call into the chip. */
#define HOOK(name) __attribute__((export_name(#name)))

static uint32_t threshold;
static string_t label;
static string_t unit;
static char buffer[64];

void chip_init(void) {
  threshold = attr_init("threshold", 3);
  label = attr_string_init("label");
  unit = attr_string_init("unit"); /* never set by the suite: "" */
}

/* Fills the buffer with '~', so the suite sees which bytes a read wrote. */
static void mark_buffer(void) {
  for (uint32_t i = 0; i < sizeof buffer; i++) buffer[i] = '~';
}

HOOK(test_buffer) char *test_buffer(void) { return buffer; }
HOOK(test_label_handle) string_t test_label_handle(void) { return label; }
HOOK(test_threshold) uint32_t test_threshold(void) { return attr_read(threshold); }

HOOK(test_label_length) uint32_t test_label_length(void) { return string_get_length(label); }

HOOK(test_label_read) uint32_t test_label_read(uint32_t size) {
  mark_buffer();
  return string_read(label, buffer, size);
}

HOOK(test_alias_length) uint32_t test_alias_length(void) { return attr_string_get_length(label); }

HOOK(test_alias_read) uint32_t test_alias_read(uint32_t size) {
  mark_buffer();
  return attr_string_read(label, buffer, size);
}

HOOK(test_unit_length) uint32_t test_unit_length(void) { return string_get_length(unit); }

HOOK(test_null_length) uint32_t test_null_length(void) { return string_get_length(STRING_NULL); }

HOOK(test_null_read) uint32_t test_null_read(void) {
  mark_buffer();
  return string_read(STRING_NULL, buffer, sizeof buffer);
}
