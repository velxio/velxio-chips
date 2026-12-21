/*
 * wokwi-compat.h defines timer_t (Wokwi's uint32_t) only when the C library
 * has not defined its own (POSIX's) yet, and tells the two cases apart by the
 * macro musl's headers define with it, __DEFINED_timer_t. wasi-libc is musl:
 * if a wasi-sdk stops defining that macro after <time.h>, this probe stops
 * compiling, with the reason, rather than chips breaking one by one.
 */
#include <time.h>
#ifndef __DEFINED_timer_t
#error "wasi-libc's <time.h> no longer defines __DEFINED_timer_t: wokwi-compat.h's timer_t guard needs another marker"
#endif
#include "wokwi-api.h"

_Static_assert(__builtin_types_compatible_p(timer_t, uint32_t), "timer_t is the compat's uint32_t");

void chip_init(void) {}
