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

## 실행 스크립트 동작

`run_demo.sh`는 다음 순서로 진행됩니다.

1. `bin/pose_demo`가 없으면 `install.sh`를 실행합니다.
2. `assets/models` 또는 `assets/videos`가 없으면 `setup.sh`를 실행합니다.
3. 사용자에게 실행할 데모 타입을 물어보고 모델을 선택합니다.

선택 항목은 다음과 같습니다.

- `0`: Pose Estimation (`YOLOV5Pose640_1.dxnn`)
- `1`: Pose Estimation With PPU (`YOLOV5Pose_PPU.dxnn`)

입력이 없으면 기본값 `0`이 선택됩니다.

## 종료 방법

- 실행 중 `ESC` 또는 `Q` 키를 누르면 종료할 수 있습니다.

## 스크린샷

**0: Pose Estimation**

![pose_demo](img/pose_demo_screenshot.png)

**1: Pose Estimation With PPU**

![pose_demo_with_ppu](img/pose_demo_with_ppu_screenshot.png)
