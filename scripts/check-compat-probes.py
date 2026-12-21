#!/usr/bin/env python3
"""Check the Wokwi compat layer at compile level, with the production compile.

Every probe is built by scripts/compile-chip.sh, the command the fixtures are
built with and the flags the Velxio backend uses (C++ through clang++
-fno-exceptions):

  tests/compat/compile/ok/
      Each *.c or *.cpp file is one chip, and each directory one chip made of
      every source in it, linked into one module. Each must compile without a
      warning, export chip_setup and __indirect_function_table, import its
      memory (env.memory), and import nothing else but the vx_* functions that
      sdk/velxio-chip.h declares (from env) and the WASI calls the hosts
      provide (from wasi_snapshot_preview1).

  include orders (generated here, not files)
      <time.h> and <sys/types.h> in C, <ctime>, <chrono> and <time.h> in C++:
      every subset of them, in every order, before and after "wokwi-api.h".
      The same checks as ok/, and timer_t must still be the compat's
      uint32_t after the last include.

  tests/compat/compile/fail/
      Each *.c or *.cpp file must FAIL to compile, and the compiler's output
      must contain the text of each "// expect-error: <text>" line the file
      starts with (the first line must be one).

Usage:
  python3 scripts/check-compat-probes.py [--sdk DIR] [--jobs N] [--keep DIR]

  --sdk DIR   the headers to check (default: $VELXIO_SDK_DIR, else sdk/)
  --jobs N    compiles run at once (default: the CPU count)
  --keep DIR  write the generated sources and the .wasm files there, and keep them

Needs a wasi-sdk: WASI_SDK, or one of the places compile-chip.sh looks in.
Exit status: 0 when every probe passes, 1 when one does not, 2 when the
check cannot run at all.
"""

import argparse
import itertools
import os
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
COMPILE_CHIP = ROOT / 'scripts' / 'compile-chip.sh'
PROBES = ROOT / 'tests' / 'compat' / 'compile'

C_SUFFIXES = ('.c',)
CXX_SUFFIXES = ('.cpp', '.cc', '.cxx')

# The WASI calls the hosts provide (harness/WasiShim.js and the app's).
WASI_ALLOWED = {
    'fd_write', 'proc_exit', 'clock_time_get', 'environ_sizes_get', 'environ_get',
    'args_sizes_get', 'args_get', 'random_get', 'fd_close', 'fd_seek', 'fd_read',
    'fd_fdstat_get', 'fd_prestat_get', 'fd_prestat_dir_name',
}

EXPECT_ERROR = re.compile(r'^\s*//\s*expect-error:\s*(.*?)\s*$')


class Failure(Exception):
    """A probe did not do what it must."""


# ── Reading a WebAssembly module ──────────────────────────────────────────────

KINDS = {0: 'func', 1: 'table', 2: 'memory', 3: 'global', 4: 'tag'}


def _uleb(data, pos):
    result = shift = 0
    while True:
        if pos >= len(data):
            raise Failure('the .wasm ends inside a LEB128 number')
        byte = data[pos]
        pos += 1
        result |= (byte & 0x7F) << shift
        shift += 7
        if not byte & 0x80:
            return result, pos


def _name(data, pos):
    length, pos = _uleb(data, pos)
    if pos + length > len(data):
        raise Failure('the .wasm ends inside a name')
    return data[pos:pos + length].decode('utf-8'), pos + length


def _limits(data, pos):
    flags = data[pos]
    pos += 1
    _, pos = _uleb(data, pos)
    if flags & 1:
        _, pos = _uleb(data, pos)
    return pos


def read_wasm(path):
    """The module's imports, as (module, name, kind), and exports, as (name, kind)."""
    data = Path(path).read_bytes()
    if data[:4] != b'\0asm':
        raise Failure(f'{path} is not a WebAssembly module')
    if data[4:8] != b'\x01\x00\x00\x00':
        raise Failure(f'{path}: unknown WebAssembly version {data[4:8].hex()}')
    imports, exports = [], []
    pos = 8
    while pos < len(data):
        section = data[pos]
        size, pos = _uleb(data, pos + 1)
        end = pos + size
        if end > len(data):
            raise Failure(f'{path}: section {section} runs past the end of the file')
        if section == 2:
            count, p = _uleb(data, pos)
            for _ in range(count):
                module, p = _name(data, p)
                name, p = _name(data, p)
                kind = data[p]
                p += 1
                if kind == 0:
                    _, p = _uleb(data, p)
                elif kind == 1:
                    p = _limits(data, p + 1)
                elif kind == 2:
                    p = _limits(data, p)
                elif kind == 3:
                    p += 2
                elif kind == 4:
                    _, p = _uleb(data, p + 1)
                else:
                    raise Failure(f'{path}: import {module}.{name} has an unknown kind {kind}')
                imports.append((module, name, KINDS[kind]))
        elif section == 7:
            count, p = _uleb(data, pos)
            for _ in range(count):
                name, p = _name(data, p)
                kind = data[p]
                _, p = _uleb(data, p + 1)
                exports.append((name, KINDS.get(kind, f'kind {kind}')))
        pos = end
    return imports, exports


# ── The API the hosts provide ─────────────────────────────────────────────────

def vx_functions(sdk):
    """The vx_* functions velxio-chip.h declares."""
    header = Path(sdk) / 'velxio-chip.h'
    text = header.read_text(encoding='utf-8')
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    names = set()
    for declaration in text.split(';'):
        if re.search(r'\bextern\b', declaration):
            names.update(re.findall(r'\b(vx_\w+)\s*\(', declaration))
    if not names:
        raise SystemExit(f'error: found no vx_* function in {header}')
    return names


def check_module(wasm, vx_names):
    imports, exports = read_wasm(wasm)
    problems = []
    if ('chip_setup', 'func') not in exports:
        problems.append('does not export the function chip_setup')
    if ('__indirect_function_table', 'table') not in exports:
        problems.append('does not export __indirect_function_table')
    if ('env', 'memory', 'memory') not in imports:
        problems.append('does not import its memory as env.memory')
    for module, name, kind in imports:
        if module == 'env':
            if name == 'memory' and kind == 'memory':
                continue
            if name in vx_names and kind == 'func':
                continue
            problems.append(f'imports env.{name} ({kind}), which velxio-chip.h does not declare')
        elif module == 'wasi_snapshot_preview1':
            if name not in WASI_ALLOWED or kind != 'func':
                problems.append(f'imports {module}.{name} ({kind}), a WASI call the hosts do not provide')
        else:
            problems.append(f'imports {module}.{name} ({kind}), from a module no host provides')
    return problems


# ── The probes ────────────────────────────────────────────────────────────────

def sources_of(path):
    if path.is_dir():
        return sorted(p for p in path.iterdir() if p.suffix in C_SUFFIXES + CXX_SUFFIXES)
    return [path]


def ok_probes():
    folder = PROBES / 'ok'
    probes = []
    for path in sorted(folder.iterdir()) if folder.is_dir() else []:
        if path.is_dir() or path.suffix in C_SUFFIXES + CXX_SUFFIXES:
            probes.append((f'ok/{path.name}', sources_of(path)))
    return probes


def fail_probes():
    folder = PROBES / 'fail'
    probes = []
    for path in sorted(folder.iterdir()) if folder.is_dir() else []:
        if path.suffix in C_SUFFIXES + CXX_SUFFIXES:
            probes.append((f'fail/{path.name}', path))
    return probes


def expected_errors(path):
    """The texts of the "// expect-error:" lines a fail probe starts with."""
    texts = []
    for line in path.read_text(encoding='utf-8').splitlines():
        match = EXPECT_ERROR.match(line)
        if not match:
            break
        if not match.group(1):
            raise Failure('an "// expect-error:" line with no text')
        texts.append(match.group(1))
    if not texts:
        raise Failure('the first line is not "// expect-error: <text>"')
    return texts


# What each system header gives the generated chip to use, so the probe
# fails if the header is in the translation unit but unusable.
C_HEADERS = {
    '<time.h>': '  { time_t now = time(0); (void)now; }',
    '<sys/types.h>': '  { off_t offset = 0; (void)offset; }',
}
CXX_HEADERS = {
    '<ctime>': '  { std::time_t now = std::time(nullptr); (void)now; }',
    '<chrono>': '  timer_start(timer, static_cast<uint32_t>(std::chrono::microseconds(250).count()), false);',
    '<time.h>': '  { ::time_t now = ::time(nullptr); (void)now; }',
}
COMPAT = '"wokwi-api.h"'


def include_orders(headers):
    """Every subset of the headers, in every order with wokwi-api.h."""
    for size in range(1, len(headers) + 1):
        for subset in itertools.combinations(headers, size):
            for order in itertools.permutations(subset + (COMPAT,)):
                yield order


def include_order_source(order, cxx):
    headers = CXX_HEADERS if cxx else C_HEADERS
    lines = [f'/* Generated by check-compat-probes.py. Include order: {", ".join(order)} */']
    lines += [f'#include {header}' for header in order]
    lines.append('')
    if cxx:
        lines += [
            'static_assert(__is_same(timer_t, uint32_t), "timer_t is the compat\'s uint32_t");',
            '',
            'static void on_timer(void *) {}',
            '',
            'void chip_init(void) {',
            '  const timer_config_t config = {nullptr, on_timer};',
        ]
    else:
        lines += [
            '_Static_assert(__builtin_types_compatible_p(timer_t, uint32_t), "timer_t is the compat\'s uint32_t");',
            '',
            'static void on_timer(void *user_data) { (void)user_data; }',
            '',
            'void chip_init(void) {',
            '  const timer_config_t config = { .user_data = 0, .callback = on_timer };',
        ]
    lines += ['  timer_t timer = timer_init(&config);', '  timer_start(timer, 1000, false);']
    lines += [headers[header] for header in order if header != COMPAT]
    lines += ['}', '']
    return '\n'.join(lines)


# ── Running them ──────────────────────────────────────────────────────────────

def compile_chip(sources, wasm, sdk):
    env = dict(os.environ, VELXIO_SDK_DIR=str(sdk))
    result = subprocess.run(
        ['bash', str(COMPILE_CHIP), *map(str, sources), str(wasm)],
        env=env, capture_output=True, text=True, timeout=600,
    )
    return result.returncode, result.stdout + result.stderr


def run_ok(sources, wasm, sdk, vx_names):
    status, output = compile_chip(sources, wasm, sdk)
    if status != 0:
        raise Failure(f'did not compile (exit {status}):\n{output}')
    if 'warning:' in output:
        raise Failure(f'compiled with a warning:\n{output}')
    problems = check_module(wasm, vx_names)
    if problems:
        raise Failure('; '.join(problems))
    return 'compiled; exports chip_setup; imports only env.memory, vx_* and allowed WASI calls'


def run_fail(source, wasm, sdk):
    texts = expected_errors(source)
    status, output = compile_chip([source], wasm, sdk)
    if status == 0:
        raise Failure('compiled, but it must not')
    missing = [text for text in texts if text not in output]
    if missing:
        raise Failure('failed to compile, but the output lacks: '
                      + ' | '.join(repr(t) for t in missing) + f'\n{output}')
    return f'failed to compile, saying {len(texts)} expected thing(s)'


def fail_now(message):
    raise Failure(message)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('--sdk', default=os.environ.get('VELXIO_SDK_DIR') or str(ROOT / 'sdk'))
    parser.add_argument('--jobs', type=int, default=os.cpu_count() or 2)
    parser.add_argument('--keep', default=None)
    args = parser.parse_args()

    sdk = Path(args.sdk).resolve()
    for header in ('velxio-chip.h', 'wokwi-compat.h', 'wokwi-api.h'):
        if not (sdk / header).is_file():
            print(f'error: {sdk / header} not found', file=sys.stderr)
            return 2
    vx_names = vx_functions(sdk)

    work = Path(args.keep).resolve() if args.keep else Path(tempfile.mkdtemp(prefix='compat-probes-'))
    work.mkdir(parents=True, exist_ok=True)

    jobs = []  # (label, callable)
    oks = ok_probes()
    fails = fail_probes()
    if not oks or not fails:
        print(f'error: no probes under {PROBES / "ok"} or {PROBES / "fail"}', file=sys.stderr)
        return 2
    for label, sources in oks:
        wasm = work / (label.replace('/', '_') + '.wasm')
        if not sources:
            jobs.append((label, lambda: fail_now('a directory with no .c or .cpp source')))
            continue
        jobs.append((label, lambda s=sources, w=wasm: run_ok(s, w, sdk, vx_names)))
    for cxx, headers in ((False, C_HEADERS), (True, CXX_HEADERS)):
        for n, order in enumerate(include_orders(tuple(headers)), 1):
            language = 'C++' if cxx else 'C'
            source = work / f'include-order-{"cpp" if cxx else "c"}-{n:02d}{".cpp" if cxx else ".c"}'
            source.write_bytes(include_order_source(order, cxx).encode('utf-8'))
            label = f'include order ({language}): {" ".join(order)}'
            jobs.append((label, lambda s=source: run_ok([s], s.with_suffix('.wasm'), sdk, vx_names)))
    for label, source in fails:
        wasm = work / (label.replace('/', '_') + '.wasm')
        jobs.append((label, lambda s=source, w=wasm: run_fail(s, w, sdk)))

    def attempt(job):
        label, run = job
        try:
            return label, True, run()
        except Failure as failure:
            return label, False, str(failure)
        except Exception as error:  # a crash is a failure too, never a pass
            return label, False, f'{type(error).__name__}: {error}'

    print(f'Checking {len(jobs)} compat probes against {sdk}')
    with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        results = list(pool.map(attempt, jobs))

    failed = 0
    for label, passed, detail in results:
        if passed:
            print(f'  ok    {label}')
        else:
            failed += 1
            print(f'  FAIL  {label}: {detail}')

    if not args.keep:
        shutil.rmtree(work, ignore_errors=True)

    print()
    print(f'{len(results) - failed} of {len(results)} compat probes passed' + (f'; {failed} FAILED' if failed else ''))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
