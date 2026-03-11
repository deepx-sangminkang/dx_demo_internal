#!/bin/bash
SCRIPT_DIR=$(realpath "$(dirname "$0")")

source "${SCRIPT_DIR}/scripts/color_env.sh"
source "${SCRIPT_DIR}/scripts/common_util.sh"

pushd "$SCRIPT_DIR" > /dev/null

# Build if binary not yet present
if [ ! -f "./bin/face_recognition_demo" ]; then
    print_colored "face_recognition_demo not built. Building first..." "INFO"
    bash "${SCRIPT_DIR}/build.sh"
fi

ASSETS="${SCRIPT_DIR}/assets"
HYUNDAI_MODELS="${ASSETS}/hyundai_models"
if [ ! -d "${HYUNDAI_MODELS}" ]; then
    print_colored "Hyundai models not found at ${HYUNDAI_MODELS}. Run ./setup_hyundai_models.sh first." "ERROR"
    exit 1
fi

BIN="${SCRIPT_DIR}/bin/face_recognition_demo"

"$BIN" \
    -m0 "${HYUNDAI_MODELS}/HyundaiPytorchHalfpixel_1.dxnn" \
    -m1 "${HYUNDAI_MODELS}/HyundaiFaceAlignment.dxnn" \
    -m2 "${HYUNDAI_MODELS}/HyundaiFaceID_1.dxnn" \
    -l "${SCRIPT_DIR}/sample/base_image.png" \
    -r "${SCRIPT_DIR}/sample/face.png" \
    -d

popd > /dev/null
