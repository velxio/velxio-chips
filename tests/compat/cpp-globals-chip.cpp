/*
 * Wokwi-compat fixture: a C++ chip with global objects. A chip lives for the
 * whole simulation, so its globals must be constructed once, before
 * chip_init, and never destroyed: the timer callback below keeps using the
 * global std::vector long after setup has returned, and the global whose
 * destructor drives DESTROYED high must never see that destructor run.
 *
 * Built with clang++ -fno-exceptions (scripts/compile-chip.sh).
 */
#include "wokwi-api.h"

#include <vector>

#define HOOK(name) extern "C" __attribute__((export_name(#name)))

namespace {

uint32_t constructions = 0;

// Drives its pin high if it is ever destroyed.
struct DestroyedFlag {
  pin_t pin = NO_PIN;
  DestroyedFlag() { ++constructions; }
  ~DestroyedFlag() {
    if (pin != NO_PIN) pin_write(pin, HIGH);
  }
};

std::vector<uint32_t> history{1, 2, 3};
DestroyedFlag destroyed;
timer_t ticker;

void on_tick(void *) { history.push_back(static_cast<uint32_t>(history.size()) + 1u); }

}  // namespace

void chip_init(void) {
  destroyed.pin = pin_init("DESTROYED", OUTPUT_LOW);
  history.push_back(4);
  const timer_config_t config = {nullptr, on_tick};
  ticker = timer_init(&config);
  timer_start(ticker, 1000, true);  // every millisecond
}

HOOK(test_constructions) uint32_t test_constructions() { return constructions; }
HOOK(test_history_size) uint32_t test_history_size() { return static_cast<uint32_t>(history.size()); }
HOOK(test_history_at) uint32_t test_history_at(uint32_t i) { return i < history.size() ? history[i] : 0u; }
