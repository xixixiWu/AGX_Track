#include "yolov10_tensorrt.h"
#include <opencv2/opencv.hpp>
#include <vector>
#include <iostream>
#include <opencv2/imgproc.hpp>
#include <cuda_runtime.h>
#include <opencv2/core/cuda.hpp>
#include <opencv2/cudaarithm.hpp>
#include <opencv2/cudaimgproc.hpp>
#include <opencv2/cudawarping.hpp>

class Logger : public nvinfer1::ILogger
{
    void log(Severity severity, const char* msg) noexcept override
    {
        // suppress info-level messages
        if (severity <= Severity::kWARNING)
            std::cout << msg << std::endl;
    }
} logger;


const std::vector<std::string> class_names = {
    "target"
};
void preProcess(cv::Mat& img, int length, float* factor, std::vector<float>& data) {

    // ??????????GPU
    cv::cuda::GpuMat cudaMat(img);

    // ?????????32¦Λ?????????????????[0, 1] (??GPU?????)
    cudaMat.convertTo(cudaMat, CV_32FC3, 1.0 / 255.0);

    // ??????????????
    std::vector<cv::cuda::GpuMat> channels(3);
    cv::cuda::split(cudaMat, channels);

    // ?????????????????? data ??????
    for (int i = 0; i < 3; ++i) {
        cv::Mat channelMat;
        channels[i].download(channelMat);  // ???????GPU?????CPU
        std::memcpy(data.data() + i * length * length, channelMat.data, length * length * sizeof(float));
    }

    // ??????
    cudaMat.release();
    for (auto& channel : channels) {
        channel.release();
    }
}
void preProcessCPU(const cv::Mat& img, int input_size, std::vector<float>& data) {
    cv::Mat resized;
    cv::resize(img, resized, cv::Size(input_size, input_size));
    cv::Mat floatImg;
    resized.convertTo(floatImg, CV_32FC3, 1.0 / 255.0);

    std::vector<cv::Mat> channels(3);
    cv::split(floatImg, channels);

    for (int i = 0; i < 3; ++i)
        std::memcpy(data.data() + i * input_size * input_size,
                    channels[i].data,
                    input_size * input_size * sizeof(float));
}

void preProcessGPU(const cv::Mat& img, int length, float* d_input, cudaStream_t stream) {
    // ??????????GPU
    cv::cuda::GpuMat cudaMat;
    cudaMat.upload(img);

    // ????32¦Λ?????????????
    cv::cuda::GpuMat floatMat;
    cudaMat.convertTo(floatMat, CV_32FC3, 1.0f / 255.0f);

    // ?????????????????υτ???
    std::vector<cv::cuda::GpuMat> channels(3);
    cv::cuda::split(floatMat, channels);

    // ?????????????????????υτ???
    for (int i = 0; i < 3; ++i) {
        cudaMemcpyAsync(d_input + i * length * length,
                        channels[i].ptr<float>(),
                        length * length * sizeof(float),
                        cudaMemcpyDeviceToDevice, stream);
    }
}


std::vector<DetResult> postProcess(float* result, float factor, int outputLength) {

    std::vector<DetResult> re;
    re.reserve(outputLength); // ???????—¨??????????
    // Preprocessing output results
    for (int i = 0; i < outputLength; i++)
    {
        int s = 6 * i;
        float confidence = result[s + 4];

        if (confidence > 0.5f)
        {
            float cx = result[s + 0];
            float cy = result[s + 1];
            float dx = result[s + 2];
            float dy = result[s + 3];
            int x = (int)((cx)*factor);
            int y = (int)((cy)*factor);
            int width = (int)((dx - cx) * factor);
            int height = (int)((dy - cy) * factor);
            cv::Rect box(x, y, width, height);

            // ?????? DetResult ?????????????????
            re.emplace_back(box, confidence, static_cast<int>(result[s + 5]));
        }
    }
    return re;
}

void drawBbox(cv::Mat& img, std::vector<DetResult>& res) {
    cv::Point img_center(img.cols / 2, img.rows / 2);
    double img_area = img.cols * img.rows;
    for (const auto& det : res) {
        // ????????
        cv::rectangle(img, det.bbox, cv::Scalar(255, 0, 255), 2);

        // ????????????????
        double bbox_area = det.bbox.width * det.bbox.height;
        // ?????????????????
        double area_ratio = (bbox_area / img_area) * 100;

        // ???????????
        std::string class_name = (det.lable >= 0 && det.lable < class_names.size()) ? class_names[det.lable] : "unknown";

        // ??????????????????????????????????????
                std::string label_text = class_name +
              " (" + std::to_string(area_ratio).substr(0, 4) + "%)";
        cv::putText(img, label_text, cv::Point(det.bbox.x, det.bbox.y - 1),
                    cv::FONT_HERSHEY_PLAIN, 3, cv::Scalar(0, 0, 255), 3);

        // ????????????????
        const cv::Point bbox_center(det.bbox.x + det.bbox.width / 2, det.bbox.y + det.bbox.height / 2);

        // ???????????????
        int horizontal_diff = bbox_center.x - img_center.x;
        int vertical_diff = bbox_center.y - img_center.y;

        // // ?????????????????
        // std::string diff_text = "dx: " + std::to_string(horizontal_diff) + " dy: " + std::to_string(vertical_diff);
        // cv::putText(img, diff_text, bbox_center, cv::FONT_HERSHEY_PLAIN, 3, cv::Scalar(0, 255, 0), 3);
    }
}

void onnxToEngine(const char* onnxFile, int memorySize)
{
    // ??΅¤??????????????????
    std::string path(onnxFile);
    std::string::size_type iPos = (path.find_last_of('\\') + 1) == 0 ? path.find_last_of('/') + 1 : path.find_last_of('\\') + 1;
    std::string modelPath = path.substr(0, iPos);//??????΅¤??
    std::string modelName = path.substr(iPos, path.length() - iPos);//???????????????
    std::string modelName_ = modelName.substr(0, modelName.rfind("."));//???????????????????
    std::string engineFile = modelPath + modelName_ + ".engine";

    // ???????????cuda??????????????????
    // ???????config??network??engine?????????????????
    nvinfer1::IBuilder* builder = nvinfer1::createInferBuilder(logger);
    // ????????????
    const auto explicitBatch = 1U << static_cast<uint32_t>(nvinfer1::NetworkDefinitionCreationFlag::kEXPLICIT_BATCH);
    // ????onnx???????
    // tensorRT?????
    nvinfer1::INetworkDefinition* network = builder->createNetworkV2(explicitBatch);
    // onnx?????????
    // ??onnx???????????????rensorRT??????
    nvonnxparser::IParser* parser = nvonnxparser::createParser(*network, logger);
    // ????onnx???
    parser->parseFromFile(onnxFile, 2);
    for (int i = 0; i < parser->getNbErrors(); ++i) {
        std::cout << "load error: " << parser->getError(i)->desc() << std::endl;
    }
    printf("tensorRT load mask onnx model successfully!!!...\n");

    // ????????????
    // ???????????????????
    nvinfer1::IBuilderConfig* config = builder->createBuilderConfig();
    // ?????????????????§³??
    config->setMaxWorkspaceSize(1024 * 1024 * memorySize);
    // ???????????????
    config->setFlag(nvinfer1::BuilderFlag::kFP16);
    // ????????????
    nvinfer1::ICudaEngine* engine = builder->buildEngineWithConfig(*network, *config);
    // ????????????›Τ????
    std::cout << "try to save engine file now~~~" << std::endl;
    std::ofstream filePtr(engineFile, std::ios::binary);
    if (!filePtr) {
        std::cerr << "could not open plan output file" << std::endl;
        return;
    }
    // ??????????????????
    nvinfer1::IHostMemory* modelStream = engine->serialize();
    // ????????›Τ????
    filePtr.write(reinterpret_cast<const char*>(modelStream->data()), modelStream->size());
    // ????????????
    modelStream->destroy();
    engine->destroy();
    network->destroy();
    parser->destroy();
    std::cout << "convert onnx model to TensorRT engine model successfully!" << std::endl;
}

std::shared_ptr<nvinfer1::IExecutionContext> creatContext(std::string modelPath) {
    // ???????????????
    std::ifstream filePtr(modelPath, std::ios::binary);
    if (!filePtr.good()) {
        std::cerr << "?????????????????????????" << std::endl;
        return std::shared_ptr<nvinfer1::IExecutionContext>();
    }

    size_t size = 0;
    filePtr.seekg(0, filePtr.end);	// ?????????????¦Β??????0?????
    size = filePtr.tellg();	// ??????????¦Λ?????????????¦Λ???????????????
    filePtr.seekg(0, filePtr.beg);	// ?????????????????????0?????
    char* modelStream = new char[size];
    filePtr.read(modelStream, size);
    // ??????
    filePtr.close();
    nvinfer1::IRuntime* runtime = nvinfer1::createInferRuntime(logger);
    nvinfer1::ICudaEngine* engine = runtime->deserializeCudaEngine(modelStream, size);
    return std::shared_ptr<nvinfer1::IExecutionContext>(engine->createExecutionContext());
}
