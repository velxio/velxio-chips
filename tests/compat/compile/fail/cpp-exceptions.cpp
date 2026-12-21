// expect-error: cannot use 'throw' with exceptions disabled
// A C++ chip is compiled with -fno-exceptions (compile-chip.sh passes it):
// wasi-sdk 22 has no exception runtime, and a throw compiled with exceptions
// on leaves __cxa_allocate_exception and __cxa_throw as imports no Velxio
// host provides. Clang's own error is the readable failure.
#include "wokwi-api.h"

static int checked(int n) {
  if (n < 0) throw n;
  return n;
}

void chip_init(void) {
  (void)checked((int)attr_read(attr_init("n", 1)));
}
