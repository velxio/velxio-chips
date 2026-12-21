/**
 * A callback that fails leaves the chip's C stack where the callback found it,
 * in the harness as in the app's runtimes (velxio-prod #511).
 *
 * stack-chip.c's timer callback fails an assert from its second reading on.
 * A failure unwinds the chip's wasm frames but not the C stack they took:
 * left there, the stack pointer sank with every failure until the chip's
 * stack ran into its own data, its reading count included.
 */
import { describe, it, expect } from 'vitest';
import { bootCompatChip, skipWithoutWasm, MS } from './harness.js';

const CHIP = 'stack-chip';
const FAILURES = 5000;

describe.skipIf(skipWithoutWasm(CHIP))('a callback that fails', () => {
  it("leaves the chip's C stack where the callback found it, every time", async () => {
    const chip = await bootCompatChip(CHIP);
    // compile-chip.sh exports the pointer, as the app's compile does.
    const sp = chip.hooks.__stack_pointer;
    expect(sp).toBeInstanceOf(WebAssembly.Global);
    const top = sp.value;
    chip.advance(MS); // the first reading passes
    expect(chip.log()).toBe('reading 1\n');
    for (let k = 0; k < FAILURES; k++) chip.advance(MS);
    expect(sp.value).toBe(top);
    // Its data is its own: the count goes on, and each failure says its line.
    expect(chip.log()).toContain(`reading ${FAILURES + 1}\nAssertion failed: readings < 2`);
  });
});
