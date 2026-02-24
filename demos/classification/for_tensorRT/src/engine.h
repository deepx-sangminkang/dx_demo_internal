#pragma once

#include <opencv2/opencv.hpp>
#include <opencv2/core/cuda.hpp>
#include <opencv2/cudawarping.hpp>
#include <opencv2/cudaarithm.hpp>
#include "NvInfer.h"

// Precision used for GPU inference
enum class Precision
{
    FP32,
    FP16,
    INT8
};

// Options for the network
struct Options
{
    bool doesSupportDynamicBatchSize = true;
    // Precision to use for GPU inference. 16 bit is faster but may reduce accuracy.
    Precision precision = Precision::FP16;
    // The batch size which should be optimized for.
    int32_t optBatchSize = 1;
    // Maximum allowable batch size
    int32_t maxBatchSize = 16;
    // Max allowable GPU memory to be used for model conversion, in bytes.
    // Applications should allow the engine builder as much workspace as they can afford;
    // at runtime, the SDK allocates no more than this and typically less.
    size_t maxWorkspaceSize = 4000000000;
    // GPU device index
    int deviceIndex = 0;
    std::string model_name = "undefined_model";
};

// Class to extend TensorRT logger
class Logger : public nvinfer1::ILogger
{
    void log(Severity severity, const char *msg) noexcept override;
};

class Engine
{
public:
    Engine(const Options &options);
    ~Engine();
    // Build the network
    bool build(std::string onnxModelPath, std::string imageNet_dir);
    // Load and prepare the network for inference
    bool loadNetwork();
    // Run inference.
    // Input format [input][batch][image]
    // Output format [batch][output][feature_vector]
    bool runInference(const std::vector<std::vector<cv::cuda::GpuMat>> &inputs, std::vector<std::vector<std::vector<float>>> &featureVectors, const std::array<float, 3> &subVals = {0.f, 0.f, 0.f},
                      const std::array<float, 3> &divVals = {1.f, 1.f, 1.f}, bool normalize = true);
    int runInference(cv::cuda::GpuMat mfloat, std::vector<std::vector<std::vector<float>>> &featureVectors, double &totalTime);

    // Utility method
    static cv::cuda::GpuMat resizeKeepAspectRatioPadRightBottom(const cv::cuda::GpuMat &input, size_t newDim, const cv::Scalar &bgcolor = cv::Scalar(0, 0, 0));

    const std::vector<nvinfer1::Dims3> &getInputDims() const { return m_inputDims; };
    inline void checkCudaErrorCode(cudaError_t code);

private:
    // Converts the engine options into a string
    std::string serializeEngineOptions(const Options &options, std::string model_path);

    void getDeviceNames(std::vector<std::string> &deviceNames);

    bool doesFileExist(const std::string &filepath);

    // Holds pointers to the input and output GPU buffers
    std::vector<void *> m_buffers;
    std::vector<uint32_t> m_outputLengthsFloat{};
    std::vector<nvinfer1::Dims3> m_inputDims;

    std::unique_ptr<nvinfer1::ICudaEngine> m_engine = nullptr;
    std::unique_ptr<nvinfer1::IExecutionContext> m_context = nullptr;
    std::unique_ptr<nvinfer1::IBuilder> builder = nullptr;
    std::unique_ptr<nvinfer1::IInt8Calibrator> calibrator = nullptr;

    Options m_options;
    Logger m_logger;
    std::string m_engineName;
};
