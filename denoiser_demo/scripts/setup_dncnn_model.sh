#!/bin/bash
SCRIPT_DIR=$(realpath "$(dirname "$0")")

source "${SCRIPT_DIR}/color_env.sh"
source "${SCRIPT_DIR}/common_util.sh"

MODEL_BASE_URL="https://sdk.deepx.ai/modelzoo/dxnn/2_3_0"
MODELS=("DnCNN_25.dxnn" "DnCNN_Color_Blind.dxnn")
OUTPUT_DIR="${SCRIPT_DIR}/../assets/models"
FORCE=0

for i in "$@"; do
    case "$1" in
        --output=*)
            OUTPUT_DIR="${1#*=}"
            ;;
        --force)
            FORCE=1
            ;;
        --symlink_target_path=*)
            ;;
        --help)
            echo "Usage: $(basename "$0") [--output=<dir>] [--force]"
            exit 0
            ;;
        *)
            ;;
    esac
    shift
done

mkdir -p "$OUTPUT_DIR" || { print_colored "Failed to create directory '$OUTPUT_DIR'." "ERROR"; exit 1; }

for FILENAME in "${MODELS[@]}"; do
    MODEL_URL="${MODEL_BASE_URL}/${FILENAME}"
    OUTPUT_FILE="${OUTPUT_DIR}/${FILENAME}"

    if [ -f "$OUTPUT_FILE" ] && [ "$FORCE" -eq 0 ]; then
        print_colored "$FILENAME already exists at $OUTPUT_FILE. Skipping download." "INFO"
        continue
    fi

    print_colored "Downloading $FILENAME from $MODEL_URL ..." "INFO"
    curl -L -o "$OUTPUT_FILE" "$MODEL_URL" || { rm -f "$OUTPUT_FILE"; print_colored "Download failed." "ERROR"; exit 1; }
    print_colored "[OK] $FILENAME downloaded to $OUTPUT_DIR" "INFO"
done

exit 0
