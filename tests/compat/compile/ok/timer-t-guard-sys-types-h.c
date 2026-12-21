/*
 * The <sys/types.h> side of timer-t-guard-time-h.c: that header defines
 * POSIX's timer_t too, under the same musl marker.
 */
#include <sys/types.h>
#ifndef __DEFINED_timer_t
#error "wasi-libc's <sys/types.h> no longer defines __DEFINED_timer_t: wokwi-compat.h's timer_t guard needs another marker"
#endif
#include "wokwi-api.h"

_Static_assert(__builtin_types_compatible_p(timer_t, uint32_t), "timer_t is the compat's uint32_t");

void chip_init(void) {}
