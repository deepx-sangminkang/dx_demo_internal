#!/bin/bash
SCRIPT_DIR=$(realpath "$(dirname "$0")")

source "${SCRIPT_DIR}/scripts/color_env.sh"
source "${SCRIPT_DIR}/scripts/common_util.sh"

pushd "$SCRIPT_DIR" > /dev/null

# Run install.sh if binary not yet present
if [ ! -f "./bin/face_recognition_demo" ]; then
    print_colored "face_recognition_demo not found. Running install.sh..." "INFO"
    bash "${SCRIPT_DIR}/install.sh" || { print_colored "install.sh failed." "ERROR"; exit 1; }
fi

ASSETS="${SCRIPT_DIR}/assets"
HYUNDAI_MODELS="${ASSETS}/hyundai_models"
if [ ! -d "${HYUNDAI_MODELS}" ]; then
    print_colored "Hyundai models not found. Running setup.sh..." "INFO"
    bash "${SCRIPT_DIR}/setup.sh" || { print_colored "setup.sh failed." "ERROR"; exit 1; }
fi

BIN="${SCRIPT_DIR}/bin/face_recognition_demo"

print_colored "Press ESC or Q to stop the demo." "INFO"

"$BIN" \
    -m0 "${HYUNDAI_MODELS}/HyundaiPytorchHalfpixel_1.dxnn" \
    -m1 "${HYUNDAI_MODELS}/HyundaiFaceAlignment.dxnn" \
    -m2 "${HYUNDAI_MODELS}/HyundaiFaceID_1.dxnn" \
    -l "${SCRIPT_DIR}/sample/base_image.png" \
    -r "${SCRIPT_DIR}/sample/face.png" \
    -d

popd > /dev/null
