add_executable(denoiser_demo denoiser.cpp)

add_dxrt_lib()
add_opencv()

add_target(denoiser_demo)