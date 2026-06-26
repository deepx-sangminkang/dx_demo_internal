# pose_seg_demo

`pose_seg_demo`는 포즈 추정과 세그멘테이션 결과를 함께 시연하는 복합 데모입니다.

## 개요

- 실행 바이너리: `bin/pose_seg_demo`
- 사용 모델:
  - `assets/models/YOLOV5Pose640_1.dxnn`
  - `assets/hyundai_models/HyundaiDDRNet_1.dxnn`
- 기본 입력 영상: `assets/videos/dance-group.mov`

포즈 추정 모델과 세그멘테이션 모델을 함께 사용해 사람의 자세와 영역 분할 결과를 동시에 확인할 수 있도록 구성되어 있습니다.

## 실행 방법

```bash
cd pose_seg_demo
./run_demo.sh
```

실행 시 전체 화면 모드 여부(기본 `y`)와 카메라 사용 여부(기본 `n`)를 묻습니다. 카메라를 선택하면 디바이스 인덱스와 해상도 프리셋을 입력할 수 있습니다.

## 전체 화면 모드

- `-f`(`--fullscreen`) 옵션으로 결과 창을 전체 화면으로 표시합니다.
- `run_demo.sh`의 전체 화면 프롬프트 기본값은 `y`입니다.

## 카메라로 실시간 데모

```bash
# 기본 디바이스(/dev/video0)
bin/pose_seg_demo -m0 <pose_model> -m1 <seg_model> -p0 0 -c

# 디바이스 인덱스 + 해상도 프리셋 지정
# (예: ROCK5BP는 video0이 HDMI Input으로 고정되어 다른 인덱스 사용)
bin/pose_seg_demo -m0 <pose_model> -m1 <seg_model> -p0 0 -c 2 -cr 2
```

- `-c [index]`: 카메라 디바이스 인덱스(생략 시 0)
- `-cr <0-3>`: 해상도 프리셋 (`0`:기본 `1`:640x480 `2`:1280x720 `3`:1920x1080)

## 실행 스크립트 동작

`run_demo.sh`는 다음을 수행합니다.

1. `bin/pose_seg_demo`가 없으면 `install.sh`를 실행합니다.
2. `assets/models` 또는 `assets/videos`가 없으면 `setup.sh`를 실행합니다.
3. 전체 화면/카메라 사용 여부를 물은 뒤 포즈 모델과 세그멘테이션 모델을 지정해 데모를 시작합니다.

## 종료 방법

- 실행 중 `ESC` 또는 `Q` 키를 누르거나, 창의 닫기(`X`) 버튼을 누르면 종료됩니다.

## 스크린샷

![pose_seg_demo](img/pose_seg_demo_screenshot.png)
