/**
 * Wokwi compat: one watch per pin. A second pin_watch on a watched pin
 * returns false and adds nothing; after pin_watch_stop a new watch is
 * accepted; a watched edge runs the callback once. See watch-chip.c.
 */
import { describe, it, expect } from 'vitest';
import { bootCompatChip, skipWithoutWasm } from './harness.js';

const CHIP = 'watch-chip';
const IN = 2;
const OTHER = 3;

async function boot() {
  return bootCompatChip(CHIP, { wires: { IN, OTHER } });
}

describe.skipIf(skipWithoutWasm(CHIP))('wokwi compat: pin_watch', () => {
  it('the first watch on a pin is accepted and its edge runs the callback once', async () => {
    const chip = await boot();
    expect(chip.hooks.test_first_watch()).toBe(1);
    chip.setPin(IN, 1);
    expect(chip.hooks.test_first_calls()).toBe(1);
    chip.setPin(IN, 0);
    expect(chip.hooks.test_first_calls()).toBe(2);
  });

  it('a second watch on the same pin returns false and is not called', async () => {
    const chip = await boot();
    expect(chip.hooks.test_watch_again()).toBe(0);
    chip.setPin(IN, 1);
    expect(chip.hooks.test_first_calls()).toBe(1); // once, not twice
    expect(chip.hooks.test_second_calls()).toBe(0);
  });

  it('a watch on another pin is accepted', async () => {
    const chip = await boot();
    expect(chip.hooks.test_watch_other()).toBe(1);
    chip.setPin(OTHER, 1);
    expect(chip.hooks.test_other_calls()).toBe(1);
    expect(chip.hooks.test_first_calls()).toBe(0);
  });

  it('after pin_watch_stop the pin is quiet, and a new watch returns true', async () => {
    const chip = await boot();
    chip.hooks.test_stop();
    chip.setPin(IN, 1);
    expect(chip.hooks.test_first_calls()).toBe(0);

    expect(chip.hooks.test_watch_again()).toBe(1);
    chip.setPin(IN, 0);
    expect(chip.hooks.test_second_calls()).toBe(1); // the new watch, once
    expect(chip.hooks.test_first_calls()).toBe(0); // the stopped one stays stopped
    expect(chip.hooks.test_second_last_value()).toBe(0);
    expect(chip.hooks.test_second_last_pin()).toBe(chip.hooks.test_in_pin());

    // ...and that watch is now the one: another is refused again.
    expect(chip.hooks.test_watch_again()).toBe(0);
    chip.setPin(IN, 1);
    expect(chip.hooks.test_second_calls()).toBe(2);
  });

  it('pin_watch on NO_PIN returns false', async () => {
    const chip = await boot();
    expect(chip.hooks.test_watch_no_pin()).toBe(0);
  });
});
