#include <cmath>
#include <iostream>
#include <string>
#include <thread>
#include <opencv2/opencv.hpp>

#include <dxrt/dxrt_api.h>
#include "utils/common_util.hpp"

#define INPUT_CAPTURE_PERIOD_MS 1
#define DISPLAY_WINDOW_NAME "DENOISE"

int WIDTH = 512;
int HEIGHT = 512;

int CAMERA_FRAME_WIDTH = 800;
int CAMERA_FRAME_HEIGHT = 600;

const char *usage =
    "Denoiser demo\n"
    "  -m, --model     (* required) define model path\n"
    "  -i, --image     (* required) use image file input\n"
    "  -v, --video     use video file input\n"
    "  -c, --camera    use camera input (optional device index, default 0, e.g. -c 2)\n"
    "      --mean      set noise parameter (default 0.0)\n"
    "      --std       set noise parameter (default 15.0)\n"
    "  -f, --fullscreen show display window in fullscreen mode\n"
    "  -h, --help      show help\n";

void help()
{
    std::cout << usage << std::endl;
}


cv::Mat get_noise_image(cv::Mat src, double _mean, double _std)
{
    cv::Mat add_weight;
    cv::Mat dst;
    int ch = src.channels();
    int type16s = CV_MAKETYPE(CV_16S, ch);
    cv::Mat gaussian_noise = cv::Mat(src.size(), type16s);

    cv::randn(gaussian_noise, cv::Scalar::all(_mean), cv::Scalar::all(_std));

    src.convertTo(add_weight, type16s);
    addWeighted(add_weight, 1.0, gaussian_noise, 1.0, 0.0, add_weight);
    add_weight.convertTo(dst, src.type());

    return dst;
}

// OpenCV's Qt highgui draws frames 1:1 and only shrinks them to fit the window,
// so a plain fullscreen window just centers a small frame in a big black screen.
// Detect the screen size (probe with oversized images, read back the fitted rect)
// once the window is fullscreen, then upscale each frame to fill it.
static cv::Size detectScreenSize(const std::string &win)
{
    cv::imshow(win, cv::Mat::zeros(3000, 6000, CV_8UC3)); cv::waitKey(1);
    int w = cv::getWindowImageRect(win).width;
    cv::imshow(win, cv::Mat::zeros(6000, 3000, CV_8UC3)); cv::waitKey(1);
    int h = cv::getWindowImageRect(win).height;
    return cv::Size(w, h);
}

// imshow scaled to fill the screen while keeping aspect ratio (no distortion).
static void imshowFit(const std::string &win, const cv::Mat &frame, cv::Size screen)
{
    if (screen.width <= 0 || screen.height <= 0) { cv::imshow(win, frame); return; }
    double s = std::min((double)screen.width / frame.cols, (double)screen.height / frame.rows);
    cv::Mat scaled;
    cv::resize(frame, scaled, cv::Size(), s, s);
    cv::imshow(win, scaled);
}

static cv::Mat toBGR(const cv::Mat &m)
{
    if (m.channels() == 1) { cv::Mat o; cv::cvtColor(m, o, cv::COLOR_GRAY2BGR); return o; }
    return m;
}

// Black title bar + white caption across the top of a panel so a first-time
// viewer can read what each stage is.
static void drawLabel(cv::Mat &img, const std::string &text)
{
    double fontScale = img.cols / 480.0;
    int thickness = std::max(1, (int)(fontScale * 1.5));
    int baseline = 0;
    cv::Size ts = cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, fontScale, thickness, &baseline);
    int barH = ts.height + 20;
    cv::rectangle(img, cv::Point(0, 0), cv::Point(img.cols, barH), cv::Scalar(0, 0, 0), cv::FILLED);
    cv::putText(img, text, cv::Point(10, ts.height + 10), cv::FONT_HERSHEY_SIMPLEX,
                fontScale, cv::Scalar(255, 255, 255), thickness);
}

// Original -> Noise Added -> Denoised, side by side with white separators.
static cv::Mat makeTriptych(const cv::Mat &orig, const cv::Mat &noised, const cv::Mat &denoised)
{
    cv::Mat a = toBGR(orig).clone(), b = toBGR(noised).clone(), c = denoised.clone();
    drawLabel(a, "1. Original");
    drawLabel(b, "2. Noise Added");
    drawLabel(c, "3. Denoised");
    cv::Mat sep(a.rows, 4, CV_8UC3, cv::Scalar(255, 255, 255));
    cv::Mat out;
    cv::hconcat(std::vector<cv::Mat>{a, sep, b, sep, c}, out);
    return out;
}

// True once the window's close (X) button has been clicked. getWindowProperty
// throws on a destroyed window, so guard it.
static bool windowClosed(const std::string &win)
{
    try { return cv::getWindowProperty(win, cv::WND_PROP_VISIBLE) < 1; }
    catch (const cv::Exception&) { return true; }
}

int main(int argc, char *argv[])
{
DXRT_TRY_CATCH_BEGIN
    int arg_idx = 1;
    std::string modelPath = "", imgFile = "", videoFile = "";
    bool cameraInput = false;
    int cameraIndex = 0;
    bool fullscreen = false;
    double mean = 0.0, std = 15.0;
    int input_w = 0, input_h = 0;
    std::mutex lock;

    if (argc == 1)
    {
        std::cout << "Error: no arguments." << std::endl;
        help();
        return -1;
    }

    while (arg_idx < argc) {
        std::string arg(argv[arg_idx++]);
        if (arg == "-m" || arg == "--model")
                        modelPath = argv[arg_idx++];
        else if (arg == "-i" || arg == "--image")
                        imgFile = argv[arg_idx++];
        else if (arg == "-v" || arg == "--video")
                        videoFile = argv[arg_idx++];
        else if (arg == "-c" || arg == "--camera")
        {
            cameraInput = true;
            // Optional numeric device index: -c 2 -> /dev/video2 (ROCK5BP keeps
            // video0 as HDMI input, so the camera lives on another index).
            if (arg_idx < argc)
            {
                std::string next(argv[arg_idx]);
                if (!next.empty() && next.find_first_not_of("0123456789") == std::string::npos)
                    cameraIndex = std::stoi(argv[arg_idx++]);
            }
        }
        else if (arg == "--mean")
                        mean = std::stod(argv[arg_idx++]);
        else if (arg == "--std")
                        std = std::stod(argv[arg_idx++]);
        else if (arg == "-f" || arg == "--fullscreen")
                        fullscreen = true;
        else if (arg == "-h" || arg == "--help")
                        help(), exit(0);
        else
                        help(), exit(0);
    }

    dxrt::InferenceEngine ie(modelPath);
    
    if(!dxdemo::common::minversionforRTandCompiler(&ie))
    {
        std::cerr << "[DXDEMO] [ER] The version of the compiled model is not compatible with the version of the runtime. Please compile the model again." << std::endl;
        return -1;
    }

    auto& profiler = dxrt::Profiler::GetInstance();

    auto input_shape = ie.GetInputs().front().shape();
    input_w = input_shape[2], input_h = input_shape[1];
    
    int input_c = (int)input_shape[3]; // input is NHWC: [1,H,W,C]
    auto out_shape = ie.GetOutputs().front().shape();
    // Determine if output is NCHW [1,C,H,W] or NHWC [1,H,W,C]
    bool is_nchw = (out_shape.size() == 4 && out_shape[1] <= 4 && out_shape[3] > 4);
    int out_c = is_nchw ? (int)out_shape[1] : (int)out_shape[3];
    
    cv::namedWindow(DISPLAY_WINDOW_NAME, cv::WINDOW_NORMAL);
    cv::Size screenSize;
    if (fullscreen)
    {
        cv::setWindowProperty(DISPLAY_WINDOW_NAME, cv::WND_PROP_FULLSCREEN, cv::WINDOW_FULLSCREEN);
        screenSize = detectScreenSize(DISPLAY_WINDOW_NAME);
    }

    if (!imgFile.empty())
    {
        cv::Mat frame = cv::imread(imgFile, cv::IMREAD_COLOR);
        cv::Mat noised_frame;
        cv::Mat output_frame = cv::Mat::zeros(input_h, input_w, CV_8UC3);
        cv::Mat view = cv::Mat::zeros(input_h, input_w, CV_8UC3);
        cv::resize(frame, frame, cv::Size(input_w, input_h), cv::INTER_LINEAR);
        if (input_c == 1)
            cv::cvtColor(frame, frame, cv::COLOR_BGR2GRAY);

        while(true)
        {
            noised_frame = get_noise_image(frame, mean, std);
            
            profiler.Start("all");
            // Color denoiser models expect RGB, but OpenCV frames are BGR.
            // ponytail: assumes ModelZoo color model is RGB I/O; if a future
            // model is BGR, drop these two cvtColor swaps (in + out).
            cv::Mat model_in;
            void *in_data = noised_frame.data;
            if (input_c == 3)
            {
                cv::cvtColor(noised_frame, model_in, cv::COLOR_BGR2RGB);
                in_data = model_in.data;
            }
            auto outputs = ie.Run(in_data);
            float *data = (float *)outputs.front()->data();
            for (int y = 0; y < input_h; y++)
            {
                for (int x = 0; x < input_w; x++)
                {
                    for (int c = 0; c < out_c; c++)
                    {
                        int idx = is_nchw ? (c * input_h * input_w + y * input_w + x)
                                         : ((y * input_w + x) * out_c + c);
                        float value = data[idx] * 255.f;
                        if (value < 0.f) value = 0.f;
                        else if (value > 255.f) value = 255.f;
                        uint8_t v = (uint8_t)value;
                        if (out_c == 1)
                        {
                            output_frame.data[(y * input_w + x) * 3 + 0] = v;
                            output_frame.data[(y * input_w + x) * 3 + 1] = v;
                            output_frame.data[(y * input_w + x) * 3 + 2] = v;
                        }
                        else
                        {
                            // Model output is RGB; map back to BGR for display.
                            int dst_c = (out_c == 3) ? (2 - c) : c;
                            output_frame.data[(y * input_w + x) * 3 + dst_c] = v;
                        }
                    }
                }
            }
            profiler.End("all");
            
            view = makeTriptych(frame, noised_frame, output_frame);

            if (fullscreen)
                imshowFit(DISPLAY_WINDOW_NAME, view, screenSize);
            else
                cv::imshow(DISPLAY_WINDOW_NAME, view);

            int key = cv::waitKey(INPUT_CAPTURE_PERIOD_MS);
            
            if (key == 0x1B || key == 'q' || key == 'Q' || windowClosed(DISPLAY_WINDOW_NAME))
            {
                break;
            }
            else if (key > '0' && key < '9')
            {
                std::unique_lock<std::mutex> _lock(lock);
                std = (key - '0') * 10.0;
            }
        }

    }
    else if (!videoFile.empty() || cameraInput)
    {
        cv::VideoCapture cap;

        if (!videoFile.empty())
        {
            cap.open(videoFile);
            if (!cap.isOpened())
            {
                std::cout << "Error: file " << videoFile << " could not be opened." << std::endl;
                return -1;
            }
        }
        else
        {
            cap.open(cameraIndex);
            if (!cap.isOpened())
            {
                std::cout << "Error: camera (device " << cameraIndex << ") could not be opened." << std::endl;
                return -1;
            }
            cap.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
            cap.set(cv::CAP_PROP_FRAME_WIDTH, CAMERA_FRAME_WIDTH);
            cap.set(cv::CAP_PROP_FRAME_HEIGHT, CAMERA_FRAME_HEIGHT);
            // Some cameras don't support 800x600 and then deliver only empty
            // frames. Probe once; on failure reopen at the native resolution.
            cv::Mat probe;
            cap >> probe;
            if (probe.empty())
            {
                std::cout << "Warning: camera does not support "
                          << CAMERA_FRAME_WIDTH << "x" << CAMERA_FRAME_HEIGHT
                          << ", falling back to native resolution." << std::endl;
                cap.release();
                cap.open(cameraIndex);
                if (!cap.isOpened())
                {
                    std::cout << "Error: camera (device " << cameraIndex << ") could not be opened." << std::endl;
                    return -1;
                }
            }
        }
        cv::Mat frame, resized_fame;
        cv::Mat output_frame = cv::Mat::zeros(input_h, input_w, CV_8UC3);
        cv::Mat view = cv::Mat::zeros(input_h, input_w, CV_8UC3);
        cv::Mat noised_frame;

        while (1)
        {
            cap >> frame;
            if (frame.empty())
            {
                if (cameraInput)
                {
                    // Transient empty camera frame; skip and retry.
                    continue;
                }
                cap.open(videoFile);
                if (!cap.isOpened())
                {
                    std::cout << "Error: file " << videoFile << " could not be opened." << std::endl;
                        return -1;
                }
	            cap >> frame;

            }
            profiler.Start("all");
            cv::resize(frame, resized_fame, cv::Size(input_w, input_h), cv::INTER_LINEAR);
            if (input_c == 1)
                cv::cvtColor(resized_fame, resized_fame, cv::COLOR_BGR2GRAY);

            noised_frame = get_noise_image(resized_fame, mean, std);

            // Color denoiser models expect RGB, but OpenCV frames are BGR.
            // ponytail: assumes ModelZoo color model is RGB I/O; if a future
            // model is BGR, drop these two cvtColor swaps (in + out).
            cv::Mat model_in;
            void *in_data = noised_frame.data;
            if (input_c == 3)
            {
                cv::cvtColor(noised_frame, model_in, cv::COLOR_BGR2RGB);
                in_data = model_in.data;
            }
            auto outputs = ie.Run(in_data);
            float *data = (float *)outputs.front()->data();
            
            for (int y = 0; y < input_h; y++)
            {
                for (int x = 0; x < input_w; x++)
                {
                    for (int c = 0; c < out_c; c++)
                    {
                        int idx = is_nchw ? (c * input_h * input_w + y * input_w + x)
                                         : ((y * input_w + x) * out_c + c);
                        float value = data[idx] * 255.f;
                        if (value < 0.f) value = 0.f;
                        else if (value > 255.f) value = 255.f;
                        uint8_t v = (uint8_t)value;
                        if (out_c == 1)
                        {
                            output_frame.data[(y * input_w + x) * 3 + 0] = v;
                            output_frame.data[(y * input_w + x) * 3 + 1] = v;
                            output_frame.data[(y * input_w + x) * 3 + 2] = v;
                        }
                        else
                        {
                            // Model output is RGB; map back to BGR for display.
                            int dst_c = (out_c == 3) ? (2 - c) : c;
                            output_frame.data[(y * input_w + x) * 3 + dst_c] = v;
                        }
                    }
                }
            }
            profiler.End("all");

            view = makeTriptych(resized_fame, noised_frame, output_frame);

            if (fullscreen)
                imshowFit(DISPLAY_WINDOW_NAME, view, screenSize);
            else
                cv::imshow(DISPLAY_WINDOW_NAME, view);

            int key = cv::waitKey(INPUT_CAPTURE_PERIOD_MS);
            
            if (key == 0x1B || key == 'q' || key == 'Q' || windowClosed(DISPLAY_WINDOW_NAME))
            {
                break;
            }
            else if (key > '0' && key < '9')
            {
                std::unique_lock<std::mutex> _lock(lock);
                std = (key - '0') * 10.0;
            }
        }
    }
DXRT_TRY_CATCH_END
    return 1;
}
