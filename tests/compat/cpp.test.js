/**
 * Wokwi compat: a C++ chip (clang++ -fno-exceptions). Its globals are
 * constructed once, before chip_init, and never destroyed: a global
 * std::vector is still whole in a timer callback long after setup, and the
 * destructor of another global never runs. See cpp-globals-chip.cpp.
 */
import { describe, it, expect } from 'vitest';
import { bootCompatChip, skipWithoutWasm, MS } from './harness.js';

const CHIP = 'cpp-globals-chip';
const DESTROYED = 7;

describe.skipIf(skipWithoutWasm(CHIP))('wokwi compat: C++ chip globals', () => {
  it('constructs the globals once, before chip_init', async () => {
    const chip = await bootCompatChip(CHIP, { wires: { DESTROYED } });
    expect(chip.hooks.test_constructions()).toBe(1);
    // {1, 2, 3} from its constructor, then chip_init's push_back(4)
    expect(chip.hooks.test_history_size()).toBe(4);
    expect(chip.hooks.test_constructions()).toBe(1); // a hook call constructs nothing
  });

  it('keeps the global vector alive in a timer callback after setup', async () => {
    const chip = await bootCompatChip(CHIP, { wires: { DESTROYED } });
    chip.advance(3n * MS + 1n);
    expect(chip.hooks.test_history_size()).toBe(7);
    const history = [];
    for (let i = 0; i < 7; i++) history.push(chip.hooks.test_history_at(i));
    expect(history).toEqual([1, 2, 3, 4, 5, 6, 7]);
  });

  it('never runs a global destructor', async () => {
    const chip = await bootCompatChip(CHIP, { wires: { DESTROYED } });
    expect(chip.pinManager.getPinState(DESTROYED)).toBe(false);
    chip.advance(10n * MS);
    chip.hooks.test_history_size();
    expect(chip.pinManager.getPinState(DESTROYED)).toBe(false);
    expect(chip.hooks.test_constructions()).toBe(1);
  });
});
