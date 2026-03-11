#!/bin/bash
SCRIPT_DIR=$(realpath "$(dirname "$0")")

source "${SCRIPT_DIR}/scripts/color_env.sh"
source "${SCRIPT_DIR}/scripts/common_util.sh"

pushd "$SCRIPT_DIR" > /dev/null

# Run install.sh if binary not yet present
if [ ! -f "./bin/denoiser_demo" ]; then
    print_colored "denoiser_demo not found. Running install.sh..." "INFO"
    bash "${SCRIPT_DIR}/install.sh" || { print_colored "install.sh failed." "ERROR"; exit 1; }
fi

ASSETS="${SCRIPT_DIR}/assets"
if [ ! -f "${ASSETS}/models/DnCNN_25.dxnn" ]; then
    print_colored "DnCNN_25.dxnn not found. Running setup.sh..." "INFO"
    bash "${SCRIPT_DIR}/setup.sh" || { print_colored "setup.sh failed." "ERROR"; exit 1; }
fi

BIN="${SCRIPT_DIR}/bin/denoiser_demo"

print_colored "Press ESC or Q to stop the demo." "INFO"

"$BIN" -m "${ASSETS}/models/DnCNN_25.dxnn" -v "${ASSETS}/videos/dance-group.mov"

popd > /dev/null
