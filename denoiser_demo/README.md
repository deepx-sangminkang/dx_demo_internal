# denoiser_demo

`denoiser_demo`는 동영상 입력에 대해 노이즈 제거 모델을 적용해 결과를 화면에 표시하는 데모입니다.

## 개요

- 실행 바이너리: `bin/denoiser_demo`
- 기본 모델: `assets/models/DnCNN_25.dxnn`
- 기본 입력 영상: `assets/videos/dance-group.mov`

이 데모는 `DnCNN_25.dxnn` 모델을 사용해 입력 영상의 프레임을 복원하고, 결과를 실시간으로 확인할 수 있도록 구성되어 있습니다.

## 결과 화면 구성

결과 창은 처리 단계를 3분할로 나란히 표시하여 처음 보는 사람도 동작을 바로 이해할 수 있습니다.

1. **Original** — 원본 입력 프레임
2. **Noise Added** — 가우시안 노이즈를 추가한 프레임
3. **Denoised** — 노이즈 제거 모델의 복원 결과

각 패널 상단에 라벨이 표시됩니다. 실행 중 `1`~`9` 키로 노이즈 세기(std)를 조절할 수 있습니다.

## 실행 방법

```bash
cd denoiser_demo
./run_demo.sh
```

실행 시 컬러 모드 여부(기본 `y`), 전체 화면 모드 여부(기본 `y`), 카메라 사용 여부(기본 `n`)를 묻습니다. 카메라 사용을 선택하면 디바이스 인덱스를 입력할 수 있습니다. 전체 화면은 `-f`(`--fullscreen`) 옵션으로도 켤 수 있습니다.

### 카메라로 실시간 데모

```bash
# 기본 디바이스(/dev/video0)
bin/denoiser_demo -m assets/models/DnCNN_25.dxnn -c

# 디바이스 인덱스 지정 (예: ROCK5BP는 video0이 HDMI Input으로 고정되어 다른 인덱스 사용)
bin/denoiser_demo -m assets/models/DnCNN_25.dxnn -c 2
```

카메라가 800x600 해상도를 지원하지 않으면 자동으로 카메라 기본 해상도로 대체합니다.

## 실행 스크립트 동작

`run_demo.sh`는 다음 순서로 동작합니다.

1. `bin/denoiser_demo`가 없으면 `install.sh`를 실행합니다.
2. `assets/models/DnCNN_25.dxnn`가 없으면 `setup.sh`를 실행합니다.
3. 준비가 끝나면 기본 모델과 기본 영상을 사용해 데모를 시작합니다.

## 종료 방법

- 실행 중 `ESC` 또는 `Q` 키를 누르거나, 창의 닫기(`X`) 버튼을 누르면 종료됩니다.

## 스크린샷

![denoiser_demo](img/denoiser_demo_screenshot.png)
