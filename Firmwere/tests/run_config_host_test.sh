#!/usr/bin/env bash
# Build and run the host-side config/FatFs tests using the host C compiler.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="${BUILD_DIR:-${ROOT}/build-host-tests}"
mkdir -p "${BUILD}"

CC="${CC:-gcc}"
CFLAGS=(-std=c11 -Wall -Wextra -O2 -g)
INCLUDES=(-I"${ROOT}" -I"${ROOT}/third_party/fatfs" -I"${ROOT}/storage" -I"${ROOT}/config")

"${CC}" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "${ROOT}/tests/config_host_test.c" \
    "${ROOT}/config/config.c" \
    "${ROOT}/third_party/fatfs/ff.c" \
    "${ROOT}/third_party/fatfs/ffunicode.c" \
    -o "${BUILD}/config_host_test"

"${BUILD}/config_host_test"
