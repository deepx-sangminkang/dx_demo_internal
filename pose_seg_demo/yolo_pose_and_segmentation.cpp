#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <map>

#include <opencv2/opencv.hpp>
#include <opencv2/core.hpp>

#include "display.h"
#include "yolo.h"
#include "segmentation.h"
#include "image.h"

#include <dxrt/dxrt_api.h>
#include <utils/common_util.hpp>
#include <utils/color_table.hpp>

#define DISPLAY_WINDOW_NAME "Yolo Pose + Segmentation"
#define FRAME_BUFFERS 5

// pre/post parameter table
extern YoloParam yolov5s6_pose_640, yolov5_pose_640_ppu;
YoloParam yoloParams[] = {
    yolov5s6_pose_640, yolov5_pose_640_ppu
};

// pre/post parameter table
SegmentationParam segmentation_config_3classes[] = {
    {0, "background", 0, 0, 0, },
    {1, "foot", 0, 128, 0, },
    {2, "body", 0, 0, 128, },
};

const char* usage =
    "pose estimation with segmentation model demo usage \n"
    "Usage:\n"
    "  pose_seg [OPTION...]\n"
    "  -m0, --pose_modelpath arg     (* required) define yolo pose model path\n"
    "  -m1, --seg_modelpath  arg     (* required) define segmentation model path\n"
    "  -p0, --pose_parameter arg     (* required) define pose estimation parameter \n"
    "                                0: yolov5s6_pose_640, 1: yolov5_pose_640_ppu (optimized) (default: 0)\n"
    "  -i, --image arg               use image file input\n"
    "  -v, --video arg               use video file input\n"
    "  -c, --camera                  use camera input\n"
    "  -l, --loop                    loop video file, if not set, will exit when video ends\n"
    "      --fps_only                will not visualize, only show fps\n"
    "      --target_fps              Adjusts FPS by skipping frames or sleeping if the video is faster or slower than the target FPS\n"
    "  -h, --help                    print usage\n";

void help()
{
    std::cout << usage << std::endl;    
}

struct PoseSegmentationArgs {
    std::vector<cv::Mat> seg_results;
    std::vector<std::vector<BoundingBox>> yolopose_results;
    std::vector<std::vector<int64_t>> yolopose_output_shape;
    std::mutex lk;
    int yolopose_process_count = 0;
    int seg_process_count = 0;
    int frame_idx = 0;
};


int main(int argc, char *argv[])
{
DXRT_TRY_CATCH_BEGIN
    int i = 1;
    std::string imgFile="", videoFile="";
    std::string yolopos_modelpath = "", seg_modelpath = "";
    int yolopose_parameter = 0;
    int segmentation_model_input_width = 0;
    int segmentation_model_input_height = 0;
    bool cameraInput = false;
    bool visualize = false;
    bool loop = false;
    bool fps_only = false;
    int target_fps = 0;
    int frame_skip = -1;

    auto frame_rate_end_time = std::chrono::high_resolution_clock::now();

    auto objectColors = dxdemo::common::color_table;
    int numClasses = 0;
    if(argc==1)
    {
        std::cout << "Error: no arguments." << std::endl;
        help();
        return -1;
    }
    while (i < argc) {
        std::string arg(argv[i++]);
        if(arg == "-m0" || arg == "--pose_modelpath")
                                yolopos_modelpath = argv[i++];
        else if(arg == "-m1" || arg == "--seg_modelpath")
                                seg_modelpath = argv[i++];
        else if(arg == "-p0" || arg == "--pose_parameter")
                                yolopose_parameter = std::stoi(argv[i++]);
        else if(arg == "-i" || arg == "--image")
                                imgFile = argv[i++];
        else if(arg == "-v" || arg == "--video")
                                videoFile = argv[i++];
        else if(arg == "-c" || arg == "--camera")
                                cameraInput = true;
        else if(arg == "-l" || arg == "--loop")
                                loop = true;
        else if(arg == "--fps_only")
                                fps_only = true;
        else if(arg == "--target_fps")
                                target_fps = std::stoi(argv[i++]);
        else if(arg == "-h" || arg == "--help")
                                help(), exit(0);
    }
    
    if (yolopos_modelpath.empty() || seg_modelpath.empty())
    {
        help(), exit(0);
    }
    if (imgFile.empty()&&videoFile.empty()&&!cameraInput)
    {
        help(), exit(0);
    }

    LOG_VALUE(yolopos_modelpath);
    LOG_VALUE(seg_modelpath);
    LOG_VALUE(imgFile);
    LOG_VALUE(videoFile);
    LOG_VALUE(cameraInput);
    
    dxrt::InferenceOption op_od;
    
    dxrt::InferenceOption op_seg;

    dxrt::InferenceEngine ieOD(yolopos_modelpath, op_od);
    dxrt::InferenceEngine ieSEG(seg_modelpath, op_seg);
    if(!(dxdemo::common::minversionforRTandCompiler(&ieOD) || ieOD.IsPPU()) 
        || !dxdemo::common::minversionforRTandCompiler(&ieSEG))
    {
        std::cerr << "[DXDEMO] [ER] The version of the compiled model is not compatible with the version of the runtime. Please compile the model again." << std::endl;
        return -1;
    }

    SegmentationParam *segCfg;
    segmentation_model_input_width = 768;
    segmentation_model_input_height = 384;
    segCfg = segmentation_config_3classes;
    numClasses = 3;
    
    YoloParam odCfg = yoloParams[yolopose_parameter];

    Yolo yolo = Yolo(odCfg);
    if(!yolo.LayerReorder(ieOD.GetOutputs()))
        return -1;
    
    cv::Mat odInput, segInput, frame;
    cv::Mat frames[FRAME_BUFFERS];
    odInput = cv::Mat(odCfg.height, odCfg.width, CV_8UC3);
    segInput = cv::Mat(segmentation_model_input_height, segmentation_model_input_width, CV_8UC3);

    /** -1 : not started, 1 : started */
    int display_start = -1;
    int display_exit = -1;
    bool app_quit = false;
    PoseSegmentationArgs od_seg_args;
    
    std::vector<std::vector<int64_t>> output_shape;
    for(auto &o:ieOD.GetOutputs())
    {
        output_shape.emplace_back(o.shape());
    }
    od_seg_args.seg_results = std::vector<cv::Mat>(FRAME_BUFFERS);
    od_seg_args.yolopose_results = std::vector<std::vector<BoundingBox>>(FRAME_BUFFERS);

    od_seg_args.yolopose_output_shape = output_shape;

    std::function<int(std::vector<std::shared_ptr<dxrt::Tensor>>, void*)> od_postProcCallBack = 
                [&](std::vector<std::shared_ptr<dxrt::Tensor>> outputs, void *arg)
    {
        auto arguments = (PoseSegmentationArgs*)arg;
        {
            std::unique_lock<std::mutex> lk(arguments->lk);
            int index = arguments->yolopose_process_count;
            if(index >= FRAME_BUFFERS) {
                index = index % FRAME_BUFFERS;
            }else if (index < 0) {
                index = 0;
            }

            auto pose_result = yolo.PostProc(outputs);
            arguments->yolopose_results[index] = pose_result;
            arguments->yolopose_process_count = arguments->yolopose_process_count + 1;
            arguments->frame_idx = arguments->frame_idx + 1;
        }
        return 0;
    };

    std::function<int(std::vector<std::shared_ptr<dxrt::Tensor>>, void*)> seg_postProcCallBack = 
                [&](std::vector<std::shared_ptr<dxrt::Tensor>> outputs, void *arg)
    {
        auto arguments = (PoseSegmentationArgs*)arg;
        {
            std::unique_lock<std::mutex> lk(arguments->lk);
            int index = arguments->seg_process_count;
            if(index >= FRAME_BUFFERS) {
                index = index % FRAME_BUFFERS;
            }else if (index < 0) {
                index = 0;
            }
            cv::Mat seg_result = cv::Mat(segmentation_model_input_height, segmentation_model_input_width, CV_8UC3, cv::Scalar(0, 0, 0));
            if(outputs.front()->type() == dxrt::DataType::UINT16)
                Segmentation((uint16_t*)outputs.front()->data(), seg_result.data, seg_result.rows, seg_result.cols, segCfg, numClasses);
            else if(outputs.front()->type() == dxrt::DataType::FLOAT)
                Segmentation((float*)outputs.front()->data(), seg_result.data, seg_result.rows, seg_result.cols, segCfg, numClasses, outputs.front()->shape());
            arguments->seg_results[index] = seg_result;
            arguments->seg_process_count = arguments->seg_process_count + 1;
        }
        return 0;
    };

    std::function<void(int)> display_result_thread = [&](int idx) {
        int od_index = 0, seg_index = 0;
        // Pre-allocate resized segmentation result to avoid repeated memory allocation
        cv::Mat resized_seg;

        while (display_start == -1) {
            std::this_thread::sleep_for(std::chrono::microseconds(10));
        }
        if(fps_only) {
            printf("Waiting for inference to complete...\n");
        }
        if(visualize && !fps_only) {
            cv::namedWindow("Result", cv::WINDOW_NORMAL);
            cv::resizeWindow("Result", 960, 540);
        }
        while (!app_quit) {
            if (display_exit == 1) {
                break;
            }
            {
                std::unique_lock<std::mutex> lk(od_seg_args.lk);
                od_index = od_seg_args.yolopose_process_count - 1;
                if(od_index >= FRAME_BUFFERS) {
                    od_index = od_index % FRAME_BUFFERS;
                }else if (od_index < 0) {
                    od_index = 0;
                }
                seg_index = od_seg_args.seg_process_count - 1;
                if(seg_index >= FRAME_BUFFERS) {
                    seg_index = seg_index % FRAME_BUFFERS;
                }else if (seg_index < 0) {
                    seg_index = 0;
                }
            }
            if (od_seg_args.seg_process_count > 0 && od_seg_args.yolopose_process_count > 0) {
                cv::Mat display = frames[od_index].clone();
                if(display.empty()) {
                    continue;
                }
                // Overlay segmentation results - reuse resized_seg memory
                cv::resize(od_seg_args.seg_results[seg_index], resized_seg, display.size());
                cv::addWeighted(display, 0.6, resized_seg, 0.4, 0, display);

                // Draw object detection results
                DisplayBoundingBox(display, od_seg_args.yolopose_results[od_index], odCfg.height, odCfg.width, objectColors, odCfg.postproc_type, true);
                if(visualize && !fps_only) {
                    cv::imshow("Result", display);
                    if(cv::waitKey(1) == 'q') {
                        display_exit = 1;
                        app_quit = true;
                    }
                }
                else if(!visualize) {
                    if(od_seg_args.seg_process_count == idx)
                    {
                        cv::imwrite("result.jpg", display);
                        std::cout << "Result saved to result.jpg" << std::endl;
                        display_exit = 1;
                        app_quit = true;
                    }
                }
                frame_rate_end_time = std::chrono::high_resolution_clock::now();
            }
        }
        
        display_start = 1;
        cv::destroyAllWindows();
    };

    ieOD.RegisterCallback(od_postProcCallBack);
    ieSEG.RegisterCallback(seg_postProcCallBack);

    if(!imgFile.empty())
    {
        /* Capture */

        frame = cv::imread(imgFile, cv::IMREAD_COLOR);
        int index = 0;
        int loop_count = 1;
        if (loop) {
            loop_count = 100;
            printf("Loop image file Inference %d times\n", loop_count);
        }
        std::vector<std::vector<uint8_t>> odOutputs(FRAME_BUFFERS);
        std::vector<std::vector<uint8_t>> segOutputs(FRAME_BUFFERS);
        for(int i=0;i<FRAME_BUFFERS;i++) {
            odOutputs[i] = std::vector<uint8_t>(ieOD.GetOutputSize());
            segOutputs[i] = std::vector<uint8_t>(ieSEG.GetOutputSize());
        }
        std::thread display_result_thread_obj(display_result_thread, loop_count);

        auto s = std::chrono::high_resolution_clock::now();
        for(int i=0; i<loop_count; i++)
        {
            frames[index] = frame;
            /* PreProcessing */
            PreProc(frame, odInput, true, true, 114);
            PreProc(frame, segInput, false);

            std::ignore = ieSEG.RunAsync(segInput.data, &od_seg_args, (void*)segOutputs[index].data());
            std::ignore = ieOD.RunAsync(odInput.data, &od_seg_args, (void*)odOutputs[index].data());
            index = (index + 1) % FRAME_BUFFERS;
            if(i == 0)
                display_start = 1;
        }

        while(true) {
            if(od_seg_args.seg_process_count == loop_count && od_seg_args.yolopose_process_count == loop_count) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::microseconds(10));
        }

        display_result_thread_obj.join();

        auto e = std::chrono::high_resolution_clock::now();

        std::cout << "[DXDEMO] [INFO] total time : " << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << " us" << std::endl;
        std::cout << "[DXDEMO] [INFO] per frame time : " << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() / loop_count << " us" << std::endl;
        std::cout << "[DXDEMO] [INFO] fps : " << od_seg_args.yolopose_process_count / (std::chrono::duration_cast<std::chrono::milliseconds>(e - s).count() / 1000.0) << std::endl;

        return 0;
    }

    if(!videoFile.empty() || cameraInput)
    {

        cv::VideoCapture cap;
        int camera_frame_width = 0;
        int camera_frame_height = 0;
        int index = 0, frame_count = 0;
        visualize = true;

        std::vector<std::vector<uint8_t>> odOutputs(FRAME_BUFFERS);
        std::vector<std::vector<uint8_t>> segOutputs(FRAME_BUFFERS);
        for(int i=0;i<FRAME_BUFFERS;i++) {
            odOutputs[i] = std::vector<uint8_t>(ieOD.GetOutputSize());
            segOutputs[i] = std::vector<uint8_t>(ieSEG.GetOutputSize());
        }

        std::thread display_result_thread_obj(display_result_thread, 0);

        if(cameraInput)
        {
#if _WIN32
            cap.open(0);
#elif __linux__
            cap.open(0, cv::CAP_V4L2);
#endif
            camera_frame_width = (int)cap.get(cv::CAP_PROP_FRAME_WIDTH);
            camera_frame_height = (int)cap.get(cv::CAP_PROP_FRAME_HEIGHT);
            if(!cap.isOpened())
            {
                std::cout << "Error: camera could not be opened." << std::endl;
                return -1;
            }
        }
        else
        {
            cap.open(videoFile);
            if(!cap.isOpened())
            {
                std::cout << "Error: file " << videoFile << " could not be opened." << std::endl;
                return -1;
            }
        }
        std::cout << "VideoCapture FPS: " << std::dec << (int)cap.get(cv::CAP_PROP_FPS) << std::endl;
        std::cout << "VideoCapture Resolution: " << camera_frame_width << " x " << camera_frame_height << std::endl;

        auto s = std::chrono::high_resolution_clock::now();

        while(true) {
            cv::Mat frame;
            cap >> frame;

            if(frame_skip > 0) {
                cap.set(cv::CAP_PROP_POS_FRAMES, cap.get(cv::CAP_PROP_POS_FRAMES) + frame_skip);
            }
            
            if(frame.empty()) {
                if(loop)
                {
                    cap.set(cv::CAP_PROP_POS_FRAMES, 0);
                    cap >> frame;
                }
                else
                {
                    printf("\nVideo file ended.\n");
                    display_exit = 1;
                    app_quit = true;
                    break;
                }
            }

            frames[index] = frame;

            /* PreProcessing */
            PreProc(frame, odInput, true, true, 114);
            PreProc(frame, segInput, false);

            std::ignore = ieSEG.RunAsync(segInput.data, &od_seg_args, (void*)segOutputs[index].data());
            std::ignore = ieOD.RunAsync(odInput.data, &od_seg_args, (void*)odOutputs[index].data());

            index = (index + 1) % FRAME_BUFFERS;
            frame_count++;

            if(display_start == -1) {
                display_start = 1;
            }

            if(app_quit) {
                break;
            }

            if(!cameraInput && target_fps > 0) {
                auto frame_rate_duration = std::chrono::duration_cast<std::chrono::microseconds>(frame_rate_end_time - s).count() / frame_count;
                if(frame_rate_duration > 0 && frame_rate_duration < 1000000 / target_fps) {
                    std::this_thread::sleep_for(std::chrono::microseconds(1000000 / target_fps - frame_rate_duration));
                }
                else if (frame_rate_duration > 1000000 / target_fps) {
                    frame_skip = (int)(target_fps - (1000000 / frame_rate_duration));
                }
                else {
                    frame_skip = 0;
                }
            }
        }

        while(true) {
            if((od_seg_args.seg_process_count == frame_count) && (od_seg_args.yolopose_process_count == frame_count)) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::microseconds(10));
        }

        display_result_thread_obj.join();

        auto e = std::chrono::high_resolution_clock::now();
        std::cout << "[DXDEMO] [INFO] total time : " << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << " us" << std::endl;
        std::cout << "[DXDEMO] [INFO] per frame time : " << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() / od_seg_args.yolopose_process_count << " us" << std::endl;
        std::cout << "[DXDEMO] [INFO] fps : " << od_seg_args.yolopose_process_count / (std::chrono::duration_cast<std::chrono::milliseconds>(e - s).count() / 1000.0) << std::endl;

        return 0;
    }

DXRT_TRY_CATCH_END

    return 0;
}