# DXRT App : Pose Estimation
add_demo_utils()
add_dxrt_lib()
add_opencv()

add_executable(pose_demo 
    ${DEMO_UTILS_SRC}
    yolo_pose.cpp
)

add_executable(pose_seg_demo
    ${DEMO_UTILS_SRC}
    yolo_pose_and_segmentation.cpp
)

add_target(pose_demo)
add_target(pose_seg_demo)