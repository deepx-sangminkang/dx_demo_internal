# yolo_demo

`yolo_demo`는 여러 YOLO 계열 모델과 얼굴 검출 모델을 선택해 실행할 수 있는 통합 데모입니다.

## 개요

- 실행 바이너리: `bin/yolo_demo`
- 모델 및 영상 조합을 메뉴에서 선택 가능
- 객체 검출과 얼굴 검출 시나리오를 모두 포함

지원되는 실행 항목은 다음과 같습니다.

- `0`: Object Detection (`YoloV7.dxnn`)
- `1`: Object Detection with PPU (`YoloV7_PPU.dxnn`)
- `2`: Object Detection (`YoloV8N.dxnn`)
- `3`: Object Detection (`YOLOV9S.dxnn`)
- `4`: Object Detection With PPU (`YOLOV5S_PPU.dxnn`)
- `5`: Face Detection (`YOLOV5S_Face-1.dxnn`)
- `6`: Face Detection With PPU (`SCRFD500M_PPU.dxnn`)

## 실행 방법

```bash
cd yolo_demo
./run_demo.sh
```

## 실행 스크립트 동작

`run_demo.sh`는 다음 순서로 동작합니다.

1. `bin/yolo_demo`가 없으면 `install.sh`를 실행합니다.
2. `assets/models` 또는 `assets/videos`가 없으면 `setup.sh`를 실행합니다.
3. 메뉴를 표시하고 사용자가 선택한 모델/영상 조합으로 데모를 실행합니다.

입력이 없으면 기본값 `0`이 선택됩니다.

## 종료 방법

- 실행 중 `ESC` 또는 `Q` 키를 누르면 종료할 수 있습니다.
