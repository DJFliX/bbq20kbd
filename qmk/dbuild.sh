#!/usr/bin/env bash
# Builds the BBQ20KBD QMK firmware using the official QMK CLI Docker image.
#
# Usage (from WSL, anywhere inside this repo):
#     ./qmk/dbuild.sh [make-target ...]
#
# With no arguments it builds the default and via keymaps:
#     handwired/bbq20kbd:default handwired/bbq20kbd:via
#
# What it does:
#  1. keeps a shallow clone of qmk_firmware at ~/qmk_firmware ($QMK_FW_DIR)
#  2. syncs qmk/keyboards/handwired/bbq20kbd from this repo into it
#     (this repo is the canonical source, the clone is just a build area)
#  3. initializes the submodules needed for the RP2040 (ChibiOS) build
#  4. builds inside the ghcr.io/qmk/qmk_cli container, so no toolchain is
#     needed on the host - same approach as ../dbuild.sh uses for the
#     stock Pico SDK firmware
#  5. copies the .uf2/.elf/.map artifacts into ./build/qmk/
#
# Flashing: hold BOOTSEL while plugging the board in (or double-tap the
# space bar) and copy the .uf2 to the "RPI-RP2" drive that appears.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
QMK_FW_DIR="${QMK_FW_DIR:-$HOME/qmk_firmware}"
IMAGE="${IMAGE:-ghcr.io/qmk/qmk_cli}"
SUBMODULES="lib/chibios lib/chibios-contrib lib/lufa lib/printf lib/pico-sdk"
OUT_DIR="${REPO_ROOT}/build/qmk"

if [ "$#" -gt 0 ]; then
    # shellcheck disable=SC2124
    TARGETS=("$@")
else
    TARGETS=(handwired/bbq20kbd:default handwired/bbq20kbd:via)
fi

# 1. Local qmk_firmware checkout
if [ ! -d "${QMK_FW_DIR}/.git" ]; then
    echo ">>> Cloning qmk_firmware (shallow) to ${QMK_FW_DIR}"
    git clone --depth 1 https://github.com/qmk/qmk_firmware.git "${QMK_FW_DIR}"
fi

# 2. Sync this repo's keyboard into it
echo ">>> Syncing keyboards/handwired/bbq20kbd -> ${QMK_FW_DIR}"
rsync -a --delete \
    "${REPO_ROOT}/qmk/keyboards/handwired/bbq20kbd/" \
    "${QMK_FW_DIR}/keyboards/handwired/bbq20kbd/"

# 3. Submodules for the ChibiOS/RP2040 build
#    (always run: a fresh clone leaves empty dirs at the submodule paths,
#    and the update is a no-op when they are already checked out)
echo ">>> Ensuring submodules: ${SUBMODULES}"
git -C "${QMK_FW_DIR}" submodule update --init --recursive ${SUBMODULES}

# 4. Build inside the container
TTY=()
if [ -t 0 ] && [ -t 1 ]; then
    TTY=(-t)
fi
echo ">>> Building: ${TARGETS[*]}"
docker run --rm -i "${TTY[@]}" \
    --user "$(id -u):$(id -g)" \
    -v "${QMK_FW_DIR}":/qmk_firmware:z \
    -w /qmk_firmware \
    -e SKIP_GIT=1 \
    -e SKIP_VERSION=1 \
    -e MAKEFLAGS=-j2 \
    "${IMAGE}" \
    make "${TARGETS[@]}"

# 5. Collect artifacts
mkdir -p "${OUT_DIR}"
cp -v "${QMK_FW_DIR}"/.build/handwired_bbq20kbd_*.uf2 "${OUT_DIR}/" 2>/dev/null || true
cp -v "${QMK_FW_DIR}"/.build/handwired_bbq20kbd_*.elf "${OUT_DIR}/" 2>/dev/null || true
echo ">>> Done. Artifacts in ${OUT_DIR}:"
ls -l "${OUT_DIR}"
