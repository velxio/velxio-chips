/*
 * Fixture: a timer callback that fails an assert, again and again. It keeps
 * a line on the C stack, writes it to stderr, then asserts that this is the
 * first reading: from the second reading on, every call fails.
 *
 * A failure unwinds the chip's wasm frames but not the C stack they took, so
 * the stack pointer used to stay where it happened and sink with every
 * failure, until the chip's stack ran into its own data, the reading count
 * included. The app's runtimes and the harness put it back after a callback
 * that fails (velxio-prod #511); compile-chip.sh exports it for them to, as
 * the app's compile does. The suite fails this chip 5000 times.
 */
#include "wokwi-api.h"

#include <assert.h>
#include <stdio.h>

static int readings;

static void check(void *user_data) {
  char line[32];
  (void)user_data;
  readings++;
  snprintf(line, sizeof line, "reading %d\n", readings);
  fputs(line, stderr);
  assert(readings < 2);
}

void chip_init(void) {
  const timer_config_t config = { .user_data = NULL, .callback = check };
  timer_start(timer_init(&config), 1000, true); /* every millisecond */
}
