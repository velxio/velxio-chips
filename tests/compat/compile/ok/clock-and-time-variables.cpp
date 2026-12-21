/*
 * The C++ form of clock-and-time-variables.c: global variables named clock
 * and time, which a <ctime> or <time.h> pulled in by wokwi-api.h would turn
 * into redefinitions of the functions.
 */
#include "wokwi-api.h"

static uint32_t clock;
uint32_t time;

static void on_tick(void *) {
  clock++;
  time = clock / 1000u;
}

void chip_init(void) {
  const timer_config_t config = {nullptr, on_tick};
  timer_start(timer_init(&config), 1000, true);
}
