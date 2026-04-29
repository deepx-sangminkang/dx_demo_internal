# DX-DEMO-INTERNAL

DX-DEMO-INTERNAL은 CS, Sales, Biz 팀의 시연을 위해 준비된 내부 데모 모음 저장소입니다.

## 구성

- `denoiser_demo`: 동영상 입력에 대해 노이즈 제거 모델을 적용하는 데모
- `face_recognition_demo`: 얼굴 검출, 정렬, 식별 모델을 조합한 얼굴 인식 데모
- `pose_demo`: 단일 인물 포즈 추정 데모
- `pose_seg_demo`: 포즈 추정과 세그멘테이션을 함께 보여주는 데모
- `yolo_demo`: 여러 YOLO 계열 모델을 선택해 실행할 수 있는 객체/얼굴 검출 데모
- `yolo_multi_demo`: 멀티 채널 입력 기반 YOLO 객체 검출 데모

## 공통 실행 방식

각 데모 디렉터리에는 아래와 같은 공통 스크립트 구성이 들어 있습니다.

- `run_demo.sh`: 데모 실행용 진입점
- `install.sh`: 바이너리가 없을 때 빌드 및 설치 수행
- `setup.sh`: 모델, 영상, 기타 에셋 다운로드 및 준비

대부분의 데모는 아래 명령으로 실행할 수 있습니다.

```bash
cd <demo_directory>
./run_demo.sh
```

`run_demo.sh`는 필요한 바이너리나 에셋이 없으면 자동으로 `install.sh` 또는 `setup.sh`를 먼저 호출하도록 구성되어 있습니다.

## 데모별 문서

각 데모 디렉터리의 `README.md`에 해당 데모의 목적, 실행 방법, 입력 리소스에 대한 한글 설명을 추가했습니다.

## 스크린샷

### denoiser_demo
![denoiser_demo](denoiser_demo/img/denoiser_demo_screenshot.png)

### face_recognition_demo
![face_recognition_demo](face_recognition_demo/img/face_recognition_demo_screenshot.png)

### pose_demo
![pose_demo](pose_demo/img/pose_demo_screenshot.png)

### pose_seg_demo
![pose_seg_demo](pose_seg_demo/img/pose_seg_demo_screenshot.png)

### yolo_demo
![yolo_demo](yolo_demo/img/yolo_demo_yolov7_screenshot.png)

### yolo_multi_demo
![yolo_multi_demo](yolo_multi_demo/img/yolo_multi_demo_with_ppu_screenshot.png)