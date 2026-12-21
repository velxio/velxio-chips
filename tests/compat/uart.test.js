/**
 * Wokwi compat: the UART contract. uart_write returns false while an earlier
 * write is still going out; write_done comes count * 10 bits / baud after
 * the write (baud 0 counts as 9600), from the simulation, after uart_write
 * has returned; a chip that sends its next chunk from write_done does not
 * recurse. The bytes themselves reach the other side at once. See
 * uart-chip.c.
 */
import { describe, it, expect } from 'vitest';
import { bootCompatChip, skipWithoutWasm } from './harness.js';

const CHIP = 'uart-chip';

/** The time `count` bytes take on the wire at `baud`, 8N1, in nanoseconds. */
const wireNanos = (count, baud) => (count * 10 * 1e9) / baud;

async function boot(baud) {
  return bootCompatChip(CHIP, { attrs: new Map([['baud', baud]]) });
}

describe.skipIf(skipWithoutWasm(CHIP))('wokwi compat: uart_write', () => {
  it('is busy while its bytes go out, and write_done comes after count * 10 / baud', async () => {
    const chip = await boot(9600);
    const t = wireNanos(4, 9600); // 4.1667 ms

    expect(chip.hooks.test_write(4)).toBe(1);
    expect(chip.tx()).toBe('ABCD'); // on the other side at once
    expect(chip.hooks.test_write(1)).toBe(0); // busy: refused...
    expect(chip.tx()).toBe('ABCD'); // ...and nothing sent
    expect(chip.hooks.test_done()).toBe(0);

    chip.advanceTo(Math.floor(t * 0.99));
    expect(chip.hooks.test_done()).toBe(0);
    expect(chip.hooks.test_write(1)).toBe(0); // still busy

    chip.advanceTo(Math.ceil(t * 1.01));
    expect(chip.hooks.test_done()).toBe(1);
    expect(chip.hooks.test_done_inside_write()).toBe(0);
    expect(Math.abs(Number(chip.hooks.test_last_done_at()) - t)).toBeLessThanOrEqual(1);

    expect(chip.hooks.test_write(2)).toBe(1); // free again
    expect(chip.tx()).toBe('ABCDEF');
  });

  it('times the write at the UART baud: 12 bytes at 115200', async () => {
    const chip = await boot(115200);
    const t = wireNanos(12, 115200); // 1.0417 ms
    expect(chip.hooks.test_write(12)).toBe(1);
    chip.advanceTo(Math.floor(t * 0.99));
    expect(chip.hooks.test_done()).toBe(0);
    chip.advanceTo(Math.ceil(t * 1.01));
    expect(chip.hooks.test_done()).toBe(1);
    expect(Math.abs(Number(chip.hooks.test_last_done_at()) - t)).toBeLessThanOrEqual(1);
  });

  it('baud 0 counts as 9600', async () => {
    const chip = await boot(0);
    const t = wireNanos(4, 9600);
    expect(chip.hooks.test_write(4)).toBe(1);
    chip.advanceTo(Math.floor(t * 0.99));
    expect(chip.hooks.test_done()).toBe(0);
    chip.advanceTo(Math.ceil(t * 1.01));
    expect(chip.hooks.test_done()).toBe(1);
  });

  it('a chip that sends its next chunk from write_done does not recurse', async () => {
    const chip = await boot(9600);
    const chunk = wireNanos(3, 9600); // 3.125 ms exactly

    expect(chip.hooks.test_send_chunks(5, 3)).toBe(1);
    expect(chip.tx()).toBe('ABC');
    chip.advanceTo(chunk / 2);
    expect(chip.hooks.test_done()).toBe(0);
    expect(chip.tx()).toBe('ABC'); // the next chunk waits for write_done

    chip.advanceTo(chunk * 1.5);
    expect(chip.hooks.test_done()).toBe(1);
    expect(chip.tx()).toBe('ABCDEF');
    chip.advanceTo(chunk * 2.5);
    expect(chip.hooks.test_done()).toBe(2);
    expect(chip.tx()).toBe('ABCDEFGHI');

    chip.advanceTo(chunk * 5.5);
    expect(chip.hooks.test_done()).toBe(5);
    expect(chip.tx()).toBe('ABCDEFGHIJKLMNO');
    expect(chip.hooks.test_refused()).toBe(0); // each chunk found the UART free
    expect(chip.hooks.test_max_depth()).toBe(1); // never inside another write_done
    expect(chip.hooks.test_done_inside_write()).toBe(0);
    expect(chip.hooks.test_last_done_at()).toBe(BigInt(chunk * 5));

    chip.advanceTo(chunk * 20);
    expect(chip.hooks.test_done()).toBe(5); // and then nothing more
  });

  it('a chain keeps its cadence when the simulation steps over several chunks at once', async () => {
    const chip = await boot(9600);
    const chunk = wireNanos(3, 9600);
    expect(chip.hooks.test_send_chunks(4, 3)).toBe(1);
    chip.advanceTo(chunk * 100); // one step past every deadline
    expect(chip.hooks.test_done()).toBe(4);
    expect(chip.tx()).toBe('ABCDEFGHIJKL');
    expect(chip.hooks.test_max_depth()).toBe(1);
    expect(chip.hooks.test_last_done_at()).toBe(BigInt(chunk * 4)); // not 100 chunks' time
  });

  it('a chain from write_done keeps going on a host that undoes a restart made in its own timer callback', async () => {
    // Velxio's runtimes before velxio#457 settled a one-shot after its
    // callback, which undid a start the callback made on that timer: with
    // one timer per UART, the chunk sent from write_done never got its own.
    const chip = await bootCompatChip(CHIP, { attrs: new Map([['baud', 9600]]), legacyTimerSettle: true });
    const chunk = wireNanos(3, 9600);
    expect(chip.hooks.test_send_chunks(5, 3)).toBe(1);
    for (let i = 1; i <= 5; i++) chip.advanceTo(Math.ceil(chunk * i + 1));
    expect(chip.hooks.test_done()).toBe(5);
    expect(chip.tx()).toBe('ABCDEFGHIJKLMNO');
    expect(chip.hooks.test_refused()).toBe(0);
    expect(chip.hooks.test_max_depth()).toBe(1);
  });

  it('a write_done that never comes leaves the UART free once its bytes are out', async () => {
    const chip = await boot(9600);
    const t = wireNanos(4, 9600);
    expect(chip.hooks.test_write(4)).toBe(1);
    for (const timer of chip.inst.timers) timer.active = false; // the host loses it
    chip.advanceTo(Math.floor(t * 0.99));
    expect(chip.hooks.test_write(1)).toBe(0); // still on the wire
    chip.advanceTo(Math.ceil(t * 1.01));
    expect(chip.hooks.test_done()).toBe(0);
    expect(chip.hooks.test_write(1)).toBe(1); // free by the clock
    expect(chip.tx()).toBe('ABCDE');
  });

  it('rx_data gets its user_data and the byte', async () => {
    const chip = await boot(9600);
    chip.inst.feedUart(0x55);
    chip.inst.feedUart(0x0d);
    expect(chip.hooks.test_rx_count()).toBe(2);
    expect(chip.hooks.test_last_rx()).toBe(0x0d);
  });
});

describe.skipIf(skipWithoutWasm('uart-valued-done-chip'))('wokwi compat: a write_done declared to return a value', () => {
  it('is called, as in Wokwi, and a chain sent from it keeps going', async () => {
    const chip = await bootCompatChip('uart-valued-done-chip');
    const chunk = wireNanos(2, 9600);
    expect(chip.hooks.test_send_chunks(4)).toBe(1);
    chip.advanceTo(Math.ceil(chunk * 4 + 1));
    expect(chip.hooks.test_done()).toBe(4);
    expect(chip.tx()).toBe('abcdefgh');
  });
});
