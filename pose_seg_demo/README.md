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

## 실행 스크립트 동작

`run_demo.sh`는 다음을 수행합니다.

1. `bin/pose_seg_demo`가 없으면 `install.sh`를 실행합니다.
2. `assets/models` 또는 `assets/videos`가 없으면 `setup.sh`를 실행합니다.
3. 포즈 모델과 세그멘테이션 모델을 지정해 데모를 시작합니다.

## 종료 방법

- 실행 중 `ESC` 또는 `Q` 키를 누르면 종료할 수 있습니다.

## 스크린샷

![pose_seg_demo](img/pose_seg_demo_screenshot.png)
