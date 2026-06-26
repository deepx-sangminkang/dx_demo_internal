#!/bin/bash
SCRIPT_DIR=$(realpath "$(dirname "$0")")

source "${SCRIPT_DIR}/scripts/color_env.sh"
source "${SCRIPT_DIR}/scripts/common_util.sh"

pushd "$SCRIPT_DIR" > /dev/null

# Run install.sh if binary not yet present
if [ ! -f "./bin/pose_demo" ]; then
    print_colored "pose_demo not found. Running install.sh..." "INFO"
    bash "${SCRIPT_DIR}/install.sh" || { print_colored "install.sh failed." "ERROR"; exit 1; }
fi

ASSETS="${SCRIPT_DIR}/assets"
if [ ! -d "${ASSETS}/models" ] || [ ! -d "${ASSETS}/videos" ]; then
    print_colored "Assets not found. Running setup.sh..." "INFO"
    bash "${SCRIPT_DIR}/setup.sh" || { print_colored "setup.sh failed." "ERROR"; exit 1; }
fi

BIN="${SCRIPT_DIR}/bin/pose_demo"

print_colored "Press ESC or Q to stop the demo." "INFO"

echo "0: Pose Estimation (YOLOv5Pose-640)"
echo "1: Pose Estimation With PPU (YOLOv5Pose-PPU)"

prompt="Which demo do you want to run? (default:0): "
printf "%s" "$prompt"

for ((i=20; i>0; i--)); do
    if read -t 0.1 -n 1 input 2>/dev/null; then
        # Enter alone -> empty input -> use default (no second prompt)
        if [ -n "$input" ]; then
            read -r rest_input
            select="$input$rest_input"
        fi
        break
    fi
    printf "\r%s(%ds) \033[K" "$prompt" "$i"
    sleep 0.9
done

if [ -z "$select" ]; then
    printf "\r%s(timeout) \033[K\n" "$prompt"
    select=0
    echo "Using default: 0"
fi

read -r -p "Do you want full screen mode? (y/n, default:y): " fs_input
FS_OPT="-f"
case "$fs_input" in
    n|N) FS_OPT="";;
esac

read -r -p "Use camera for real-time demo? (y/n, default:n): " cam_input
CAM_OPT=""
case "$cam_input" in
    y|Y)
        read -r -p "Camera device index (default:0, e.g. 1 on ROCK5BP): " cam_idx
        cam_idx="${cam_idx:-0}"
        CAM_OPT="-c --camera_path /dev/video${cam_idx}"
        ;;
esac

case $select in
    0) MODEL="YOLOV5Pose640_1.dxnn"; PARAM=0;;
    1) MODEL="YOLOV5Pose_PPU.dxnn";  PARAM=1;;
    *) print_colored "Invalid selection: $select" "ERROR"; exit 1;;
esac

if [ -n "$CAM_OPT" ]; then
    "$BIN" -m "${ASSETS}/models/${MODEL}" -p "$PARAM" $CAM_OPT $FS_OPT
else
    "$BIN" -m "${ASSETS}/models/${MODEL}" -p "$PARAM" -v "${ASSETS}/videos/dance-solo.mov" -l --target_fps 30 $FS_OPT
fi

popd > /dev/null
