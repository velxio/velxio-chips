/**
 * Wokwi compat: timer_config_t with positional initializers,
 * { user_data, callback }, hands the callback its user_data; timer_start
 * takes microseconds, timer_start_ns_d nanoseconds as a double. See
 * timer-chip.c.
 */
import { describe, it, expect } from 'vitest';
import { bootCompatChip, skipWithoutWasm, US } from './harness.js';

const CHIP = 'timer-chip';

describe.skipIf(skipWithoutWasm(CHIP))('wokwi compat: timers', () => {
  it('a positional timer_config_t calls its callback with its user_data', async () => {
    const chip = await bootCompatChip(CHIP);
    chip.advance(249n * US);
    expect(chip.hooks.test_fired_a()).toBe(0);
    chip.advance(2n * US);
    expect(chip.hooks.test_fired_a()).toBe(1); // timer A's record, through its user_data
    expect(chip.hooks.test_fired_b()).toBe(0); // and not timer B's
    expect(chip.hooks.test_at_a()).toBe(250n * US); // get_sim_nanos in the callback
    chip.advance(1000n * US);
    expect(chip.hooks.test_fired_a()).toBe(1); // a one-shot
  });

  it('timer_start_ns_d takes nanoseconds as a double', async () => {
    const chip = await bootCompatChip(CHIP);
    chip.advance(10_000n);
    chip.hooks.test_start_b_ns_d(1500.7);
    chip.advance(1499n);
    expect(chip.hooks.test_fired_b()).toBe(0);
    chip.advance(1n);
    expect(chip.hooks.test_fired_b()).toBe(1);
    expect(chip.hooks.test_at_b()).toBe(11_500n);
    expect(chip.hooks.test_at_b_d()).toBe(11_500);
  });
});
