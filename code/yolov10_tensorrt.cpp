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
//查找类别
const std::vector<std::string> class_names = {
    "person"};
// const std::vector<std::string> class_names = {
//     "people","car","rider","bike","large_vehicle","UAV","tank","military","architecture","m_vehicles","u_paltform","target","tricycle","chair","light_paltform"
// };
void preProcess(cv::Mat& img, int length, float* factor, std::vector<float>& data) {

	// 将图像上传到GPU
	cv::cuda::GpuMat cudaMat(img);

	// 将图像转换为32位浮点数，并归一化到[0, 1] (在GPU上进行)
    cudaMat.convertTo(cudaMat, CV_32FC3, 1.0 / 255.0);

	// 将图像按通道分离
	std::vector<cv::cuda::GpuMat> channels(3);
	cv::cuda::split(cudaMat, channels);

	// 将每个通道的数据复制到 data 向量中
	for (int i = 0; i < 3; ++i) {
		cv::Mat channelMat;
		channels[i].download(channelMat);  // 将数据从GPU下载到CPU
		std::memcpy(data.data() + i * length * length, channelMat.data, length * length * sizeof(float));
	}

	// 释放显存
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
    // 将图像上传到GPU
    cv::cuda::GpuMat cudaMat;
    cudaMat.upload(img);

    // 转换为32位浮点数并归一化
    cv::cuda::GpuMat floatMat;
    cudaMat.convertTo(floatMat, CV_32FC3, 1.0f / 255.0f);

    // 分离通道并直接复制到设备内存
    std::vector<cv::cuda::GpuMat> channels(3);
    cv::cuda::split(floatMat, channels);

    // 将通道数据直接复制到输入设备内存
    for (int i = 0; i < 3; ++i) {
        cudaMemcpyAsync(d_input + i * length * length,
                        channels[i].ptr<float>(),
                        length * length * sizeof(float),
                        cudaMemcpyDeviceToDevice, stream);
    }
}


std::vector<DetResult> postProcess(float* result, float factor, int outputLength) {

	std::vector<DetResult> re;
	re.reserve(outputLength); // 预分配内存，减少动态扩容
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

			// 直接构造 DetResult 并添加到结果向量中
			re.emplace_back(box, confidence, static_cast<int>(result[s + 5]));
		}
	}
	return re;
}

/*// 修改后 postProcess 函数，只保留类别0
std::vector<DetResult> postProcess(float* result, float factor, int outputLength) {
    std::vector<DetResult> re;
    re.reserve(outputLength);

    for (int i = 0; i < outputLength; i++) {
        int s = 6 * i;
        float confidence = result[s + 4];
        int class_id = static_cast<int>(result[s + 5]);

        // 只处理类别0 (person) 且置信度大于0.5
       if (confidence > 0.5f && class_id == 0) {
        // if ( class_id == 0) {
            float cx = result[s + 0];
            float cy = result[s + 1];
            float dx = result[s + 2];
            float dy = result[s + 3];
            int x = (int)((cx)*factor);
            int y = (int)((cy)*factor);
            int width = (int)((dx - cx) * factor);
            int height = (int)((dy - cy) * factor);
            cv::Rect box(x, y, width, height);

            re.emplace_back(box, confidence, class_id);
        }
    }
    return re;
}*/
void drawBbox(cv::Mat& img, std::vector<DetResult>& res) {
	cv::Point img_center(img.cols / 2, img.rows / 2);
    double img_area = img.cols * img.rows;
	for (const auto& det : res) {
		// 绘制边界框
		cv::rectangle(img, det.bbox, cv::Scalar(255, 0, 255), 2);

        // 计算当前边界框的面积
        double bbox_area = det.bbox.width * det.bbox.height;
        // 计算面积占比（百分比）
        double area_ratio = (bbox_area / img_area) * 100;

		// 获取类别名称
		std::string class_name = (det.lable >= 0 && det.lable < class_names.size()) ? class_names[det.lable] : "unknown";

        // 构建标签字符串（包含类别、置信度和面积占比）
                std::string label_text = class_name +
              " (" + std::to_string(area_ratio).substr(0, 4) + "%)";
        cv::putText(img, label_text, cv::Point(det.bbox.x, det.bbox.y - 1),
                    cv::FONT_HERSHEY_PLAIN, 3, cv::Scalar(0, 0, 255), 3);

		// 计算边界框的中心点
		const cv::Point bbox_center(det.bbox.x + det.bbox.width / 2, det.bbox.y + det.bbox.height / 2);

		// 计算水平和垂直像素差
		int horizontal_diff = bbox_center.x - img_center.x;
		int vertical_diff = bbox_center.y - img_center.y;

        // // 输出或绘制计算结果
        std::string diff_text = "dx: " + std::to_string(horizontal_diff) + " dy: " + std::to_string(vertical_diff);
         cv::putText(img, diff_text, bbox_center, cv::FONT_HERSHEY_PLAIN, 3, cv::Scalar(0, 255, 0), 3);
	}
}

/*// 修改后的 drawBbox 函数，只绘制类别0
void drawBbox(cv::Mat& img, std::vector<DetResult>& res) {
    cv::Point img_center(img.cols / 2, img.rows / 2);
    double img_area = img.cols * img.rows;

    for (const auto& det : res) {
        // 只绘制类别0 (person)
        if (det.lable != 0) continue;

        // 绘制边界框
        cv::rectangle(img, det.bbox, cv::Scalar(255, 0, 255), 2);

        // 计算当前边界框的面积
        double bbox_area = det.bbox.width * det.bbox.height;
        // 计算面积占比（百分比）
        double area_ratio = (bbox_area / img_area) * 100;

        // 获取类别名称
        std::string class_name = "person";

        // 构建标签字符串（包含类别、置信度和面积占比）
        std::string label_text = class_name +
                                 " (" + std::to_string(area_ratio).substr(0, 4) + "%)";
        cv::putText(img, label_text, cv::Point(det.bbox.x, det.bbox.y - 1),
                    cv::FONT_HERSHEY_PLAIN, 3, cv::Scalar(0, 0, 255), 3);

        // 计算边界框的中心点
        const cv::Point bbox_center(det.bbox.x + det.bbox.width / 2, det.bbox.y + det.bbox.height / 2);

        // 计算水平和垂直像素差
        int horizontal_diff = bbox_center.x - img_center.x;
        int vertical_diff = bbox_center.y - img_center.y;

        // // 输出或绘制计算结果
         std::string diff_text = "dx: " + std::to_string(horizontal_diff) + " dy: " + std::to_string(vertical_diff);
         cv::putText(img, diff_text, bbox_center, cv::FONT_HERSHEY_PLAIN, 3, cv::Scalar(0, 255, 0), 3);
    }
}*/
void onnxToEngine(const char* onnxFile, int memorySize)
{
	// 将路径作为参数传递给函数
	std::string path(onnxFile);
	std::string::size_type iPos = (path.find_last_of('\\') + 1) == 0 ? path.find_last_of('/') + 1 : path.find_last_of('\\') + 1;
	std::string modelPath = path.substr(0, iPos);//获取文件路径
	std::string modelName = path.substr(iPos, path.length() - iPos);//获取带后缀的文件名
	std::string modelName_ = modelName.substr(0, modelName.rfind("."));//获取不带后缀的文件名名
	std::string engineFile = modelPath + modelName_ + ".engine";

	// 构建器，获取cuda内核目录以获取最快的实现
	// 用于创建config、network、engine的其他对象的核心类
	nvinfer1::IBuilder* builder = nvinfer1::createInferBuilder(logger);
	// 定义网络属性
	const auto explicitBatch = 1U << static_cast<uint32_t>(nvinfer1::NetworkDefinitionCreationFlag::kEXPLICIT_BATCH);
	// 解析onnx网络文件
	// tensorRT模型类
	nvinfer1::INetworkDefinition* network = builder->createNetworkV2(explicitBatch);
	// onnx文件解析类
	// 将onnx文件解析，并填充rensorRT网络结构
	nvonnxparser::IParser* parser = nvonnxparser::createParser(*network, logger);
	// 解析onnx文件
	parser->parseFromFile(onnxFile, 2);
	for (int i = 0; i < parser->getNbErrors(); ++i) {
		std::cout << "load error: " << parser->getError(i)->desc() << std::endl;
	}
	printf("tensorRT load mask onnx model successfully!!!...\n");

	// 创建推理引擎
	// 创建生成器配置对象。
	nvinfer1::IBuilderConfig* config = builder->createBuilderConfig();
	// 设置最大工作空间大小。
	config->setMaxWorkspaceSize(1024 * 1024 * memorySize);
	// 设置模型输出精度
	config->setFlag(nvinfer1::BuilderFlag::kFP16);
	// 创建推理引擎
	nvinfer1::ICudaEngine* engine = builder->buildEngineWithConfig(*network, *config);
	// 将推理银枪保存到本地
	std::cout << "try to save engine file now~~~" << std::endl;
	std::ofstream filePtr(engineFile, std::ios::binary);
	if (!filePtr) {
		std::cerr << "could not open plan output file" << std::endl;
		return;
	}
	// 将模型转化为文件流数据
	nvinfer1::IHostMemory* modelStream = engine->serialize();
	// 将文件保存到本地
	filePtr.write(reinterpret_cast<const char*>(modelStream->data()), modelStream->size());
	// 销毁创建的对象
	modelStream->destroy();
	engine->destroy();
	network->destroy();
	parser->destroy();
	std::cout << "convert onnx model to TensorRT engine model successfully!" << std::endl;
}

std::shared_ptr<nvinfer1::IExecutionContext> creatContext(std::string modelPath) {
	// 以二进制方式读取问价
	std::ifstream filePtr(modelPath, std::ios::binary);
	if (!filePtr.good()) {
		std::cerr << "文件无法打开，请确定文件是否可用！" << std::endl;
		return std::shared_ptr<nvinfer1::IExecutionContext>();
	}

	size_t size = 0;
	filePtr.seekg(0, filePtr.end);	// 将读指针从文件末尾开始移动0个字节
	size = filePtr.tellg();	// 返回读指针的位置，此时读指针的位置就是文件的字节数
	filePtr.seekg(0, filePtr.beg);	// 将读指针从文件开头开始移动0个字节
	char* modelStream = new char[size];
	filePtr.read(modelStream, size);
	// 关闭文件
	filePtr.close();
	nvinfer1::IRuntime* runtime = nvinfer1::createInferRuntime(logger);
	nvinfer1::ICudaEngine* engine = runtime->deserializeCudaEngine(modelStream, size);
	return std::shared_ptr<nvinfer1::IExecutionContext>(engine->createExecutionContext());
}
