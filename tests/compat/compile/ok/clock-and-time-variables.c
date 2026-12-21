/*
 * A chip with a file-scope variable named clock and one named time. That is
 * legal C, and Wokwi's own header allows it; it stops compiling the moment
 * wokwi-api.h pulls in <time.h>, which declares the functions clock() and
 * time(). The compat defines timer_t without including a system header for
 * this reason.
 */
#include "wokwi-api.h"

static uint32_t clock;
uint32_t time;

static void on_tick(void *user_data) {
  (void)user_data;
  clock++;
  time = clock / 1000u;
}

void chip_init(void) {
  const timer_config_t config = { .user_data = 0, .callback = on_tick };
  timer_start(timer_init(&config), 1000, true);
}
