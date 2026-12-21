/*
 * Wokwi-compat fixture: numeric attributes. attr_read returns a uint32_t; a
 * negative value comes back as its two's complement, so (int)attr_read()
 * gives it back. The suite sets "offset" the way a slider does and reads it
 * through both casts.
 */
#include "wokwi-api.h"

#define HOOK(name) __attribute__((export_name(#name)))

static uint32_t offset;
static uint32_t gain;

void chip_init(void) {
  offset = attr_init("offset", 0);
  gain = attr_init_float("gain", 1.5f);
}

HOOK(test_offset_int) int32_t test_offset_int(void) { return (int)attr_read(offset); }
HOOK(test_offset_uint) uint32_t test_offset_uint(void) { return attr_read(offset); }
HOOK(test_gain) float test_gain(void) { return attr_read_float(gain); }
