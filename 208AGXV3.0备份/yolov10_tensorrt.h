#pragma once
#include "opencv2/opencv.hpp"
#include <fstream>
#include <iostream>
#include "cuda.h"
#include "NvInfer.h"
#include "NvOnnxParser.h"

struct DetResult {
    cv::Rect bbox;
    float conf;
    int lable;
    DetResult(cv::Rect bbox, float conf, int lable) : bbox(bbox), conf(conf), lable(lable) {}
};

void preProcess(cv::Mat& img, int length, float* factor, std::vector<float>& data);
void preProcessCPU(const cv::Mat& img, int input_size, std::vector<float>& data);
void preProcessGPU(const cv::Mat& img, int length, float* d_input, cudaStream_t stream);
std::vector<DetResult> postProcess(float* result, float factor, int outputLength);

void drawBbox(cv::Mat& img, std::vector<DetResult>& res);

void onnxToEngine(const char* onnxFile, int memorySize);
std::shared_ptr<nvinfer1::IExecutionContext> creatContext(std::string modelPath);
