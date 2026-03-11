#!/bin/bash
SCRIPT_DIR=$(realpath "$(dirname "$0")")

source "${SCRIPT_DIR}/scripts/color_env.sh"
source "${SCRIPT_DIR}/scripts/common_util.sh"

pushd "$SCRIPT_DIR" > /dev/null

# Build if binary not yet present
if [ ! -f "./bin/pose_seg_demo" ]; then
    print_colored "pose_seg_demo not built. Building first..." "INFO"
    bash "${SCRIPT_DIR}/build.sh"
fi

ASSETS="${SCRIPT_DIR}/assets"
if [ ! -d "${ASSETS}/models" ] || [ ! -d "${ASSETS}/videos" ]; then
    print_colored "Assets not found at ${ASSETS}. Run ./setup.sh first." "ERROR"
    exit 1
fi

BIN="${SCRIPT_DIR}/bin/pose_seg_demo"

"$BIN" \
    -m0 "${ASSETS}/models/YOLOV5Pose640_1.dxnn" \
    -m1 "${ASSETS}/hyundai_models/HyundaiDDRNet_1.dxnn" \
    -p0 0 \
    -v "${ASSETS}/videos/dance-group.mov"

popd > /dev/null
