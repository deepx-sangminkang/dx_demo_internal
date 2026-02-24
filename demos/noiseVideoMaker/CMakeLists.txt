add_executable(noiseMaker_demo maker.cpp)

add_dxrt_lib()
add_opencv()

add_target(noiseMaker_demo)