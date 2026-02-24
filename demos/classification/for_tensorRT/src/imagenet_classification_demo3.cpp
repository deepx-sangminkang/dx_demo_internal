#include <chrono>
#include <unistd.h>
#include <getopt.h>
#include <future>
#include <thread>
#include <iostream>
#include <fstream>
#include <ctime>
#ifdef USE_OPENCV
#include <opencv2/opencv.hpp>
#endif
#include "engine.h"
#include "json.hpp"

using json = nlohmann::json;

#define MODEL_NAME "ResNet50"
#define CHIP_NAME "GPU[INT8]"
#define DEFAULT_PRECISION Precision::INT8
//#define DEFAULT_PRECISION Precision::INT8
#define TOPS 200
#define DEFAULT_MODEL_PATH "/mnt/share/deepx/ResNet50.onnx"
#define DEFAULT_IMAGE_PATH "/mnt/share/deepx/imagenet_val/"
#define DEFAULT_LABEL_PATH "/mnt/share/deepx/imagenet_val.json"
#define DEFAULT_GRID_PATH "/mnt/share/deepx/grid_8x5/"

#define NPU_ID 0
#define WINDOW_WIDTH 1280
#define WINDOW_HEIGHT 640
#define VIDEO_FPS 30

#define NUM_IMAGES 50000
//#define NUM_IMAGES 10000
#define NUM_BUFFS 500
#define IMAGE_WIDTH 224
#define IMAGE_HEIGHT 224
#define GRID_WIDTH 8
#define GRID_HEIGHT 5
#define GRID_UNIT (GRID_WIDTH * GRID_HEIGHT)

// for visualization
#include <opencv2/opencv.hpp>

typedef std::chrono::high_resolution_clock Clock;
using namespace std;

template <typename... Args>
std::string string_format(const std::string &format, Args... args)
{
    int size_s = std::snprintf(nullptr, 0, format.c_str(), args...) + 1; // Extra space for '\0'
    if (size_s <= 0)
    {
        throw std::runtime_error("Error during formatting.");
    }
    auto size = static_cast<size_t>(size_s);
    std::unique_ptr<char[]> buf(new char[size]);
    std::snprintf(buf.get(), size, format.c_str(), args...);
    return std::string(buf.get(), buf.get() + size - 1); // We don't want the '\0' inside
}

cv::Mat make_board(int count, double accuracy, double fps, int board_height)
{
    // visualize count, accuracy, fps, etc.
    double acc = accuracy * 100;

    int font = cv::FONT_HERSHEY_COMPLEX;
    float s1 = 1.0, s2 = 2.5;
    int th1 = 2, th2 = 6;
    int stride = 200;
    auto linetype = cv::LINE_AA;
    cv::Scalar color(255, 255, 255);

    cv::Point pt(32, 250);
    cv::Mat board(board_height, 400, CV_8UC3, cv::Scalar(0, 102, 0));

    cv::putText(board, "ImageNet 2012", pt, font, s1, color, th1, linetype);
    pt.y += stride;
    cv::putText(board, "Accuracy (%)", pt, font, s1, color, th1, linetype);
    pt.y += stride;
    cv::putText(board, "Frame Rate (fps)", pt, font, s1, color, th1, linetype);
    pt.y += stride;

    pt.y = 340;
    cv::putText(board, string_format(" %d", count), pt, font, s2, color, th2, linetype);
    pt.y += stride;
    cv::putText(board, string_format(" %.2f", acc), pt, font, s2, color, th2, linetype);
    pt.y += stride;
    cv::putText(board, string_format(" %.0f", fps), pt, font, s2, color, th2, linetype);
    pt.y += stride;

    pt.y = 850;
    stride = 50;
    cv::putText(board, MODEL_NAME, pt, font, s1, color, th1, linetype);
    pt.y += stride;
    cv::putText(board, string_format("%d x %d", IMAGE_WIDTH, IMAGE_HEIGHT), pt, font, s1, color, th1, linetype);
    pt.y += stride;
    cv::putText(board, CHIP_NAME, pt, font, s1, color, th1, linetype);
    pt.y += stride;
    cv::putText(board, string_format("%.2f FPS/TOPS", fps / TOPS), pt, font, s1, color, th1, linetype);
    pt.y += stride;

    return board;
}

std::string get_imagenet_name(int index)
{
    return string_format("ILSVRC2012_val_%08d", index + 1);
}

void rearrange_for_im2col(uint8_t *src, uint8_t *dst)
{
    constexpr int size = IMAGE_WIDTH * 3;
    for (int y = 0; y < IMAGE_HEIGHT; y++)
        memcpy(&dst[y * (size + 32)], &src[y * size], size);
}

cv::Mat preprocess_tensorRT(std::string image_path, int image_index, bool normalize)
{
    auto name = get_imagenet_name(image_index);
    cv::Mat image = cv::imread(image_path + name + ".JPEG");
    // if (image.cols != IMAGE_WIDTH || image.rows != IMAGE_HEIGHT)
    // {
    //     cv::resize(image, image, cv::Size(IMAGE_WIDTH, IMAGE_HEIGHT));
    // }
    cv::cvtColor(image, image, cv::COLOR_BGR2RGB);

    cv::Mat dst(1, image.rows * image.cols * 1, CV_8UC3);

    size_t width = image.cols * image.rows;
    std::vector<cv::Mat> input_channels{
        cv::Mat(image.rows, image.cols, CV_8U, &(dst.ptr()[0])),
        cv::Mat(image.rows, image.cols, CV_8U, &(dst.ptr()[width])),
        cv::Mat(image.rows, image.cols, CV_8U, &(dst.ptr()[width * 2]))};
    cv::split(image, input_channels); // HWC -> CHW
    // exit(1);
    /* move normalize to inference_phase src/engine.cpp:455
    image.release();
    input_channels.clear();

    if (normalize)
    {
        // [0.f, 1.f]
        dst.convertTo(dst, CV_32FC3, 1.f / 255.f);
    }
    else
    {
        // [0.f, 255.f]
        dst.convertTo(dst, CV_32FC3);
    }

    // Apply normalizations
    std::array<float, 3> subVals{0.485f, 0.456f, 0.406f};
    std::array<float, 3> divVals{0.229f, 0.224f, 0.225f};
    cv::subtract(dst, cv::Scalar(subVals[0], subVals[1], subVals[2]), dst, cv::noArray(), -1);
    cv::divide(dst, cv::Scalar(divVals[0], divVals[1], divVals[2]), dst, 1, -1); */
    return dst;
}

std::vector<cv::Mat> preprocessAll_tensorRT(std::string image_path)
{
    const bool normalize = true;
    std::vector<cv::Mat> ret;
    for (int i = 0; i < NUM_IMAGES; i++)
    {
        if (i % 10000 == 0)
        {
            cout << "preprocessing: " << i << endl;
        }
        ret.push_back(preprocess_tensorRT(image_path, i, normalize));
    }
    return ret;
}

static struct option const opts[] = {
    {"model", required_argument, 0, 'm'},
    {"image", required_argument, 0, 'i'},
    {"label", required_argument, 0, 'l'},
    {"grid", required_argument, 0, 'g'},
    {"help", no_argument, 0, 'h'},
    {0, 0, 0, 0}};

const char *usage =
    "ImageNet Classification Demo\n"
    "  -m, --model        define model path\n"
    "  -i, --image        ImageNet image path\n"
    "  -l, --label        ImageNet label path\n"
    "  -g, --grid         ImageNet grid path\n"
    "  -h, --help         show help\n";

void help()
{
    std::cout << usage << std::endl;
}

void GenerateGT(std::string labelPath, int numImages, int *GroundTruth)
{
    std::ifstream f(labelPath);
    auto labelData = json::parse(f);
    for (int i = 0; i < numImages; i++)
    {
        GroundTruth[i] = labelData.at(get_imagenet_name(i));
    }
}

void initialize_options(Options &options)
{
    options.doesSupportDynamicBatchSize = false;
    options.precision = DEFAULT_PRECISION; // Use fp16 precision for faster inference.
    // options.precision = Precision::FP16; // Use fp16 precision for faster inference.
    // options.precision = Precision::FP32; // Use fp16 precision for faster inference.
    options.optBatchSize = 1;
    options.maxBatchSize = 1;
    std::cout << "Init Engine Options" << std::endl;
}
void initialize_engine(Engine &engine, std::string model_path, std::string imagenet_path)
{
    bool succ = engine.build(model_path, imagenet_path);
    if (!succ)
    {
        throw std::runtime_error("Unable to build TRT engine.");
    }

    succ = engine.loadNetwork();
    if (!succ)
    {
        throw std::runtime_error("Unable to load TRT engine.");
    }
    std::cout << "Succeed to Build Engine" << std::endl;
}

int argmax(std::vector<float> v)
{
    return max_element(v.begin(), v.end()) - v.begin();
}

double get_time(){
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    double time = (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
    return time;
}

int tensorrt_inference(Engine &engine, cv::Mat input_data, double &totalTime)
{
    std::vector<std::vector<std::vector<float>>> feature_vectors;
    cv::cuda::GpuMat inp;
    inp.upload(input_data);
    int nArgMax = -1;
    feature_vectors.clear();
    double begin = get_time();
    engine.runInference(inp, feature_vectors, totalTime);
    for (size_t batch = 0; batch < feature_vectors.size(); ++batch)
    {
        for (size_t outputNum = 0; outputNum < feature_vectors[batch].size(); ++outputNum)
        {
            nArgMax = argmax(feature_vectors[batch][outputNum]);
        }
    }
    double end = get_time();
    double dt = end - begin;
    totalTime = totalTime + dt * 1000.0;

    if (nArgMax == -1)
    {
        throw std::runtime_error("Argmax Failed.");
    }
    return nArgMax;
}

void parse_args(int argc, char *argv[], std::string &model_path, std::string &image_path, std::string &label_path, std::string &grid_path)
{
    if (argc == 1)
    {
        std::cout << "No Params are given. Use Default args." << std::endl;
        help();
        return;
    }

    int optCmd;
    while ((optCmd = getopt_long(argc, argv, "m:i:l:g:h", opts, NULL)) != -1)
    {
        switch (optCmd)
        {
        case '0':
            break;
        case 'm':
            model_path = strdup(optarg);
            break;
        case 'i':
            image_path = strdup(optarg);
            break;
        case 'l':
            label_path = strdup(optarg);
            break;
        case 'g':
            grid_path = strdup(optarg);
            break;
        case 'h':
        default:
            help();
            exit(0);
            break;
        }
    }
}

int main(int argc, char *argv[])
{
    std::string model_path = DEFAULT_MODEL_PATH;
    std::string image_path = DEFAULT_IMAGE_PATH;
    std::string label_path = DEFAULT_LABEL_PATH;
    std::string grid_path = DEFAULT_GRID_PATH;
    parse_args(argc, argv, model_path, image_path, label_path, grid_path);
    std::cout << "MODEL_PATH: " << model_path << std::endl;
    std::cout << "IMAGE_PATH: " << image_path << std::endl;
    std::cout << "LABEL_PATH: " << label_path << std::endl;
    std::cout << "GRID_PATH: " << grid_path << std::endl;

    Options options;
    initialize_options(options);
    Engine engine(options);
    initialize_engine(engine, model_path, image_path);

    int GroundTruth[NUM_IMAGES];
    int Classification[NUM_IMAGES];
    mutex resultLock;

    atomic<int> gridIdx = 0;
    atomic<int> gInfCnt = 0;
    atomic<int> correct = 0;
    atomic<double> accuracy = 0;
    atomic<double> fps = 0;
    atomic<bool> exit_flag = false;
    bool results[NUM_IMAGES] = {false};

    GenerateGT(label_path, NUM_IMAGES, GroundTruth);
    auto inputs = preprocessAll_tensorRT(image_path);

    cv::Mat grids[NUM_IMAGES / GRID_UNIT];
    for (int i = 0; i < NUM_IMAGES / GRID_UNIT; i++)
    {
        grids[i] = cv::imread(grid_path + string_format("%05d.JPEG", i));
    }


    thread([&](void)
           {
        sleep(1);

        while(1)
        {
            volatile int cnt = 0;
            double totalTime = 0;
            correct = 0;

            while(!exit_flag)
            {
                Classification[cnt] = tensorrt_inference(engine, inputs[cnt],totalTime);
                gInfCnt = cnt + 1;
        
                if(Classification[cnt]==GroundTruth[cnt]){
                    correct++;
                    results[cnt] = true;
                    accuracy = (double)correct/(double)(cnt+1);
                }
                
                if(cnt%GRID_UNIT==GRID_UNIT-1)
                {
                    gridIdx = cnt/GRID_UNIT;
                }
                cnt++;

                fps = 1000/(totalTime / float(cnt));
                // std::cout <<"["<< cnt <<"]"<< "ACC : " << accuracy*100 << " FPS : " << fps << std::endl;
                if (cnt+1 == 50000){
                    std::cout << "Total Inference : " << cnt << std::endl;
                    std::cout << "Accuracy : " << accuracy*100 << std::endl;
                    std::cout << "FPS : " << fps << std::endl;
                }
                if(cnt==NUM_IMAGES) break;
            }
            // break;
            // exit_flag=true;
        } })
        .detach();


    std::string window_name = "ImageNet Classification";
    cv::namedWindow(window_name, cv::WINDOW_NORMAL);
    cv::setWindowProperty(window_name, cv::WND_PROP_FULLSCREEN, cv::WINDOW_FULLSCREEN);
    cv::resizeWindow(window_name, WINDOW_WIDTH, WINDOW_HEIGHT);

    thread([&](void)
           {
        
	   
	//   cv::VideoWriter video("outcpp3.avi", cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), 30.0f, cv::Size(2192, 1120));
        //if (!video.isOpened())
        //{
        //    std::cout << "Can't write video !!! check setting" << std::endl;
        //    return -1;
        //}



        cv::Mat grid;
        int grid_size = GRID_WIDTH * GRID_HEIGHT;
	//bool firstTime = true;
        // auto t1 = Clock::now();

        while(!exit_flag)
        {
            while (1)
            {
                    int grid_index = gridIdx;
                    int count = gInfCnt;
                    {
                        grid = grids[grid_index];
                        for (int index = 0; index < grid_size; index++)
                        {
                            int gx = index % GRID_WIDTH * IMAGE_WIDTH;
                            int gy = index / GRID_WIDTH * IMAGE_HEIGHT;
                            cv::Rect rect(cv::Point2i(gx + 4, gy + 4), cv::Point2i(gx + IMAGE_WIDTH - 4, gy + IMAGE_HEIGHT - 4));
                            cv::Scalar color(0, 64, 255);
                            if (results[grid_index * grid_size + index])
                                color = cv::Scalar(64, 255, 0);
                            cv::rectangle(grid, rect, color, 4);
                        }
                    }
                    auto board = make_board(count, accuracy, fps, grid.rows);
                    cv::Mat view;
                    cv::hconcat(board, grid, view);
                    //if(view.cols > 0 && view.rows > 0){
                    //    video << view;
			//if (firstTime){
			//	cv::imwrite("dkdkd.jpg", view);
			//	firstTime = false;
			//}
                    //}
		    //else {
			//    std::cout <<"video write error!!!" << std::endl;
		    //}
                    cv::imshow(window_name, view);

                    int key = cv::waitKey(1);
                    if (key == 27)
                    {
                        exit_flag = true;
                        break;
                    }
                // }
            }
    
        } 
    //video.release();
        })
        .detach();

    while (!exit_flag)
        sleep(1);

    return 0;
}
