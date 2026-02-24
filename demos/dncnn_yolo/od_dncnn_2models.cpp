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
#include "image.h"

#include <dxrt/dxrt_api.h>
#include <utils/common_util.hpp>
#include <utils/color_table.hpp>

#define DISPLAY_WINDOW_NAME "Yolo Pose + Segmentation"
#define FRAME_BUFFERS 5

// pre/post parameter table
extern YoloParam yolov5s_320, yolov5s_512, yolov5s_640, yolox_s_512, yolov7_640, yolov7_512;
std::vector<YoloParam> yoloParams = {
    yolov5s_320,
    yolov5s_512,
    yolov5s_640,
    yolox_s_512,
    yolov7_640,
    yolov7_512,
};

struct OdDenoiserArgs {
    cv::Mat denoised_result;
    std::vector<BoundingBox> od_result;
    std::vector<std::vector<int64_t>> od_output_shape;
    std::mutex lk;
    int od_process_count = 0;
    int denoiser_process_count = 0;
    int frame_idx = 0;
};

int main(int argc, char *argv[])
{
DXRT_TRY_CATCH_BEGIN
    std::string modelPath="", dncnnPath="", videoFile="";  
    bool cameraInput = false;
    bool visualize = true;
    int model_input_h = 0, model_input_w = 0, od_parameter = 0;
    std::vector<unsigned long> inputPtr;
    auto objectColors = dxdemo::common::color_table;

    std::string app_name = "yolo + denoiser_demo";
    cxxopts::Options options(app_name, app_name + " application usage ");
    options.add_options()
        ("m, model_path", "(* required) yolo object detection model file (.dxnn, required)", cxxopts::value<std::string>(modelPath))
        ("d, dncnn_path", "(* required) denoiser cnn model file (.dxnn, required)", cxxopts::value<std::string>(dncnnPath))
        ("p, param", "(* required) yolo object detection post processing param index (required) (0: yolov5s_320, 1: yolov5s_512, 2: yolov5s_640, 3: yolox_s_512, 4: yolov7_640, 5: yolov7_512)", cxxopts::value<int>(od_parameter)->default_value("0"))
        ("v, video_path", "input video file path", cxxopts::value<std::string>(videoFile))
        ("c, camera_mode", "camera input mode ", cxxopts::value<bool>(cameraInput)->default_value("false"))
        ("h, help", "print usage")
    ;
    auto cmd = options.parse(argc, argv);
    if(cmd.count("help") || modelPath.empty() || dncnnPath.empty())
    {
        std::cout << options.help() << std::endl;
        exit(0);
    }
    LOG_VALUE(modelPath);
    LOG_VALUE(dncnnPath);
    LOG_VALUE(videoFile);
    LOG_VALUE(cameraInput);
    
    dxrt::InferenceOption op_od;
    op_od.devices.push_back(0); 
    op_od.boundOption = 1;
    op_od.useORT = false;
    
    dxrt::InferenceOption op_dncnn;
    op_dncnn.devices.push_back(0); 
    op_dncnn.boundOption = 5;
    op_dncnn.useORT = false;

    dxrt::InferenceEngine dncnnEngine(dncnnPath, op_dncnn);
    dxrt::InferenceEngine yoloEngine(modelPath, op_od);
    
    if(!dxdemo::common::minversionforRTandCompiler(&dncnnEngine) 
        || !(dxdemo::common::minversionforRTandCompiler(&yoloEngine) || yoloEngine.IsPPU()))
    {
        std::cerr << "[DXDEMO] [ER] The version of the compiled model is not compatible with the version of the runtime. Please compile the model again." << std::endl;
        return -1;
    }

    auto input_shape = dncnnEngine.inputs().front().shape();
    model_input_h = input_shape[1];
    model_input_w = input_shape[2];
    auto pitch = dncnnEngine.outputs().front().shape().back();
    
    auto odCfg = yoloParams[od_parameter];
    Yolo yolo = Yolo(odCfg);
    if(!yolo.LayerReorder(yoloEngine.outputs()))
        return -1;
    
    cv::Mat odInput, dncnnInput, frame;
    cv::Mat frames[FRAME_BUFFERS];
    odInput = cv::Mat(odCfg.height, odCfg.width, CV_8UC3);
    dncnnInput = cv::Mat(model_input_h, model_input_w, CV_8UC3);
    
    /** -1 : not started, 1 : started */
    int display_start = -1;
    int display_exit = -1;
    bool app_quit = false;
    OdDenoiserArgs od_denoiser_args;
    
    std::vector<std::vector<int64_t>> output_shape;
    for(auto &o:yoloEngine.outputs())
    {
        output_shape.emplace_back(o.shape());
    }

    od_denoiser_args.od_output_shape = output_shape;

    std::function<int(std::vector<std::shared_ptr<dxrt::Tensor>>, void*)> od_postProcCallBack = 
                [&](std::vector<std::shared_ptr<dxrt::Tensor>> outputs, void *arg)
    {
        auto arguments = (OdDenoiserArgs*)arg;
        {
            std::unique_lock<std::mutex> lk(arguments->lk);
            auto od_result = yolo.PostProc(outputs);
            arguments->od_result = od_result;
            arguments->od_process_count = arguments->od_process_count + 1;
            arguments->frame_idx = arguments->frame_idx + 1;
        }
        return 0;
    };

    std::function<int(std::vector<std::shared_ptr<dxrt::Tensor>>, void*)> dncnn_postProcCallBack = 
                [&](std::vector<std::shared_ptr<dxrt::Tensor>> outputs, void *arg)
    {
        auto arguments = (OdDenoiserArgs*)arg;
        {
            std::unique_lock<std::mutex> lk(arguments->lk);
            cv::Mat denoised_result = cv::Mat(model_input_h, model_input_w, CV_8UC3, cv::Scalar(0, 0, 0));
            float *data = (float *)outputs.front()->data();
            for (int y = 0; y < model_input_h; y++)
            {
                for (int x = 0; x < model_input_w; x++)
                {
                    for (int c = 0; c < 3; c++)
                    {
                        float value = data[(y * model_input_w + x) * pitch + c] * 255.f;
                        if (value < 0.f)
                            value = 0.f;
                        else if (value > 255.f)
                            value = 255.f;
                        denoised_result.data[(y * model_input_w + x) * 3 + c] = (uint8_t)value;
                    }
                }
            }
            arguments->denoised_result = denoised_result;
            arguments->denoiser_process_count = arguments->denoiser_process_count + 1;
        }
        return 0;
    };

    std::function<void(int, int)> display_result_thread = [&](int camera_frame_width, int camera_frame_height) {
        int index = 0;
        cv::Mat outFrame = cv::Mat::zeros(cv::Size(camera_frame_width * 2, camera_frame_height), CV_8UC3);
        cv::Mat dnYoloFrame = cv::Mat::zeros(cv::Size(camera_frame_width, camera_frame_height), CV_8UC3);
        cv::Mat YoloFrame = cv::Mat::zeros(cv::Size(camera_frame_width, camera_frame_height), CV_8UC3);

        while (display_start == -1) {
            std::this_thread::sleep_for(std::chrono::microseconds(10));
        }
        while (!app_quit) {
            if (display_exit == 1) {
                break;
            }
            {
                std::unique_lock<std::mutex> lk(od_denoiser_args.lk);
                index = od_denoiser_args.frame_idx - 1;
                if(index >= FRAME_BUFFERS) {
                    index = index % FRAME_BUFFERS;
                }else if (index < 0) {
                    index = 0;
                }
            }
            if (od_denoiser_args.denoiser_process_count > 0 && od_denoiser_args.od_process_count > 0) {
                cv::resize(od_denoiser_args.denoised_result, dnYoloFrame, frames[index].size());
                
                DisplayBoundingBox(dnYoloFrame, od_denoiser_args.od_result, odCfg.height, odCfg.width, objectColors, odCfg.postproc_type, true);
                
                /* integrate result frames */
                dnYoloFrame.copyTo(outFrame(cv::Rect(0, 0, camera_frame_width, camera_frame_height)));
                frames[index].copyTo(outFrame(cv::Rect(camera_frame_width, 0, camera_frame_width, camera_frame_height)));

                if(visualize) {
                    cv::imshow("Result", outFrame);
                    if(cv::waitKey(1) == 'q') {
                        display_exit = 1;
                        app_quit = true;
                    }
                }
                else {
                    yolo.ShowResult();
                    cv::imwrite("result.jpg", outFrame);
                    std::cout << "Result saved to result.jpg" << std::endl;
                    display_exit = 1;
                    app_quit = true;
                }
            }
        }
        
        display_start = 1;
        cv::destroyAllWindows();
    };

    if(!videoFile.empty() || cameraInput)
    {
        cv::VideoCapture cap;
        int camera_frame_width = 0;
        int camera_frame_height = 0;
        int index = 0, frame_count = 0;
        int last_dncnn_reqID = 0;

        std::vector<uint8_t> odOutput(yoloEngine.output_size());
        std::vector<uint8_t> dncnnOutput(dncnnEngine.output_size());

        if(cameraInput)
        {
            cap.open(0);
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

        std::thread display_result_thread_obj(display_result_thread, camera_frame_width, camera_frame_height);

        auto s = std::chrono::high_resolution_clock::now();

        while(true) {
            cv::Mat frame;
            cap >> frame;

            if(frame.empty()) {
                display_exit = 1;
                app_quit = true;
                break;
            }
            frames[index] = frame;

            cv::resize(frame, dncnnInput, cv::Size(model_input_w, model_input_h), cv::INTER_LINEAR);
            last_dncnn_reqID = dncnnEngine.RunAsync(dncnnInput.data, &od_denoiser_args, (void*)dncnnOutput.data());
            
            dncnnEngine.Wait(last_dncnn_reqID);

            PreProc(od_denoiser_args.denoised_result, odInput, true, true, 114);

            std::ignore = yoloEngine.RunAsync(odInput.data, &od_denoiser_args, (void*)odOutput.data());

            index = (index + 1) % FRAME_BUFFERS;
            frame_count++;
            
            if(display_start == -1) {
                display_start = 1;
            }

            if(app_quit){
                break;
            }
        }

        while(true) {
            if((od_denoiser_args.denoiser_process_count == frame_count) && (od_denoiser_args.od_process_count == frame_count)) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::microseconds(10));
        }

        display_result_thread_obj.join();

        auto e = std::chrono::high_resolution_clock::now();
        std::cout << "[DXDEMO] [INFO] total time : " << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << " us" << std::endl;
        std::cout << "[DXDEMO] [INFO] per frame time : " << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() / od_denoiser_args.od_process_count << " us" << std::endl;
        std::cout << "[DXDEMO] [INFO] fps : " << od_denoiser_args.od_process_count / (std::chrono::duration_cast<std::chrono::milliseconds>(e - s).count() / 1000.0) << std::endl;
        
        return 0;
    }
    
DXRT_TRY_CATCH_END

    return 0;
}
