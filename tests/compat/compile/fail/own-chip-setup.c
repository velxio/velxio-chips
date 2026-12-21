// expect-error: redefinition of 'chip_setup'
/*
 * A chip that includes wokwi-api.h must not define chip_setup: the compat
 * defines it (the entry the hosts call, which runs the C++ constructors and
 * then chip_init). Defining it again must fail to compile, not leave one of
 * the two to the linker.
 */
#include "wokwi-api.h"

void chip_init(void) {}

void chip_setup(void) {
  chip_init();
}
