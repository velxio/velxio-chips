/**
 * Shared test helpers: fixture resolution for compiled chip .wasm files.
 * Fixtures live in <repo>/fixtures/, one level above harness/.
 */
import { existsSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, resolve } from 'node:path';

const here = dirname(fileURLToPath(import.meta.url));

/** Resolve a path inside the repo-root fixtures/ directory. */
export function fixture(name) {
  return resolve(here, '..', 'fixtures', name);
}

/** Load a compiled chip .wasm by base name (without extension). */
export function loadChipWasm(name) {
  const p = fixture(`${name}.wasm`);
  if (!existsSync(p)) {
    throw new Error(`Missing fixture: ${p}. Run scripts/compile-all.sh.`);
  }
  return readFileSync(p);
}

/** Returns true iff the compiled .wasm is present. To skip a suite for want
 *  of a .wasm, use skipWithoutWasm(), which never skips in CI. */
export function chipWasmExists(name) {
  return existsSync(fixture(`${name}.wasm`));
}

/** Whether this is a CI run: the CI variable is set (GitHub Actions sets
 *  CI=true), and not to "false" or "0". */
export function inCI() {
  const ci = process.env.CI;
  return ci !== undefined && ci !== '' && ci !== '0' && ci.toLowerCase() !== 'false';
}

/**
 * The condition for it.skipIf() / describe.skipIf() on the chips a suite
 * loads: true when one of their .wasm files is missing, so a local run skips
 * what has not been compiled yet. In CI it is always false: a missing .wasm
 * is a failure there, not a skip, and the suite fails on loadChipWasm's
 * "Missing fixture" (a skip once hid an uncompiled suite for months).
 */
export function skipWithoutWasm(...names) {
  if (inCI()) return false;
  return names.some((name) => !chipWasmExists(name));
}

/** Format a 16-bit address as 0xXXXX, useful for assertion messages. */
export function hex16(v) {
  return '0x' + (v & 0xffff).toString(16).padStart(4, '0').toUpperCase();
}

/** Format an 8-bit byte as 0xXX. */
export function hex8(v) {
  return '0x' + (v & 0xff).toString(16).padStart(2, '0').toUpperCase();
}
