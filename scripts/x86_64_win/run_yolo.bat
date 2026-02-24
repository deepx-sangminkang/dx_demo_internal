@echo off
setlocal
pushd ..\..\
set "OPENCV_LIB_PATH=vcpkg_installed\x64-windows\lib\"
set "OPENCV_DLL_PATH=vcpkg_installed\x64-windows\bin\"
set PATH=%OPENCV_LIB_PATH%;%OPENCV_DLL_PATH%;%PATH%

set "DEMO_MODEL_PATH=assets\models\YoloV7.dxnn"
set "DEMO_CONFIG_PARAM=4"
set "DEMO_VIDEO_PATH=assets\videos\dogs.mp4"

start cmd /K "bin\yolo_demo.exe" -m %DEMO_MODEL_PATH% -p %DEMO_CONFIG_PARAM% -v %DEMO_VIDEO_PATH%
popd
endlocal