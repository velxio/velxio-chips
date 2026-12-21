/*
 * The types of Wokwi's API, as its documentation gives them: every handle is
 * a uint32_t (pin_t an int32_t, NO_PIN -1), the config structs have their
 * documented sizes, pin_dac_write returns a float, and the string API,
 * get_sim_nanos_d and timer_start_ns_d exist. A chip that stores a handle in
 * a uint32_t field, or calls one of these, compiles.
 */
#include "wokwi-api.h"

#define SAME(a, b) __builtin_types_compatible_p(a, b)
#define RETURNS(call, type) _Generic((call), type: 1, default: 0)

_Static_assert(SAME(pin_t, int32_t), "pin_t is an int32_t");
_Static_assert(NO_PIN == -1, "NO_PIN is -1");
_Static_assert(SAME(i2c_dev_t, uint32_t), "i2c_dev_t is a uint32_t");
_Static_assert(SAME(uart_dev_t, uint32_t), "uart_dev_t is a uint32_t");
_Static_assert(SAME(spi_dev_t, uint32_t), "spi_dev_t is a uint32_t");
_Static_assert(SAME(timer_t, uint32_t), "timer_t is a uint32_t");
_Static_assert(SAME(buffer_t, uint32_t), "buffer_t is a uint32_t");
_Static_assert(SAME(string_t, uint32_t), "string_t is a uint32_t");
_Static_assert(STRING_NULL == 0, "STRING_NULL is 0");

_Static_assert(sizeof(i2c_config_t) == 64, "i2c_config_t is 64 bytes");
_Static_assert(sizeof(uart_config_t) == 56, "uart_config_t is 56 bytes");
_Static_assert(sizeof(spi_config_t) == 56, "spi_config_t is 56 bytes");
_Static_assert(sizeof(timer_config_t) == 40, "timer_config_t is 40 bytes");

_Static_assert(RETURNS(attr_init("a", 0), uint32_t), "attr_init returns a uint32_t");
_Static_assert(RETURNS(attr_init_float("a", 0.0f), uint32_t), "attr_init_float returns a uint32_t");
_Static_assert(RETURNS(attr_read(0), uint32_t), "attr_read returns a uint32_t");
_Static_assert(RETURNS(attr_read_float(0), float), "attr_read_float returns a float");
_Static_assert(RETURNS(attr_string_init("s"), string_t), "attr_string_init returns a string_t");
_Static_assert(RETURNS(string_get_length(0), uint32_t), "string_get_length returns a uint32_t");
_Static_assert(RETURNS(pin_read(0), uint32_t), "pin_read returns a uint32_t");
_Static_assert(RETURNS(pin_adc_read(0), float), "pin_adc_read returns a float");
_Static_assert(RETURNS(pin_dac_write(0, 0.0f), float), "pin_dac_write returns a float");
_Static_assert(RETURNS(pin_watch(0, 0), bool), "pin_watch returns a bool");
_Static_assert(RETURNS(uart_write(0, 0, 0), bool), "uart_write returns a bool");
_Static_assert(RETURNS(get_sim_nanos(), uint64_t), "get_sim_nanos returns a uint64_t");
_Static_assert(RETURNS(get_sim_nanos_d(), double), "get_sim_nanos_d returns a double");

typedef struct {
  uint32_t timer;   /* handles kept in uint32_t fields, as Wokwi chips do */
  uint32_t uart;
  uint32_t label;
  float volts;
} chip_t;

static chip_t chip;
static char text[32];

static void on_timer(void *user_data) {
  chip_t *c = (chip_t *)user_data;
  c->volts = pin_dac_write(0, 1.5f);
  if (string_get_length(c->label) < sizeof text) string_read(c->label, text, sizeof text);
  timer_start_ns_d(c->timer, get_sim_nanos_d() * 0.0 + 1.0e6, false);
}

void chip_init(void) {
  const timer_config_t config = { .user_data = &chip, .callback = on_timer };
  chip.label = attr_string_init("label");
  chip.timer = timer_init(&config);
  timer_start_ns(chip.timer, 1000000u, false);
}
