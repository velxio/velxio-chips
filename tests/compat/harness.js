/**
 * Shared setup for the Wokwi-compat suites: boot one compat chip on its own
 * PinManager and clock, the way tests/sensors/harness.js boots a sensor.
 *
 * The fixture chips are written against wokwi-api.h only. Each also exports
 * a few test hooks (export_name("test_*")) that the suites call to drive the
 * API at a chosen instant and read back what it did; they are reached through
 * `hooks`.
 */
import { ChipInstance } from '../../harness/ChipRuntime.js';
import { PinManager } from '../../harness/PinManager.js';
import { loadChipWasm } from '../../harness/helpers.js';

export { skipWithoutWasm } from '../../harness/helpers.js';

export const US = 1_000n;
export const MS = 1_000_000n;

/**
 * @param {string} name  fixture base name (fixtures/<name>.wasm)
 * @param {object} [opts]
 * @param {Record<string, number>} [opts.wires]  chip pin name -> board pin id
 * @param {Map<string, number|string>} [opts.attrs]
 * @param {import('../../harness/SPIBus.js').SPIBus} [opts.spiBus]
 * @param {import('../../harness/I2CBus.js').I2CBus} [opts.i2cBus]
 */
export async function bootCompatChip(name, { wires = {}, attrs = new Map(), spiBus = null, i2cBus = null, legacyTimerSettle = false } = {}) {
  const pinManager = new PinManager();
  let now = 0n;
  let log = '';
  const tx = [];
  const inst = await ChipInstance.create({
    wasm: loadChipWasm(name),
    pinManager,
    spiBus,
    i2cBus,
    wires: new Map(Object.entries(wires)),
    attrs,
    simNanos: () => now,
    log: (text) => { log += text; },
    legacyTimerSettle,
  });
  inst.onUartTx((byte) => tx.push(byte));
  inst.start();
  return {
    inst,
    hooks: inst.exports,
    pinManager,
    attrs,
    /** Bytes the chip has sent on its UART(s), as a string. */
    tx: () => String.fromCharCode(...tx),
    log: () => log,
    now: () => now,
    /** Move the clock forward by `ns` and fire the timers that fell due. */
    advance(ns) {
      now += BigInt(ns);
      inst.tickTimers(now);
    },
    /** Move the clock to the instant `t` (never backwards). */
    advanceTo(t) {
      const target = BigInt(t);
      if (target < now) throw new Error(`advanceTo(${target}) is before now (${now})`);
      now = target;
      inst.tickTimers(now);
    },
    /** The handle the chip got for the pin it registered as `pinName`. */
    pinHandle(pinName) {
      return inst.pins.findIndex((p) => p.name === pinName);
    },
    setPin(pin, level) {
      pinManager.triggerPinChange(pin, Boolean(level));
    },
  };
}
