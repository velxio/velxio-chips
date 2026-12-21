/**
 * Wokwi compat: a chip of two source files that both include wokwi-api.h,
 * compiled into one module (scripts/compile-all.sh builds a tests/compat/
 * directory ending in -chip as one chip). The compat's state is weak data,
 * so the files share it. See multi-file-chip/main.c.
 */
import { describe, it, expect } from 'vitest';
import { SPIBus } from '../../harness/SPIBus.js';
import { bootCompatChip, skipWithoutWasm } from './harness.js';

const CHIP = 'multi-file-chip';
const IN = 4;

describe.skipIf(skipWithoutWasm(CHIP))('wokwi compat: a chip of several source files', () => {
  it('runs chip_init once, through the one chip_setup the link kept', async () => {
    const chip = await bootCompatChip(CHIP, { spiBus: new SPIBus(), wires: { IN } });
    expect(chip.hooks.test_init_runs()).toBe(1);
  });

  it('spi_init in one file selects on the CS pin the other registered', async () => {
    const chip = await bootCompatChip(CHIP, { spiBus: new SPIBus(), wires: { IN } });
    expect(chip.inst.spiDevices[0].cfg.cs).toBe(chip.pinHandle('CS'));
  });

  it('a watch in one file refuses a second watch on the same pin from the other', async () => {
    const chip = await bootCompatChip(CHIP, { spiBus: new SPIBus(), wires: { IN } });
    expect(chip.hooks.test_main_watch()).toBe(1);
    expect(chip.hooks.test_bus_watch()).toBe(0);
    chip.setPin(IN, 1);
    expect(chip.hooks.test_in_calls()).toBe(1);
    expect(chip.hooks.test_bus_in_calls()).toBe(0);
  });

  it('the UARTs of both files get their own slots', async () => {
    const chip = await bootCompatChip(CHIP, { spiBus: new SPIBus(), wires: { IN } });
    expect(chip.hooks.test_main_uart()).toBe(0);
    expect(chip.hooks.test_bus_uart()).toBe(1);
  });
});
