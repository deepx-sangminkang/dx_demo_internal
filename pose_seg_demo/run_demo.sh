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

read -r -p "Do you want full screen mode? (y/n, default:y): " fs_input
FS_OPT="-f"
case "$fs_input" in
    n|N) FS_OPT="";;
esac

read -r -p "Use camera for real-time demo? (y/n, default:n): " cam_input
case "$cam_input" in
    y|Y)
        read -r -p "Camera device index (default:0, e.g. 1 on ROCK5BP): " cam_idx
        cam_idx="${cam_idx:-0}"
        read -r -p "Camera resolution (0:default 1:640x480 2:1280x720 3:1920x1080, default:0): " cam_res
        cam_res="${cam_res:-0}"
        INPUT_OPT="-c ${cam_idx} -cr ${cam_res}"
        ;;
    *)
        INPUT_OPT="-v ${ASSETS}/videos/dance-group.mov"
        ;;
esac

"$BIN" \
    -m0 "${ASSETS}/models/YOLOV5Pose640_1.dxnn" \
    -m1 "${ASSETS}/hyundai_models/HyundaiDDRNet_1.dxnn" \
    -p0 0 \
    $INPUT_OPT \
    $FS_OPT

popd > /dev/null
