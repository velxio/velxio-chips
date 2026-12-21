/*
 * A C++ chip in the style of Wokwi's C++ chips: a class, a std::array, a
 * captureless lambda as a callback, and chip_init defined in C++. The compat
 * declares its API inside extern "C", so the vx_* calls are imported under
 * their C names (a C++-mangled import is one no host provides, and the
 * checker fails it) and chip_init keeps the C linkage chip_setup calls it by.
 */
#include "wokwi-api.h"

#include <array>

namespace {

class Shifter {
 public:
  void begin() {
    data_ = pin_init("DATA", INPUT);
    clock_ = pin_init("CLOCK", INPUT);
    for (size_t i = 0; i < outputs_.size(); i++) {
      const char name[] = {'Q', static_cast<char>('0' + i), '\0'};
      outputs_[i] = pin_init(name, OUTPUT_LOW);
    }
    const pin_watch_config_t watch = {this, RISING, [](void *self, pin_t, uint32_t) {
                                        static_cast<Shifter *>(self)->shift();
                                      }};
    pin_watch(clock_, &watch);
  }

 private:
  void shift() {
    state_ = static_cast<uint8_t>((state_ << 1) | (pin_read(data_) ? 1u : 0u));
    for (size_t i = 0; i < outputs_.size(); i++) pin_write(outputs_[i], (state_ >> i) & 1u);
  }

  pin_t data_ = NO_PIN;
  pin_t clock_ = NO_PIN;
  std::array<pin_t, 8> outputs_{};
  uint8_t state_ = 0;
};

Shifter shifter;

}  // namespace

void chip_init(void) { shifter.begin(); }
