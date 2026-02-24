add_demo_utils()
add_dxrt_lib()
add_opencv()

add_executable(od_denoiser_demo
    ${DEMO_UTILS_SRC}
    od_dncnn_2models.cpp
)

add_target(od_denoiser_demo)