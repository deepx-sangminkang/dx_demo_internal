#!/bin/bash
SCRIPT_DIR=$(realpath "$(dirname "$0")")

source "${SCRIPT_DIR}/scripts/color_env.sh"
source "${SCRIPT_DIR}/scripts/common_util.sh"

pushd "$SCRIPT_DIR" > /dev/null

# Run install.sh if binary not yet present
if [ ! -f "./bin/yolo_demo" ]; then
    print_colored "yolo_demo not found. Running install.sh..." "INFO"
    bash "${SCRIPT_DIR}/install.sh" || { print_colored "install.sh failed." "ERROR"; exit 1; }
fi

ASSETS="${SCRIPT_DIR}/assets"
if [ ! -d "${ASSETS}/models" ] || [ ! -d "${ASSETS}/videos" ]; then
    print_colored "Assets not found. Running setup.sh..." "INFO"
    bash "${SCRIPT_DIR}/setup.sh" || { print_colored "setup.sh failed." "ERROR"; exit 1; }
fi

BIN="${SCRIPT_DIR}/bin/yolo_demo"

print_colored "Press ESC or Q to stop the demo." "INFO"

echo "0: Object Detection (YOLOv7)"
echo "1: Object Detection with PPU (YOLOv7-640)"
echo "2: Object Detection (YOLOv8N)"
echo "3: Object Detection (YOLOv9S)"
echo "4: Object Detection With PPU (YOLOv5S-512)"
echo "5: Face Detection (YOLOV5S_Face)"
echo "6: Face Detection With PPU (SCRFD500M-640)"

prompt="Which demo do you want to run? (default:0): "
printf "%s" "$prompt"

for ((i=20; i>0; i--)); do
    read -t 0.1 -n 1 input 2>/dev/null
    if [ $? -eq 0 ]; then
        read -r rest_input
        select="$input$rest_input"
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

case $select in
    0) "$BIN" -m "${ASSETS}/models/YoloV7.dxnn"         -p 4  -v "${ASSETS}/videos/snowboard.mp4"    -l --target_fps 30;;
    1) "$BIN" -m "${ASSETS}/models/YoloV7_PPU.dxnn"     -p 4  -v "${ASSETS}/videos/snowboard.mp4"    -l --target_fps 30;;
    2) "$BIN" -m "${ASSETS}/models/YoloV8N.dxnn"        -p 5  -v "${ASSETS}/videos/boat.mp4"         -l --target_fps 30;;
    3) "$BIN" -m "${ASSETS}/models/YOLOV9S.dxnn"        -p 10 -v "${ASSETS}/videos/carrierbag.mp4"   -l --target_fps 30;;
    4) "$BIN" -m "${ASSETS}/models/YOLOV5S_PPU.dxnn"    -p 11 -v "${ASSETS}/videos/boat.mp4"         -l --target_fps 30;;
    5) "$BIN" -m "${ASSETS}/models/YOLOV5S_Face-1.dxnn" -p 7  -v "${ASSETS}/videos/dance-group.mov"  -l --target_fps 30;;
    6) "$BIN" -m "${ASSETS}/models/SCRFD500M_PPU.dxnn"  -p 12 -v "${ASSETS}/videos/dance-group.mov"  -l --target_fps 30;;
    *) print_colored "Invalid selection: $select" "ERROR"; exit 1;;
esac

popd > /dev/null
