// expect-error: '_symbol_resolve' is unavailable: Wokwi's experimental MCU API is not supported in Velxio
// expect-error: '_mcu_read_memory' is unavailable: Wokwi's experimental MCU API is not supported in Velxio
// expect-error: '_mcu_read_uint32' is unavailable: Wokwi's experimental MCU API is not supported in Velxio
// expect-error: '_mcu_read_ptr' is unavailable: Wokwi's experimental MCU API is not supported in Velxio
// expect-error: '_mcu_read_pc' is unavailable: Wokwi's experimental MCU API is not supported in Velxio
// expect-error: '_mcu_read_sp' is unavailable: Wokwi's experimental MCU API is not supported in Velxio
// expect-error: '_mcu_monitor_sp' is unavailable: Wokwi's experimental MCU API is not supported in Velxio
/*
 * Wokwi's experimental MCU API (reading the MCU's memory, PC and SP) is not
 * supported in Velxio. A chip that calls it must fail to compile with that
 * sentence, naming the call, rather than compile and then fail at Run on a
 * missing import.
 */
#include "wokwi-api.h"

static void on_sp(void *user_data, uint32_t core, uint32_t sp) {
  (void)user_data;
  (void)core;
  (void)sp;
}

void chip_init(void) {
  uint32_t word = 0;
  const sp_monitor_config_t monitor = { .callback = on_sp, .sp_min = 0, .sp_max = 0x1000 };
  void *symbol = _symbol_resolve("counter");
  _mcu_read_memory(symbol, &word, sizeof word);
  word += _mcu_read_uint32(symbol);
  (void)_mcu_read_ptr(symbol);
  word += _mcu_read_pc();
  word += _mcu_read_sp();
  word += _mcu_monitor_sp(&monitor);
  (void)word;
}
