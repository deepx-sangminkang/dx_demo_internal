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
        "$BIN" \
            -m0 "${HYUNDAI_MODELS}/HyundaiPytorchHalfpixel_1.dxnn" \
            -m1 "${HYUNDAI_MODELS}/HyundaiFaceAlignment.dxnn" \
            -m2 "${HYUNDAI_MODELS}/HyundaiFaceID_1.dxnn" \
            -c "${cam_idx}" \
            -cr "${cam_res}" \
            $FS_OPT
        ;;
    *)
        "$BIN" \
            -m0 "${HYUNDAI_MODELS}/HyundaiPytorchHalfpixel_1.dxnn" \
            -m1 "${HYUNDAI_MODELS}/HyundaiFaceAlignment.dxnn" \
            -m2 "${HYUNDAI_MODELS}/HyundaiFaceID_1.dxnn" \
            -l "${SCRIPT_DIR}/sample/base_image.png" \
            -r "${SCRIPT_DIR}/sample/face.png" \
            -d \
            $FS_OPT
        ;;
esac

popd > /dev/null
