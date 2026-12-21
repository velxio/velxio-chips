/*
 * wokwi-compat.h -- the Wokwi chips API, at the source level, over Velxio's
 * own chip API (velxio-chip.h).
 *
 * A chip written for Wokwi (it includes "wokwi-api.h" and defines
 * chip_init) compiles against this header unchanged and runs in Velxio.
 *
 * CLEAN-ROOM: written for Velxio from the API's public documentation; no
 * third-party header or simulator code. The struct layouts, the handle types
 * and the behaviour below follow what that documentation states; where it
 * states nothing, the comment says what this layer chose.
 *
 * License: MIT (Velxio project).
 */

#ifndef WOKWI_COMPAT_H
#define WOKWI_COMPAT_H

/* The system headers stay outside the extern "C" block: in C++ they declare
 * templates, which cannot have C linkage. velxio-chip.h includes the same
 * three, so inside the block they are already done. */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "velxio-chip.h"

/* Bumped when what this layer does changes, so a compiled chip can be told
 * apart from one built against an older layer. */
#define VELXIO_WOKWI_COMPAT_VERSION 2

/* -- Entry point -------------------------------------------------------------
 * A Wokwi chip defines chip_init; Velxio's hosts call the export chip_setup.
 * This weak chip_setup calls chip_init, so a chip that also exports
 * chip_init under its own name (an export_name attribute of its own) still
 * starts. A chip that includes this header, in any of its files, must not
 * define chip_setup, nor put export_name("chip_setup") on chip_init: the
 * module would export chip_setup twice, and no runtime loads that (the
 * compile says so). A chip_setup defined in another file also stops the
 * C++ constructors from running (this one, which runs them, is dropped).
 *
 * It runs the C++ constructors itself. Without an explicit call the linker
 * wraps chip_setup in constructors-then-destructors, so a C++ chip's global
 * objects (a std::vector, a std::string) were destroyed the moment setup
 * returned, while its callbacks kept using them. Calling them here tells
 * the linker that the chip runs its own constructors, and nothing destroys
 * the globals afterwards, as on Wokwi, where a chip lives for the whole
 * simulation. */
void chip_init(void);
void __wasm_call_ctors(void);

__attribute__((weak, export_name("chip_setup"))) void chip_setup(void) {
  __wasm_call_ctors();
  chip_init();
}

/* -- Pins ------------------------------------------------------------------- */

typedef vx_pin pin_t;

#define NO_PIN ((pin_t)-1)

/* Pin modes and values: numerically identical to the vx_ constants. */
#ifndef INPUT
#define INPUT          VX_INPUT
#endif
#ifndef OUTPUT
#define OUTPUT         VX_OUTPUT
#endif
#define INPUT_PULLUP   VX_INPUT_PULLUP
#define INPUT_PULLDOWN VX_INPUT_PULLDOWN
#define ANALOG         VX_ANALOG
#define OUTPUT_LOW     VX_OUTPUT_LOW
#define OUTPUT_HIGH    VX_OUTPUT_HIGH

#ifndef LOW
#define LOW  VX_LOW
#endif
#ifndef HIGH
#define HIGH VX_HIGH
#endif

/* Edges for pin_watch. */
#define RISING  VX_EDGE_RISING
#define FALLING VX_EDGE_FALLING
#define BOTH    VX_EDGE_BOTH

/* The state this layer keeps is weak data, so that the source files of a
 * chip made of several share one copy. */

/* The chip's select line: the first pin it registered under a select's name.
 * spi_init hands it to the host (see spi_config_t). */
__attribute__((weak)) pin_t __vxw_select_pin = NO_PIN;

/* Whether a name is a select line's: CS, CSN, CSB, NCS, CS_N, SS, NSS, SSN or
 * SS_N, in any case, written with or without a leading '/', '~' or '!' or a
 * trailing '#'. CE is not one: on an nRF24L01 it enables the radio. */
static inline bool __vxw_is_select_name(const char *name) {
  static const char names[9][5] = {"CS", "CSN", "CSB", "NCS", "CS_N", "SS", "NSS", "SSN", "SS_N"};
  char up[5];
  unsigned n = 0;
  if (!name) return false;
  if (*name == '/' || *name == '~' || *name == '!') name++;
  for (; *name && !(*name == '#' && name[1] == '\0'); name++) {
    char c = *name;
    if (n == 4) return false;
    up[n++] = (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
  }
  up[n] = '\0';
  for (unsigned i = 0; i < 9; i++) {
    unsigned k = 0;
    while (names[i][k] && names[i][k] == up[k]) k++;
    if (names[i][k] == '\0' && up[k] == '\0') return true;
  }
  return false;
}

static inline pin_t pin_init(const char *name, uint32_t mode) {
  pin_t pin = vx_pin_register(name, (vx_pin_mode)mode);
  if (pin != NO_PIN && __vxw_select_pin == NO_PIN && __vxw_is_select_name(name)) {
    __vxw_select_pin = pin;
  }
  return pin;
}

static inline void pin_mode(pin_t pin, uint32_t mode) {
  vx_pin_set_mode(pin, (vx_pin_mode)mode);
}

static inline void pin_write(pin_t pin, uint32_t value) {
  vx_pin_write(pin, (int)value);
}

static inline uint32_t pin_read(pin_t pin) {
  return (uint32_t)vx_pin_read(pin);
}

static inline float pin_adc_read(pin_t pin) {
  return (float)vx_pin_read_analog(pin);
}

/* Returns a float, as Wokwi's does. Wokwi documents no meaning for it; this
 * layer returns the voltage it was asked for. */
static inline float pin_dac_write(pin_t pin, float voltage) {
  vx_pin_dac_write(pin, (double)voltage);
  return voltage;
}

typedef struct {
  void *user_data;
  uint32_t edge;
  void (*pin_change)(void *user_data, pin_t pin, uint32_t value);
} pin_watch_config_t;

/* One watch per pin, as on Wokwi: a second pin_watch on a pin that already
 * has one sets nothing and returns false, until pin_watch_stop. (Velxio's
 * vx_pin_watch keeps every watch it is given.) Tracked for the first 256
 * pins; past those every watch is set. Do not mix vx_pin_watch or
 * vx_pin_watch_stop with pin_watch on one pin: this layer does not see the
 * native calls, so it would refuse a watch the pin no longer has. */
#define __VXW_WATCH_PINS 256
__attribute__((weak)) uint32_t __vxw_watched[__VXW_WATCH_PINS / 32];

static inline bool pin_watch(pin_t pin, const pin_watch_config_t *config) {
  if (!config || !config->pin_change || pin < 0) return false;
  if (pin < __VXW_WATCH_PINS) {
    uint32_t bit = 1u << ((uint32_t)pin & 31u);
    if (__vxw_watched[pin >> 5] & bit) return false;
    __vxw_watched[pin >> 5] |= bit;
  }
  /* uint32_t and int are both i32 in the wasm ABI, so the callback's
   * indirect-call signature matches the native watch dispatch exactly. */
  vx_pin_watch(pin, (vx_edge)config->edge, (void (*)(void *, vx_pin, int))config->pin_change,
               config->user_data);
  return true;
}

static inline void pin_watch_stop(pin_t pin) {
  if (pin >= 0 && pin < __VXW_WATCH_PINS) __vxw_watched[pin >> 5] &= ~(1u << ((uint32_t)pin & 31u));
  vx_pin_watch_stop(pin);
}

/* The name an earlier version of this layer gave it. */
static inline void pin_watch_stop_compat(pin_t pin) { pin_watch_stop(pin); }

/* -- Attributes --------------------------------------------------------------- */

/* Not Wokwi's: an earlier version of this layer named the handle so. */
typedef uint32_t attr_t;

static inline uint32_t attr_init(const char *name, uint32_t default_value) {
  return (uint32_t)vx_attr_register(name, (double)default_value);
}

static inline uint32_t attr_init_float(const char *name, float default_value) {
  return (uint32_t)vx_attr_register(name, (double)default_value);
}

/* A negative value comes back as its two's complement, so (int)attr_read()
 * gives it back: an attribute a slider sets to -40 reads -40, not 0. */
static inline uint32_t attr_read(uint32_t attr_id) {
  double value = vx_attr_read((vx_attr)attr_id);
  if (value != value) return 0u;
  if (value <= -2147483648.0) return 0x80000000u;
  if (value >= 4294967295.0) return 0xFFFFFFFFu;
  return (uint32_t)(int64_t)value;
}

static inline float attr_read_float(uint32_t attr_id) {
  return (float)vx_attr_read((vx_attr)attr_id);
}

/* -- Strings -------------------------------------------------------------------
 * A string attribute's handle. STRING_NULL is no string; a handle is the
 * Velxio attribute's plus one, so that a failed registration (-1) is
 * STRING_NULL. */
typedef uint32_t string_t;
#define STRING_NULL ((string_t)0)

static inline string_t attr_string_init(const char *name) {
  return (string_t)((uint32_t)vx_attr_register_string(name, "") + 1u);
}

/* The string's length in bytes, without a terminating NUL. */
static inline uint32_t string_get_length(string_t string) {
  return string == STRING_NULL ? 0u : vx_attr_string_len((vx_attr)(string - 1u));
}

/* Copies the string into buf, NUL-terminated when it fits, and returns the
 * bytes copied, without the NUL. */
static inline uint32_t string_read(string_t string, char *buf, uint32_t buffer_size) {
  return string == STRING_NULL ? 0u : vx_attr_string_read((vx_attr)(string - 1u), buf, buffer_size);
}

/* The names an earlier version of this layer gave them. */
static inline uint32_t attr_string_get_length(string_t string) { return string_get_length(string); }
static inline uint32_t attr_string_read(string_t string, char *buf, uint32_t buffer_size) {
  return string_read(string, buf, buffer_size);
}

/* -- I2C device ---------------------------------------------------------------- */

typedef uint32_t i2c_dev_t;

typedef struct {
  void *user_data;
  uint32_t address; /* 7-bit address */
  pin_t scl;
  pin_t sda;
  bool (*connect)(void *user_data, uint32_t address, bool read);
  uint8_t (*read)(void *user_data);
  bool (*write)(void *user_data, uint8_t data);
  void (*disconnect)(void *user_data);
  uint32_t reserved[8];
} i2c_config_t;

_Static_assert(sizeof(i2c_config_t) == 64, "i2c_config_t is 64 bytes, as on Wokwi");

static inline i2c_dev_t i2c_init(const i2c_config_t *config) {
  vx_i2c_config cfg;
  __builtin_memset(&cfg, 0, sizeof(cfg));
  cfg.address = (uint8_t)config->address;
  cfg.scl = config->scl;
  cfg.sda = config->sda;
  /* connect(addr) narrows uint32->uint8: identical i32 wasm signature. */
  cfg.on_connect = (bool (*)(void *, uint8_t, bool))config->connect;
  cfg.on_read = config->read;
  cfg.on_write = config->write;
  cfg.on_stop = config->disconnect;
  cfg.user_data = config->user_data;
  return (i2c_dev_t)vx_i2c_attach(&cfg);
}

/* -- UART ------------------------------------------------------------------------
 * Wokwi's contract: uart_write returns false, and sends nothing, while an
 * earlier write is still going out, and write_done is called once a write
 * has gone out, after uart_write has returned. Velxio's vx_uart_write puts
 * the bytes on the wire at once and reports done before it returns, so a
 * chip that sends its next chunk from write_done (the way Wokwi's docs
 * suggest) would recurse. This layer keeps the write busy for the time its
 * bytes take on the wire (10 bits each, 8N1, at the UART's baud; 0 counts as
 * 9600) and has the host call write_done from a timer at the end of it. The
 * bytes still reach the other side at once.
 *
 * Three choices make that hold on every host:
 * - Busy is a time, not a flag a timer clears: a write_done that never comes
 *   cannot leave the UART refusing every write.
 * - Each UART has two one-shot timers, armed in turn. The next chunk, sent
 *   from write_done, arms the timer that is not firing: Velxio's runtimes
 *   before velxio#457 undo a start a callback makes on its own timer.
 * - The host calls write_done itself (the timers are made on it), so a
 *   write_done declared to return a value, as in Wokwi's docs example, is
 *   called; through a void (*)(void *) pointer, wasm refuses that call. */

typedef uint32_t uart_dev_t;

typedef struct {
  void *user_data;
  pin_t rx;
  pin_t tx;
  uint32_t baud_rate;
  void (*rx_data)(void *user_data, uint8_t byte);
  void (*write_done)(void *user_data);
  uint32_t reserved[8];
} uart_config_t;

_Static_assert(sizeof(uart_config_t) == 56, "uart_config_t is 56 bytes, as on Wokwi");

#define __VXW_UARTS 8

typedef struct {
  vx_uart handle;
  uint32_t baud;
  void *user_data;
  void (*write_done)(void *user_data);
  vx_timer timer[2];   /* made at the first write; -1 until then */
  uint32_t next;       /* the timer the next write arms */
  uint64_t busy_until; /* simulated ns: the last write is on the wire until here */
} __vxw_uart;

__attribute__((weak)) __vxw_uart __vxw_uarts[__VXW_UARTS];
__attribute__((weak)) uint32_t __vxw_uart_count;

static inline uart_dev_t uart_init(const uart_config_t *config) {
  vx_uart_config cfg;
  __vxw_uart *u;
  if (__vxw_uart_count >= __VXW_UARTS) {
    vx_log("wokwi-compat: a chip can have 8 UARTs; this uart_init is ignored");
    return (uart_dev_t)-1;
  }
  __builtin_memset(&cfg, 0, sizeof(cfg));
  cfg.rx = config->rx;
  cfg.tx = config->tx;
  cfg.baud_rate = config->baud_rate;
  cfg.on_rx_byte = config->rx_data;
  cfg.on_tx_done = 0; /* this layer reports write_done itself */
  cfg.user_data = config->user_data;
  u = &__vxw_uarts[__vxw_uart_count];
  u->handle = vx_uart_attach(&cfg);
  u->baud = config->baud_rate ? config->baud_rate : 9600u;
  u->user_data = config->user_data;
  u->write_done = config->write_done;
  u->timer[0] = u->timer[1] = -1;
  u->next = 0;
  u->busy_until = 0;
  return (uart_dev_t)__vxw_uart_count++;
}

static inline bool uart_write(uart_dev_t uart, uint8_t *buffer, uint32_t count) {
  __vxw_uart *u;
  uint64_t now, bits, ns;
  if (uart >= __vxw_uart_count) return false;
  u = &__vxw_uarts[uart];
  now = vx_sim_now_nanos();
  if (now < u->busy_until) return false;
  bits = (uint64_t)count * 10u;
  ns = bits / u->baud * UINT64_C(1000000000) + bits % u->baud * UINT64_C(1000000000) / u->baud;
  if (!vx_uart_write(u->handle, buffer, count)) return false;
  u->busy_until = now + ns;
  if (!u->write_done) return true;
  /* The timers are made here rather than in uart_init, after chip_init has
   * made its own: a chip that starts the timer it made first as (timer_t)0
   * keeps it. */
  if (u->timer[0] < 0) {
    u->timer[0] = vx_timer_create(u->write_done, u->user_data);
    u->timer[1] = vx_timer_create(u->write_done, u->user_data);
  }
  if (u->timer[0] < 0 || u->timer[1] < 0) {
    /* A host that makes no timer (none does today): the write is done when
     * it returns, and write_done runs before uart_write returns. */
    u->write_done(u->user_data);
    return true;
  }
  vx_timer_start(u->timer[u->next], ns, false);
  u->next ^= 1u;
  return true;
}

/* -- SPI device ------------------------------------------------------------------
 * Wokwi's spi_config_t has no select line: the chip watches its own CS pin
 * and calls spi_start / spi_stop. Velxio's bus clocks a chip only while its
 * select is low, and mirrors a select the board drives from inside its SPI
 * block onto that pin, so spi_init hands the host the pin the chip
 * registered under a select's name before it (see __vxw_is_select_name). A
 * chip with no such pin is on the bus all the time, as a 74HC595 is. */

typedef uint32_t spi_dev_t;

typedef struct {
  void *user_data;
  pin_t sck;
  pin_t mosi;
  pin_t miso;
  uint32_t mode;
  void (*done)(void *user_data, uint8_t *buffer, uint32_t count);
  uint32_t reserved[8];
} spi_config_t;

_Static_assert(sizeof(spi_config_t) == 56, "spi_config_t is 56 bytes, as on Wokwi");

static inline spi_dev_t spi_init(const spi_config_t *config) {
  vx_spi_config cfg;
  __builtin_memset(&cfg, 0, sizeof(cfg));
  cfg.sck = config->sck;
  cfg.mosi = config->mosi;
  cfg.miso = config->miso;
  cfg.cs = __vxw_select_pin;
  cfg.mode = config->mode;
  cfg.on_done = config->done;
  cfg.user_data = config->user_data;
  return (spi_dev_t)vx_spi_attach(&cfg);
}

static inline void spi_start(spi_dev_t spi, uint8_t *buffer, uint32_t count) {
  vx_spi_start((vx_spi)spi, buffer, count);
}

static inline void spi_stop(spi_dev_t spi) {
  vx_spi_stop((vx_spi)spi);
}

/* -- Time and timers ------------------------------------------------------------ */

static inline uint64_t get_sim_nanos(void) {
  return vx_sim_now_nanos();
}

static inline double get_sim_nanos_d(void) {
  return (double)vx_sim_now_nanos();
}

/* The timer handle is uint32_t. POSIX's <time.h> has a timer_t of its own
 * (a pointer), so whichever of the two headers comes first decides: if
 * wasi-libc's has already defined it (musl marks that __DEFINED_timer_t),
 * the name timer_t is redirected to this layer's type; if not, this layer
 * defines it and marks it, and wasi-libc's later include leaves it be. No
 * system header is included here to settle it: that would clash with a chip
 * that has a variable named clock or time. */
typedef uint32_t wokwi_timer_t;
#ifndef __DEFINED_timer_t
#define __DEFINED_timer_t
typedef uint32_t timer_t;
#else
#define timer_t wokwi_timer_t
#endif

typedef struct {
  void *user_data;
  void (*callback)(void *user_data);
  uint32_t reserved[8];
} timer_config_t;

_Static_assert(sizeof(timer_config_t) == 40, "timer_config_t is 40 bytes, as on Wokwi");

static inline wokwi_timer_t timer_init(const timer_config_t *config) {
  return (wokwi_timer_t)vx_timer_create(config->callback, config->user_data);
}

/* Wokwi's timer_start takes MICROseconds; Velxio's takes nanoseconds. */
static inline void timer_start(wokwi_timer_t timer, uint32_t micros, bool repeat) {
  vx_timer_start((vx_timer)timer, (uint64_t)micros * UINT64_C(1000), repeat);
}

static inline void timer_start_ns(wokwi_timer_t timer, uint64_t nanos, bool repeat) {
  vx_timer_start((vx_timer)timer, nanos, repeat);
}

static inline void timer_start_ns_d(wokwi_timer_t timer, double nanos, bool repeat) {
  uint64_t ns = 0u;
  if (nanos >= 18446744073709551615.0) ns = UINT64_MAX;
  else if (nanos > 0.0) ns = (uint64_t)nanos;
  vx_timer_start((vx_timer)timer, ns, repeat);
}

static inline void timer_stop(wokwi_timer_t timer) {
  vx_timer_stop((vx_timer)timer);
}

/* -- Framebuffer ------------------------------------------------------------------ */

typedef uint32_t buffer_t;

static inline buffer_t framebuffer_init(uint32_t *pixel_width, uint32_t *pixel_height) {
  return (buffer_t)vx_framebuffer_init(pixel_width, pixel_height);
}

static inline void buffer_write(buffer_t buffer, uint32_t offset, const void *data, uint32_t data_len) {
  vx_buffer_write((vx_buffer)buffer, offset, data, data_len);
}

static inline void buffer_read(buffer_t buffer, uint32_t offset, void *data, uint32_t data_len) {
  vx_buffer_read((vx_buffer)buffer, offset, data, data_len);
}

/* -- Wokwi's experimental MCU API ---------------------------------------------------
 * Not supported in Velxio: a chip that calls one of these fails to compile
 * with that sentence, rather than at Run with a missing import. */
#define __VXW_UNSUPPORTED __attribute__((unavailable("Wokwi's experimental MCU API is not supported in Velxio")))

typedef struct {
  void *user_data;
  void (*callback)(void *user_data, uint32_t core, uint32_t sp);
  uint32_t sp_min;
  uint32_t sp_max;
  uint32_t reserved[8];
} sp_monitor_config_t;

void *_symbol_resolve(char *symbol_name) __VXW_UNSUPPORTED;
bool _mcu_read_memory(const void *address, void *target, uint32_t size) __VXW_UNSUPPORTED;
uint32_t _mcu_read_uint32(const void *address) __VXW_UNSUPPORTED;
void *_mcu_read_ptr(const void *address) __VXW_UNSUPPORTED;
uint32_t _mcu_read_pc(void) __VXW_UNSUPPORTED;
uint32_t _mcu_read_sp(void) __VXW_UNSUPPORTED;
uint32_t _mcu_monitor_sp(const sp_monitor_config_t *config) __VXW_UNSUPPORTED;

#ifdef __cplusplus
}
#endif

#endif /* WOKWI_COMPAT_H */
