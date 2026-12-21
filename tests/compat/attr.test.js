/**
 * Wokwi compat: attr_read returns a uint32_t, and a negative attribute comes
 * back as its two's complement, so (int)attr_read() reads -40 for -40.
 * Out-of-range values clamp, NaN reads 0. See attr-chip.c.
 */
import { describe, it, expect } from 'vitest';
import { bootCompatChip, skipWithoutWasm } from './harness.js';

const CHIP = 'attr-chip';

async function readOffset(value) {
  const chip = await bootCompatChip(CHIP, { attrs: new Map([['offset', value]]) });
  return { int: chip.hooks.test_offset_int(), uint: chip.hooks.test_offset_uint() >>> 0 };
}

describe.skipIf(skipWithoutWasm(CHIP))('wokwi compat: attr_read', () => {
  it('a negative attribute reads back through (int)attr_read', async () => {
    expect(await readOffset(-40)).toEqual({ int: -40, uint: 0xffffffd8 });
    expect(await readOffset(-1)).toEqual({ int: -1, uint: 0xffffffff });
  });

  it('a slider moved below zero mid-run reads negative on the next read', async () => {
    const attrs = new Map([['offset', 12]]);
    const chip = await bootCompatChip(CHIP, { attrs });
    expect(chip.hooks.test_offset_int()).toBe(12);
    attrs.set('offset', -273);
    expect(chip.hooks.test_offset_int()).toBe(-273);
  });

  it('positive values and the default are unchanged', async () => {
    expect(await readOffset(0)).toEqual({ int: 0, uint: 0 });
    expect(await readOffset(1234)).toEqual({ int: 1234, uint: 1234 });
    expect(await readOffset(3_000_000_000)).toEqual({ int: 3_000_000_000 | 0, uint: 3_000_000_000 });
    const chip = await bootCompatChip(CHIP);
    expect(chip.hooks.test_offset_int()).toBe(0);
  });

  it('fractions truncate toward zero', async () => {
    expect((await readOffset(3.9)).int).toBe(3);
    expect((await readOffset(-3.9)).int).toBe(-3);
  });

  it('out-of-range values clamp and NaN reads 0', async () => {
    expect((await readOffset(1e10)).uint).toBe(0xffffffff);
    expect((await readOffset(-1e10)).uint).toBe(0x80000000);
    expect((await readOffset(Number.NaN)).uint).toBe(0);
  });

  it('attr_read_float keeps the sign and the fraction', async () => {
    const attrs = new Map();
    const chip = await bootCompatChip(CHIP, { attrs });
    expect(chip.hooks.test_gain()).toBeCloseTo(1.5, 6); // its default
    attrs.set('gain', -40.25);
    expect(chip.hooks.test_gain()).toBeCloseTo(-40.25, 6);
  });
});
