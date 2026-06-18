# yolo_multi_demo

`yolo_multi_demo`는 여러 입력 채널을 동시에 처리하는 멀티 채널 YOLO 객체 검출 데모입니다.

## 개요

- 실행 바이너리: `bin/yolo_multi_demo`
- 설정 파일 기반 실행
- 멀티 채널 객체 검출 시나리오 지원

실행 시 아래 설정 중 하나를 선택할 수 있습니다.

- `0`: `config/yolo_multi_demo.json`
- `1`: `config/ppu_yolo_multi_demo.json`
- `2`: `config/ppu_yolo_multi_100channel_demo.json`

## 실행 방법

```bash
cd yolo_multi_demo
./run_demo.sh
```

## 실행 스크립트 동작

`run_demo.sh`는 다음을 자동으로 처리합니다.

1. `bin/yolo_multi_demo`가 없으면 `install.sh`를 실행합니다.
2. `assets/models` 또는 `assets/videos`가 없으면 `setup.sh`를 실행합니다.
3. 메뉴에서 선택한 설정 파일을 `-c` 옵션으로 전달해 데모를 시작합니다.

입력이 없으면 기본값 `0`이 선택됩니다.

## 종료 방법

- 실행 중 `ESC` 또는 `Q` 키를 누르면 종료할 수 있습니다.

## 카메라 메인 창 합치기 (Camera Expand Layout)

`video_sources`에 카메라 입력(`"camera"`, `"camera_image"`, `"camera_video"` 중 하나)이 포함된 경우, 첫 번째 카메라 채널을 자동으로 **그리드 중앙에 확장 배치**하여 메인 창처럼 강조합니다. 나머지 채널은 주변 셀에 그대로 배치됩니다.

- 확장 영역 크기는 전체 그리드 면적의 약 20% 이내로 자동 계산되며, 다른 입력이 들어갈 셀이 부족하면 점진적으로 축소됩니다 (`scale ≤ floor(sqrt(0.20 × cols × rows))`).
- 카메라 입력이 들어간 모든 셀에는 시각적 구분을 위해 **노란 테두리**가 그려집니다.
- `display_config.expand_mode`(특수 채널 수 33/41/61/73용)가 활성화된 경우엔 동작하지 않습니다.

## display_config 추가 옵션

| 키 | 타입 | 기본값 | 설명 |
|----|------|--------|------|
| `sidebar_font_scale` | float | 1.0 | 사이드바 폰트 배율 |
| `fps_value_font_scale` | float | 0.5 | 상단 HUD FPS 값 폰트 배율 |

예시 (`video_sources` 일부):

```json
"video_sources": [
    [ "0", "camera" ],
    [ "./assets/videos/cctv-city-road.mov", "offline", 60 ],
    [ "./assets/videos/dance-group.mov",    "offline", 60 ]
]
```

## 스크린샷

**0: Multi Channel Object Detection**

![yolo_multi_demo](img/yolo_multi_demo_screenshot.png)

**1: Multi Channel Object Detection With PPU**

![yolo_multi_demo_with_ppu](img/yolo_multi_demo_with_ppu_screenshot.png)

**2: Multi Channel 100ch Object Detection With PPU**

![yolo_multi_demo_100channel_with_ppu](img/yolo_multi_demo_100channel_with_ppu_screenshot.png)
