#!/usr/bin/env bash
# Compile one custom chip to WASM.
#
# The velxio backend uses these exact flags, so the emitted .wasm runs
# unchanged inside the app. Output goes wherever you point it; the test
# suites look in <repo>/fixtures/ via harness/helpers.js.
#
# Usage: bash scripts/compile-chip.sh <source>... <output.wasm>
#   e.g. bash scripts/compile-chip.sh chips/cpu/8080.c fixtures/8080.wasm
#
# A chip is one source file, or several linked into one module. C sources
# (.c) go through clang; C++ sources (.cpp, .cc, .cxx) through clang++ with
# -fno-exceptions: wasi-sdk 22 ships no exception runtime, and with
# exceptions on, the __cxa_* calls become imports that no host provides.
# The sources of one chip are all C or all C++.
#
# Environment:
#   WASI_SDK        the wasi-sdk install (else /opt/wasi-sdk, /usr/local/wasi-sdk
#                   or ~/wasi-sdk, the first that exists)
#   VELXIO_SDK_DIR  the directory holding velxio-chip.h and wokwi-*.h
#                   (default: the repo's sdk/). Pointing it at a modified copy
#                   is how a change to the headers is tried without touching them.

set -euo pipefail

if [ $# -lt 2 ]; then
  echo "Usage: $0 <source>... <output.wasm>" >&2
  echo "  e.g. $0 chips/cpu/8080.c fixtures/8080.wasm" >&2
  exit 64
fi

OUTPUT="${*: -1}"
SOURCES=("${@:1:$#-1}")

if [ -z "${WASI_SDK:-}" ]; then
  for candidate in /opt/wasi-sdk /usr/local/wasi-sdk "$HOME/wasi-sdk"; do
    if [ -d "$candidate" ]; then WASI_SDK="$candidate"; break; fi
  done
fi

if [ -z "${WASI_SDK:-}" ] || [ ! -x "$WASI_SDK/bin/clang" ]; then
  echo "ERROR: wasi-sdk not found. Set the WASI_SDK environment variable to a" >&2
  echo "wasi-sdk 22 (or newer) install: https://github.com/WebAssembly/wasi-sdk/releases" >&2
  exit 1
fi

HERE="$(cd "$(dirname "$0")" && pwd)"
SDK_INCLUDE="${VELXIO_SDK_DIR:-$HERE/../sdk}"

if [ ! -f "$SDK_INCLUDE/velxio-chip.h" ]; then
  echo "ERROR: SDK header not found at $SDK_INCLUDE/velxio-chip.h" >&2
  exit 1
fi

c_sources=0
cxx_sources=0
for source in "${SOURCES[@]}"; do
  case "$source" in
    *.c) c_sources=$((c_sources+1)) ;;
    *.cpp|*.cc|*.cxx) cxx_sources=$((cxx_sources+1)) ;;
    *)
      echo "ERROR: $source is not a C (.c) or C++ (.cpp, .cc, .cxx) source" >&2
      exit 64
      ;;
  esac
  if [ ! -f "$source" ]; then
    echo "ERROR: no such source: $source" >&2
    exit 66
  fi
done

if [ "$c_sources" -gt 0 ] && [ "$cxx_sources" -gt 0 ]; then
  echo "ERROR: a chip's sources are all C or all C++; got both: ${SOURCES[*]}" >&2
  exit 64
fi

if [ "$cxx_sources" -gt 0 ]; then
  COMPILER=("$WASI_SDK/bin/clang++" -fno-exceptions)
else
  COMPILER=("$WASI_SDK/bin/clang")
fi

mkdir -p "$(dirname "$OUTPUT")"

"${COMPILER[@]}" \
  --target=wasm32-unknown-wasip1 \
  -O2 \
  -nostartfiles \
  -Wl,--import-memory \
  -Wl,--export-table \
  -Wl,--no-entry \
  -Wl,--export=chip_setup \
  -Wl,--export=__stack_pointer \
  -Wl,--allow-undefined \
  -I"$SDK_INCLUDE" \
  "${SOURCES[@]}" \
  -o "$OUTPUT"

echo "✓ $OUTPUT ($(wc -c < "$OUTPUT") bytes)"
