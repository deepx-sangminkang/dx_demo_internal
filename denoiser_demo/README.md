# denoiser_demo

`denoiser_demo`는 동영상 입력에 대해 노이즈 제거 모델을 적용해 결과를 화면에 표시하는 데모입니다.

## 개요

- 실행 바이너리: `bin/denoiser_demo`
- 기본 모델: `assets/models/DnCNN_25.dxnn`
- 기본 입력 영상: `assets/videos/dance-group.mov`

이 데모는 `DnCNN_25.dxnn` 모델을 사용해 입력 영상의 프레임을 복원하고, 결과를 실시간으로 확인할 수 있도록 구성되어 있습니다.

## 실행 방법

```bash
cd denoiser_demo
./run_demo.sh
```

## 실행 스크립트 동작

`run_demo.sh`는 다음 순서로 동작합니다.

1. `bin/denoiser_demo`가 없으면 `install.sh`를 실행합니다.
2. `assets/models/DnCNN_25.dxnn`가 없으면 `setup.sh`를 실행합니다.
3. 준비가 끝나면 기본 모델과 기본 영상을 사용해 데모를 시작합니다.

## 종료 방법

- 실행 중 `ESC` 또는 `Q` 키를 누르면 종료할 수 있습니다.

## 스크린샷

![denoiser_demo](img/denoiser_demo_screenshot.png)
