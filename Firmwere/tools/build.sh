#!/usr/bin/env bash
# Configure and build the unified Chill Vandu Rev 2.0 firmware.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SDK_DIR="${PICO_SDK_PATH:-${ROOT}/.deps/pico-sdk}"
BUILD_DIR="${BUILD_DIR:-${ROOT}/build}"
BUILD_TYPE="${BUILD_TYPE:-Release}"
JOBS="${JOBS:-$( (command -v nproc >/dev/null && nproc) || echo 4 )}"

if [[ ! -d "${SDK_DIR}" ]]; then
    echo "Pico SDK not found at ${SDK_DIR}. Run tools/bootstrap.sh first." >&2
    exit 1
fi

CMAKE_EXTRA=()
if command -v ninja >/dev/null 2>&1; then
    CMAKE_EXTRA+=(-G Ninja -DCMAKE_MAKE_PROGRAM="$(command -v ninja)")
else
    CMAKE_EXTRA+=(-G "Unix Makefiles")
fi

TOOLCHAIN_DIR="${PICO_TOOLCHAIN_PATH:-}"
if [[ -z "${TOOLCHAIN_DIR}" && -x "${ROOT}/.deps/toolchain/bin/arm-none-eabi-g++" ]]; then
    TOOLCHAIN_DIR="${ROOT}/.deps/toolchain"
fi
if [[ -n "${TOOLCHAIN_DIR}" ]]; then
    CMAKE_EXTRA+=(-DPICO_TOOLCHAIN_PATH="${TOOLCHAIN_DIR}")
elif ! command -v arm-none-eabi-g++ >/dev/null 2>&1; then
    echo "No ARM C++ compiler found. Run tools/bootstrap.sh and/or" >&2
    echo "tools/setup_toolchain_fedora.sh, or install arm-none-eabi-g++." >&2
    exit 1
fi

cmake -S "${ROOT}" -B "${BUILD_DIR}" \
    "${CMAKE_EXTRA[@]}" \
    -DPICO_SDK_PATH="${SDK_DIR}" \
    -DPICO_BOARD=chill_vandu_rev2 \
    -DCMAKE_BUILD_TYPE="${BUILD_TYPE}"
cmake --build "${BUILD_DIR}" -j "${JOBS}"

printf '\nFirmware outputs:\n'
ls -lh "${BUILD_DIR}/chill_vandu_firmware.uf2" \
       "${BUILD_DIR}/chill_vandu_firmware.elf" 2>/dev/null || true
