/*
 * The C++ side of timer-t-guard-time-h.c: libc++'s <ctime> reaches
 * wasi-libc's <time.h>, so the same musl marker must be there after it.
 */
#include <ctime>
#ifndef __DEFINED_timer_t
#error "wasi-libc's <time.h>, through <ctime>, no longer defines __DEFINED_timer_t: wokwi-compat.h's timer_t guard needs another marker"
#endif
#include "wokwi-api.h"

static_assert(__is_same(timer_t, uint32_t), "timer_t is the compat's uint32_t");

void chip_init(void) {}
