# face_recognition_demo

`face_recognition_demo`는 얼굴 검출, 얼굴 정렬, 얼굴 식별 모델을 함께 사용하는 얼굴 인식 데모입니다.

## 개요

- 실행 바이너리: `bin/face_recognition_demo`
- 사용 모델:
  - `assets/hyundai_models/HyundaiPytorchHalfpixel_1.dxnn`
  - `assets/hyundai_models/HyundaiFaceAlignment.dxnn`
  - `assets/hyundai_models/HyundaiFaceID_1.dxnn`
- 샘플 입력:
  - 기준 이미지: `sample/base_image.png`
  - 비교 이미지: `sample/face.png`

이 데모는 여러 얼굴 관련 모델을 순차적으로 사용해 얼굴 위치를 찾고, 정렬한 뒤, 식별 결과를 보여주는 흐름으로 구성되어 있습니다.

## 실행 방법

```bash
cd face_recognition_demo
./run_demo.sh
```

실행 시 전체 화면 모드 여부(기본 `y`)와 카메라 사용 여부(기본 `n`)를 묻습니다. 카메라를 선택하지 않으면 샘플 이미지 2장 비교 모드로 동작하고, 선택하면 디바이스 인덱스와 해상도 프리셋을 입력한 뒤 실시간 인식 모드로 동작합니다.

## 전체 화면 모드

- `-f`(`--fullscreen`) 옵션으로 결과 창을 전체 화면으로 표시합니다.
- `run_demo.sh`의 전체 화면 프롬프트 기본값은 `y`입니다.

## 카메라 실시간 인식 + 얼굴 등록

```bash
# 기본 디바이스(/dev/video0)
bin/face_recognition_demo -m0 <fd_model> -m1 <lm_model> -m2 <fr_model> -c

# 디바이스 인덱스 + 해상도 프리셋 지정
# (예: ROCK5BP는 video0이 HDMI Input으로 고정되어 다른 인덱스 사용)
bin/face_recognition_demo -m0 <fd_model> -m1 <lm_model> -m2 <fr_model> -c 2 -cr 2
```

- `-c [index]`: 카메라 디바이스 인덱스(생략 시 0)
- `-cr <0-3>`: 해상도 프리셋 (`0`:기본 `1`:640x480 `2`:1280x720 `3`:1920x1080)

카메라 모드는 등록된 얼굴이 없으면 모든 얼굴을 `id ?`로 표시합니다. 실행 중 키로 갤러리를 직접 관리합니다.

- `a`: 화면에서 가장 큰 얼굴을 등록 (`id 0`, `1`, `2`, ... 순서로 부여)
- `d`: 마지막으로 등록한 얼굴 삭제
- 등록 후 같은 사람이 인식되면 해당 `id N`과 유사도가 표시됩니다.

미리 만들어 둔 얼굴 DB를 쓰려면 `-p <디렉터리>`로 등록 이미지를 전달할 수 있습니다.

## 실행 스크립트 동작

`run_demo.sh`는 다음을 자동으로 확인합니다.

1. `bin/face_recognition_demo`가 없으면 `install.sh`를 실행합니다.
2. `assets/hyundai_models` 디렉터리가 없으면 `setup.sh`를 실행합니다.
3. 전체 화면/카메라 사용 여부를 물은 뒤, 카메라면 실시간 인식 모드, 아니면 샘플 이미지 비교 모드로 데모를 실행합니다.

## 종료 방법

- 실행 중 `ESC` 키를 누르거나, 창의 닫기(`X`) 버튼을 누르면 종료됩니다. (이미지 비교 모드에서는 아무 키나 누르면 다음 단계로 진행/종료)

## 스크린샷

![face_recognition_demo](img/face_recognition_demo_screenshot.png)
