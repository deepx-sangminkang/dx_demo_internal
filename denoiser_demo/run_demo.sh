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
if [ ! -f "${ASSETS}/models/DnCNN_25.dxnn" ] || [ ! -f "${ASSETS}/models/DnCNN_Color_Blind.dxnn" ]; then
    print_colored "DnCNN models not found. Running setup.sh..." "INFO"
    bash "${SCRIPT_DIR}/setup.sh" || { print_colored "setup.sh failed." "ERROR"; exit 1; }
fi

BIN="${SCRIPT_DIR}/bin/denoiser_demo"

print_colored "Press ESC or Q to stop the demo." "INFO"

read -r -p "Use color mode? (y/n, default:y): " color_input
case "$color_input" in
    n|N) MODEL="DnCNN_25.dxnn";;
    *)   MODEL="DnCNN_Color_Blind.dxnn";;
esac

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
        INPUT_OPT="-c ${cam_idx}"
        ;;
    *)
        INPUT_OPT="-v ${ASSETS}/videos/dance-group.mov"
        ;;
esac

"$BIN" -m "${ASSETS}/models/${MODEL}" $INPUT_OPT $FS_OPT

popd > /dev/null
