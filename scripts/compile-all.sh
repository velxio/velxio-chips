#!/usr/bin/env bash
# Compile every chip into fixtures/<name>.wasm:
#   - every chip source under chips/{cpu,bus,bundled,sensors}/ (.c or .cpp)
#   - the test-only chips under tests/compat/: each .c or .cpp file there is
#     one chip, and each directory whose name ends in -chip is one chip made
#     of every source in it (a multi-file chip)
#
# The tests/compat/ chips are NOT under chips/ on purpose, and this sweep once
# missed them entirely: their suite skip-if-no-wasm'd itself in CI for months
# and the silence read as green. So this script fails when any chip fails to
# compile, and the suites fail in CI when a .wasm is missing (helpers.js).
#
# Usage:  bash scripts/compile-all.sh
# Exits non-zero when a chip fails to compile, when two chips would write the
# same fixture, or when no chip source is found at all.

set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"

mkdir -p "$ROOT/fixtures"

found=0
compiled=0
failed=()
produced_names=()     # fixtures built so far, and the sources of each
produced_sources=()

# compile <fixture name> <source>...
compile() {
  local name="$1"
  shift
  found=$((found+1))
  local i
  for i in "${!produced_names[@]}"; do
    if [ "${produced_names[$i]}" = "$name" ]; then
      echo "  ✗ $name: fixtures/$name.wasm is already built from ${produced_sources[$i]}"
      failed+=("$name")
      return
    fi
  done
  produced_names+=("$name")
  produced_sources+=("$*")
  echo "▸ compiling $name"
  if bash "$HERE/compile-chip.sh" "$@" "$ROOT/fixtures/$name.wasm"; then
    compiled=$((compiled+1))
  else
    echo "  ✗ failed to compile $name"
    failed+=("$name")
  fi
}

shopt -s nullglob

for source in "$ROOT"/chips/cpu/*.{c,cpp} "$ROOT"/chips/bus/*.{c,cpp} \
              "$ROOT"/chips/bundled/*.{c,cpp} "$ROOT"/chips/sensors/*.{c,cpp} \
              "$ROOT"/tests/compat/*.{c,cpp}; do
  base="$(basename "$source")"
  compile "${base%.*}" "$source"
done

for dir in "$ROOT"/tests/compat/*-chip/; do
  sources=("$dir"*.c "$dir"*.cpp)
  if [ ${#sources[@]} -eq 0 ]; then
    echo "  ✗ $(basename "$dir"): a multi-file chip directory with no .c or .cpp source"
    failed+=("$(basename "$dir")")
    found=$((found+1))
    continue
  fi
  compile "$(basename "$dir")" "${sources[@]}"
done

if [ "$found" -eq 0 ]; then
  echo "No chip sources found under chips/ or tests/compat/." >&2
  exit 1
fi

echo
echo "Compiled $compiled / $found chip(s) to fixtures/"

if [ ${#failed[@]} -gt 0 ]; then
  echo "FAILED (${#failed[@]}): ${failed[*]}" >&2
  exit 1
fi
