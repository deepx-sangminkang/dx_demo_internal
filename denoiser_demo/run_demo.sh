#!/bin/bash
SCRIPT_DIR=$(realpath "$(dirname "$0")")

source "${SCRIPT_DIR}/scripts/color_env.sh"
source "${SCRIPT_DIR}/scripts/common_util.sh"

pushd "$SCRIPT_DIR" > /dev/null

# Build if binary not yet present
if [ ! -f "./bin/denoiser_demo" ]; then
    print_colored "denoiser_demo not built. Building first..." "INFO"
    bash "${SCRIPT_DIR}/build.sh"
fi

ASSETS="${SCRIPT_DIR}/assets"
if [ ! -f "${ASSETS}/models/DnCNN3.dxnn" ]; then
    print_colored "DnCNN3.dxnn not found at ${ASSETS}/models." "ERROR"
    exit 1
fi

BIN="${SCRIPT_DIR}/bin/denoiser_demo"

print_colored "Press ESC or Q to stop the demo." "INFO"

"$BIN" -m "${ASSETS}/models/DnCNN3.dxnn" -v "${ASSETS}/videos/dance-group.mov"

popd > /dev/null
