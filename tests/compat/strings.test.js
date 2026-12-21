/**
 * Wokwi compat: the string API (string_t, STRING_NULL, string_get_length,
 * string_read, and the older names kept as aliases). See strings-chip.c.
 */
import { describe, it, expect } from 'vitest';
import { bootCompatChip, skipWithoutWasm } from './harness.js';

const CHIP = 'strings-chip';
const MARK = 0x7e; // '~', what the chip fills its buffer with before a read

function bytesAt(chip, count) {
  const ptr = chip.hooks.test_buffer();
  return [...new Uint8Array(chip.inst.memory.buffer, ptr, count)];
}

function textAt(chip, count) {
  return String.fromCharCode(...bytesAt(chip, count));
}

describe.skipIf(skipWithoutWasm(CHIP))('wokwi compat: strings', () => {
  it('reads a string attribute back with string_get_length and string_read', async () => {
    const chip = await bootCompatChip(CHIP, { attrs: new Map([['label', 'Velxio']]) });
    expect(chip.hooks.test_label_handle()).not.toBe(0); // not STRING_NULL
    expect(chip.hooks.test_label_length()).toBe(6);

    expect(chip.hooks.test_label_read(64)).toBe(6);
    const bytes = bytesAt(chip, 8);
    expect(textAt(chip, 6)).toBe('Velxio');
    expect(bytes[6]).toBe(0); // NUL-terminated: it fits
    expect(bytes[7]).toBe(MARK); // nothing written past the NUL
  });

  it('counts a non-ASCII value in bytes, so a buffer of the length + 1 holds all of it', async () => {
    const chip = await bootCompatChip(CHIP, { attrs: new Map([['label', '°C']]) });
    expect(chip.hooks.test_label_length()).toBe(3); // ° is two bytes in UTF-8
    expect(chip.hooks.test_label_read(4)).toBe(3);
    expect(new TextDecoder().decode(new Uint8Array(bytesAt(chip, 3)))).toBe('°C');
    expect(bytesAt(chip, 4)[3]).toBe(0);
  });

  it('the numeric attribute registered before the strings is still its own', async () => {
    const chip = await bootCompatChip(CHIP, {
      attrs: new Map([['label', 'Velxio'], ['threshold', 9]]),
    });
    expect(chip.hooks.test_threshold()).toBe(9);
    expect(chip.hooks.test_label_length()).toBe(6);
  });

  it('a read into a short buffer stays inside it and copies a prefix', async () => {
    const chip = await bootCompatChip(CHIP, { attrs: new Map([['label', 'Velxio']]) });
    const n = chip.hooks.test_label_read(4);
    expect(n).toBeGreaterThan(0);
    expect(n).toBeLessThanOrEqual(4);
    expect(textAt(chip, n)).toBe('Velxio'.slice(0, n));
    expect(bytesAt(chip, 5)[4]).toBe(MARK); // byte 4 is past the buffer
  });

  it('follows the attribute when it changes', async () => {
    const attrs = new Map([['label', 'one']]);
    const chip = await bootCompatChip(CHIP, { attrs });
    expect(chip.hooks.test_label_length()).toBe(3);
    attrs.set('label', 'three');
    expect(chip.hooks.test_label_length()).toBe(5);
    expect(chip.hooks.test_label_read(64)).toBe(5);
    expect(textAt(chip, 5)).toBe('three');
  });

  it('an attribute nothing set reads as the empty string', async () => {
    const chip = await bootCompatChip(CHIP);
    expect(chip.hooks.test_unit_length()).toBe(0);
  });

  it('STRING_NULL has length 0 and reads 0 bytes', async () => {
    const chip = await bootCompatChip(CHIP, { attrs: new Map([['label', 'Velxio']]) });
    expect(chip.hooks.test_null_length()).toBe(0);
    expect(chip.hooks.test_null_read()).toBe(0);
  });

  it('attr_string_get_length and attr_string_read take the same string_t', async () => {
    const chip = await bootCompatChip(CHIP, { attrs: new Map([['label', 'Velxio']]) });
    expect(chip.hooks.test_alias_length()).toBe(6);
    expect(chip.hooks.test_alias_read(64)).toBe(6);
    expect(textAt(chip, 6)).toBe('Velxio');
  });
});
