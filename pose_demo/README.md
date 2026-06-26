# pose_demo

`pose_demo`는 사람의 관절 포인트를 추정해 영상 위에 포즈를 시각화하는 데모입니다.

## 개요

- 실행 바이너리: `bin/pose_demo`
- 선택 가능한 모델:
  - `assets/models/YOLOV5Pose640_1.dxnn`
  - `assets/models/YOLOV5Pose_PPU.dxnn`
- 기본 입력 영상: `assets/videos/dance-solo.mov`

실행 시 일반 포즈 추정 모델과 PPU 기반 포즈 추정 모델 중 하나를 선택할 수 있습니다.

## 실행 방법

```bash
cd pose_demo
./run_demo.sh
```

실행 시 모델 선택 후 전체 화면 모드 여부(기본 `y`)와 카메라 사용 여부(기본 `n`)를 묻습니다. 카메라를 선택하면 디바이스 인덱스를 입력할 수 있습니다.

## 전체 화면 모드

- `-f`(`--fullscreen`) 옵션으로 결과 창을 전체 화면으로 표시합니다.
- `run_demo.sh`의 전체 화면 프롬프트 기본값은 `y`입니다.

## 카메라로 실시간 데모

```bash
# 기본 디바이스(/dev/video0). PPU 모델은 -p 1 이 필요합니다.
bin/pose_demo -m assets/models/YOLOV5Pose_PPU.dxnn -p 1 -c

# 디바이스 인덱스 지정 (예: ROCK5BP는 video0이 HDMI Input으로 고정되어 다른 인덱스 사용)
bin/pose_demo -m assets/models/YOLOV5Pose640_1.dxnn -c --camera_path /dev/video2
```

## 실행 스크립트 동작

`run_demo.sh`는 다음 순서로 진행됩니다.

1. `bin/pose_demo`가 없으면 `install.sh`를 실행합니다.
2. `assets/models` 또는 `assets/videos`가 없으면 `setup.sh`를 실행합니다.
3. 실행할 데모 타입을 물어 모델을 선택하고, 전체 화면/카메라 사용 여부를 물어 데모를 실행합니다.

선택 항목은 다음과 같습니다.

- `0`: Pose Estimation (`YOLOV5Pose640_1.dxnn`)
- `1`: Pose Estimation With PPU (`YOLOV5Pose_PPU.dxnn`)

입력이 없으면 기본값 `0`이 선택됩니다.

## 종료 방법

- 실행 중 `ESC` 또는 `Q` 키를 누르거나, 창의 닫기(`X`) 버튼을 누르면 종료됩니다.

## 스크린샷

**0: Pose Estimation**

![pose_demo](img/pose_demo_screenshot.png)

**1: Pose Estimation With PPU**

![pose_demo_with_ppu](img/pose_demo_with_ppu_screenshot.png)
