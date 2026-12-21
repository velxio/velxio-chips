/*
 * A chip that exports chip_init under its own name, as some Wokwi chips do.
 * The compat's weak chip_setup still calls it, so the module still exports
 * chip_setup, the entry every Velxio host calls.
 */
#include "wokwi-api.h"

static pin_t out;

__attribute__((export_name("chip_init"))) void chip_init(void) {
  out = pin_init("OUT", OUTPUT_HIGH);
}
