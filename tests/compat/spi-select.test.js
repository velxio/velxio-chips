/**
 * Wokwi compat: the SPI select. Wokwi's spi_config_t has no select line;
 * the compat hands the host the first pin the chip registered under a
 * select's name (CS, CSN, CSB, NCS, CS_N, SS, NSS, SSN, SS_N in any case,
 * with an optional leading / ~ ! or trailing #), else none (always on the
 * bus). The harness's bus clocks a chip only while its select is low, as
 * velxio-chip.h says the hosts do. See spi-select-chip.c: it registers DC
 * before its select pin.
 */
import { describe, it, expect } from 'vitest';
import { SPIBus } from '../../harness/SPIBus.js';
import { bootCompatChip, skipWithoutWasm } from './harness.js';

const CHIP = 'spi-select-chip';
const NO_PIN = -1;

const SELECTS = [
  'CS', 'cs', 'Cs', 'CSN', 'csn', 'nCS', 'NCS', 'CSB', 'CS_N', 'cs_n',
  'SS', 'ss', 'NSS', 'nss', 'SSN', 'SS_N',
  '/CS', '~CS', '!CS', 'CS#', '/SS', '!NSS', '~ss_n', '/CS#',
];
const NOT_SELECTS = ['CE', 'nCE', 'CSX', 'SCS', 'CS1', 'SEL', 'C/S', 'SPI_CS', 'CS##', '#CS', 'S'];

async function boot(attrs, opts = {}) {
  return bootCompatChip(CHIP, { attrs: new Map(Object.entries(attrs)), spiBus: new SPIBus(), ...opts });
}

/** The select the chip handed the host in vx_spi_attach. */
const selectOf = (chip) => chip.inst.spiDevices[0].cfg.cs;

describe.skipIf(skipWithoutWasm(CHIP))('wokwi compat: SPI select', () => {
  it('is the pin named CS, not DC, which was registered first', async () => {
    const chip = await boot({});
    expect(chip.pinHandle('DC')).toBe(0);
    expect(selectOf(chip)).toBe(chip.pinHandle('CS'));
    expect(selectOf(chip)).not.toBe(chip.pinHandle('DC'));
  });

  it.each(SELECTS)('a pin named %s is the select', async (name) => {
    const chip = await boot({ select: name });
    expect(chip.pinHandle(name)).toBeGreaterThan(0);
    expect(selectOf(chip)).toBe(chip.pinHandle(name));
  });

  it.each(NOT_SELECTS)('a pin named %s is not a select: the chip is always on the bus', async (name) => {
    const chip = await boot({ select: name });
    expect(chip.pinHandle(name)).toBeGreaterThan(0);
    expect(selectOf(chip)).toBe(NO_PIN);
  });

  it('the first select-named pin wins', async () => {
    const chip = await boot({ select: 'CS', second_select: 'SS' });
    expect(selectOf(chip)).toBe(chip.pinHandle('CS'));
    const late = await boot({ select: 'CE', second_select: 'nSS' });
    expect(selectOf(late)).toBe(late.pinHandle('nSS'));
  });

  it('on the bus, the chip is clocked while CS is low, whatever DC does', async () => {
    const DC = 20;
    const CS = 21;
    const spiBus = new SPIBus();
    const chip = await bootCompatChip(CHIP, {
      spiBus,
      wires: { DC, CS, SCK: 22, MOSI: 23, MISO: 24 },
    });
    chip.setPin(CS, 1);
    chip.setPin(DC, 0);
    expect(spiBus.transferBytes([0x11, 0x22])).toEqual([0xff, 0xff]); // not selected
    expect(chip.hooks.test_done()).toBe(0);

    chip.setPin(CS, 0);
    chip.setPin(DC, 1);
    expect(spiBus.transferBytes([0x11, 0x22])).toEqual([0xa5, 0x5a]);
    expect(chip.hooks.test_done()).toBe(1); // done got its user_data
    expect(chip.hooks.test_last_count()).toBe(2);
    expect([chip.hooks.test_mosi(0), chip.hooks.test_mosi(1)]).toEqual([0x11, 0x22]);

    chip.setPin(CS, 1);
    expect(spiBus.transferBytes([0x33])).toEqual([0xff]); // deselected again
    expect(chip.hooks.test_done()).toBe(1);
  });

  it('a chip with no select pin is clocked whatever its pins do', async () => {
    const spiBus = new SPIBus();
    const chip = await bootCompatChip(CHIP, {
      spiBus,
      attrs: new Map([['select', 'CE']]),
      wires: { DC: 20, CE: 21, SCK: 22, MOSI: 23, MISO: 24 },
    });
    chip.setPin(20, 1);
    chip.setPin(21, 1);
    expect(spiBus.transferBytes([0x01, 0x02])).toEqual([0xa5, 0x5a]);
    expect(chip.hooks.test_done()).toBe(1);
  });
});
