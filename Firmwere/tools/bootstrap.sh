#!/usr/bin/env bash
# Fetch the Pico SDK and TinyUSB into the project-local .deps directory.
# Nothing is installed globally; remove Firmwere/.deps to reclaim the space.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SDK_DIR="${ROOT}/.deps/pico-sdk"
SDK_TAG="${PICO_SDK_TAG:-2.3.1}"

if [[ ! -d "${SDK_DIR}/.git" ]]; then
    mkdir -p "${ROOT}/.deps"
    git clone --depth 1 --branch "${SDK_TAG}" \
        https://github.com/raspberrypi/pico-sdk.git "${SDK_DIR}"
fi

if [[ ! -f "${SDK_DIR}/lib/tinyusb/src/tusb.h" ]]; then
    git -C "${SDK_DIR}" submodule update --init --depth 1 lib/tinyusb
fi

printf 'Pico SDK ready at %s\n' "${SDK_DIR}"
printf 'TinyUSB ready at %s\n' "${SDK_DIR}/lib/tinyusb"

if ! command -v arm-none-eabi-g++ >/dev/null 2>&1 && \
   [[ ! -x "${ROOT}/.deps/toolchain/bin/arm-none-eabi-g++" ]]; then
    cat >&2 <<'EOF'

No ARM C++ cross compiler found.
  - Install the arm-none-eabi C++ toolchain from your distribution, or
  - on Fedora, run tools/setup_toolchain_fedora.sh to keep a matching
    C++ frontend/headers inside Firmwere/.deps/toolchain.
The firmware itself is C, but the Pico SDK CMake toolchain requires g++.
EOF
fi
