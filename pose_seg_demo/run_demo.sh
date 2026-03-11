#!/bin/bash
SCRIPT_DIR=$(realpath "$(dirname "$0")")

source "${SCRIPT_DIR}/scripts/color_env.sh"
source "${SCRIPT_DIR}/scripts/common_util.sh"

pushd "$SCRIPT_DIR" > /dev/null

# Run install.sh if binary not yet present
if [ ! -f "./bin/pose_seg_demo" ]; then
    print_colored "pose_seg_demo not found. Running install.sh..." "INFO"
    bash "${SCRIPT_DIR}/install.sh" || { print_colored "install.sh failed." "ERROR"; exit 1; }
fi

ASSETS="${SCRIPT_DIR}/assets"
if [ ! -d "${ASSETS}/models" ] || [ ! -d "${ASSETS}/videos" ]; then
    print_colored "Assets not found. Running setup.sh..." "INFO"
    bash "${SCRIPT_DIR}/setup.sh" || { print_colored "setup.sh failed." "ERROR"; exit 1; }
fi

BIN="${SCRIPT_DIR}/bin/pose_seg_demo"

print_colored "Press ESC or Q to stop the demo." "INFO"

"$BIN" \
    -m0 "${ASSETS}/models/YOLOV5Pose640_1.dxnn" \
    -m1 "${ASSETS}/hyundai_models/HyundaiDDRNet_1.dxnn" \
    -p0 0 \
    -v "${ASSETS}/videos/dance-group.mov"

popd > /dev/null
