# ImageNet Classification Demo

## 개요

이 데모는 Jetson Orin의 GPU와 DeepX-M1을 비교하는 애플리케이션입니다.

ResNet50 모델을 사용하여 ILSVRC2012 데이터셋을 비동기적으로 추론하고 눈으로 비교할 수 있도록 GUI를 구성하였습니다.

> **Note**: 두 가지 데모 셋업을 따로 구성하는 것이 효율적입니다.

---

## DeepX-M1 설정

### 1. OpenCV 소스 빌드
OpenCV를 소스에서 빌드합니다.

### 2. DX-RT 설치
DeepX Runtime을 설치합니다.

### 3. 데모 데이터셋 준비
다음 링크에서 데이터셋을 다운로드하여 `/mnt/share/deepx`에 복사합니다:
- [newImagenet.tar.gz](https://dxnn-sdk.s3.ap-northeast-2.amazonaws.com/res/assets/imagenet_demo/for_deepxM1/newImagenet.tar.gz)

### 4. 모델 준비
[DeepX Model Zoo](https://developer.deepx.ai/article/modelzoo)에서 ResNet50 컴파일된 모델을 다운로드하여 `/mnt/share/deepx`에 복사합니다.

### 5. 예제 빌드
```bash
cmake .
make all
```

### 6. 실행
```bash
./imagenet_classification_demo \
  -m /mnt/share/deepx/ResNet50.dxnn \
  -i /mnt/share/deepx/imagenet_224 \
  -l /mnt/share/deepx/imagenet_val.json \
  -g /mnt/share/deepx/grid_8x5
```

---

## TensorRT 설정 

### 1. Jetson Board TensorRT 셋업
다음 환경을 구성합니다:
- JetPack 5.1.x
- TensorRT 8.5.2
- cuDNN 8.6.0

### 2. OpenCV 소스 빌드
CUDA 및 TensorRT 지원을 포함하여 빌드합니다.

### 3. 데모 데이터셋 준비
다음 링크에서 데이터셋을 다운로드하여 `/mnt/share/deepx`에 복사합니다:
- [deepx.zip](https://dxnn-sdk.s3.ap-northeast-2.amazonaws.com/res/assets/imagenet_demo/for_tensorRT/deepx.zip)

### 4. 예제 빌드
```bash
cmake .
make all
```

### 5. 실행
```bash
./board \
  -m /mnt/share/deepx/ResNet50.onnx \
  -i /mnt/share/deepx/imagenet_val \
  -l /mnt/share/deepx/imagenet_val.json \
  -g /mnt/share/deepx/grid_8x5
```