#include"mybusinessprocess.h"

//构造函数，不需要更改
BusinessProcess::BusinessProcess(int cameraId, CameraType type, QObject* parent)
    : QObject(parent),
    m_cameraId(cameraId),
    m_cameraType(type),
    m_isRuning(true)
{
    if (m_cameraType == WIDE_FOV) {
        m_detectThread = std::thread(&BusinessProcess::WideFOVDetectThread, this);
    } else if (m_cameraType == NARROW_FOV) {
        m_detectThread = std::thread(&BusinessProcess::NarrowFOVDetectThread, this);
    }
}
BusinessProcess::BusinessProcess(QObject* parent)
    : QObject(parent)
{
}

//析构函数，不需要更改
BusinessProcess::~BusinessProcess()
{
    m_isRuning = false;
    if (m_detectThread.joinable()) {
        m_detectThread.join();
    }
}



//图像回调函数，其中resize中尺寸需要随模型更改640或者960
void BusinessProcess::ImageCallBack(unsigned char* pData, MV_FRAME_OUT_INFO_EX* pFrameInfo, void* pUser)
{
    BusinessProcess* p = static_cast<BusinessProcess*>(pUser);
    if (pFrameInfo && pData)
    {
        cv::Mat img;
        cv::Mat bayerImage(pFrameInfo->nHeight, pFrameInfo->nWidth, CV_8UC1, pData);
        cv::Mat rgbImage;
        cv::cvtColor(bayerImage, rgbImage, cv::COLOR_BayerBG2RGB);
        img = rgbImage;
        int maxImageLength = std::max(img.cols, img.rows);
        cv::Mat maxImage(maxImageLength, maxImageLength, CV_8UC3, cv::Scalar(255, 255, 255));
        cv::Rect roi(0, 0, img.cols, img.rows);
        img.copyTo(maxImage(roi));
        cv::Mat resizedImg;
        cv::resize(maxImage, resizedImg, cv::Size(960, 960));
        std::unique_lock<std::mutex> lock(p->imageMutex);
        {
            p->imgQueue.push_back(resizedImg.clone());
            p->imgQueue1.push_back(img.clone());
        }
    }
}

// 全局变量，存储 FFmpeg 管道
FILE* ffmpegPipe = nullptr;

//初始化ffmpeg推流函数
void initFFmpegRTSP(int w, int h, int fps, const std::string& url) {
    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
             "ffmpeg -f rawvideo -pix_fmt rgb24 -s %dx%d -r %d -i pipe:0 "
             "-c:v libx264 -preset ultrafast -tune zerolatency "
             "-pix_fmt yuv420p -crf 30 -g %d -keyint_min %d -sc_threshold 0 "
             "-f rtsp -rtsp_transport tcp -flush_packets 1 \"%s\"",
             w, h, fps, fps, fps, url.c_str());
    ffmpegPipe = popen(cmd, "w");
    if (!ffmpegPipe) {
        perror("FFmpeg pipe open failed");
        exit(1);
    }
    setvbuf(ffmpegPipe, nullptr, _IONBF, 0);  // 禁用缓冲
}

// 关闭 FFmpeg 管道
void closeFFmpegRTSP() {
    if (ffmpegPipe) {
        pclose(ffmpegPipe);
        ffmpegPipe = nullptr;
    }
}
void pushFrameToRTSP(const cv::Mat& bgrFrame) {
    if (bgrFrame.empty() || bgrFrame.type() != CV_8UC3) {
        fprintf(stderr, "Invalid frame format!\n");
        return;
    }

    size_t dataSize = bgrFrame.total() * bgrFrame.elemSize();
    size_t written = fwrite(bgrFrame.data, 1, dataSize, ffmpegPipe);
    if (written != dataSize) {
        fprintf(stderr, "FFmpeg pipe write failed (%zu/%zu)\n", written, dataSize);
        closeFFmpegRTSP();
        initFFmpegRTSP(bgrFrame.cols, bgrFrame.rows, 30, "rtsp://192.168.1.10:8554/stream");
    }
}


//小视野线程，修改为了单检测的方式，本次未启用
void BusinessProcess::NarrowFOVDetectThread(BusinessProcess* p) {
    const char* enginePath = "/home/moemil/Desktop/best_hunmanoid_target.engine";
    int input_size=960;//需要根据模型大小修改
    cudaSetDevice(0);
    cudaDeviceProp prop;
    cudaGetDeviceProperties(&prop, 0);
    std::shared_ptr<nvinfer1::IExecutionContext> context = creatContext(enginePath);
    cudaStream_t inferStream, memcpyStream;
    cudaStreamCreate(&inferStream);
    cudaStreamCreate(&memcpyStream);
    void* inputSrcDevice;
    void* outputSrcDevice;
    cudaMalloc(&inputSrcDevice, 3 * input_size * input_size * sizeof(float));
    cudaMalloc(&outputSrcDevice, 300 * 6 * sizeof(float));
    std::vector<float> output_data(300 * 6);
    std::vector<float> inputData(input_size * input_size * 3);
    float factor = static_cast<float>(2448) / static_cast<float>(input_size);

    const int NUM_CLASSES = 1;
    const int TRACK_BUFFER = 30;
    const float HIGH_DET_THRESH(0.5f);
    const float NEW_TRACK_THRESH(HIGH_DET_THRESH + 0.1f);
    const float HIGH_MATCH_THRESH(0.8f);
    const float LOW_MATCH_THRESH(0.5f);
    const float UNCONFIRMED_MATCH_THRESH(0.7f);
    BYTETracker bytetracker(NUM_CLASSES, 30, TRACK_BUFFER, HIGH_DET_THRESH, NEW_TRACK_THRESH, HIGH_MATCH_THRESH, LOW_MATCH_THRESH, UNCONFIRMED_MATCH_THRESH);
    bytetracker.initMappings();
    int num_frames = 0;
    cv::Mat img;
    cv::Mat resizedimg;
    const int width = 640;
    const int height = 480;
    initFFmpegRTSP(width,height,30, "rtsp://192.168.1.10:8554/stream");
    while (p->m_isRuning) {
        cv::Mat img;
        cv::Mat resizedImg;
        std::unique_lock<std::mutex> lock(p->imageMutex);
        {
            if (p->imgQueue.empty()) {
                continue;
            }
            resizedImg = p->imgQueue.front();
            p->imgQueue.pop_front();
            img = p->imgQueue1.front();
            p->imgQueue1.pop_front();
        }
        preProcess(resizedImg, input_size, &factor, inputData);
        cudaMemcpyAsync(inputSrcDevice, inputData.data(), 3 * input_size * input_size * sizeof(float),
                        cudaMemcpyHostToDevice, memcpyStream);
        void* bindings[] = { inputSrcDevice, outputSrcDevice };
        context->enqueueV2((void**)bindings, inferStream, nullptr);
        cudaMemcpyAsync(output_data.data(), outputSrcDevice, 300 * 6 * sizeof(float),
                        cudaMemcpyDeviceToHost, memcpyStream);
        cudaStreamSynchronize(memcpyStream);
        std::vector<DetResult> result = postProcess(output_data.data(), factor, 300);

        std::vector<DetResult> objects;
        for (DetResult dr : result)
        {
            if (NUM_CLASSES == 1) {
                objects.push_back(dr);
            }
            else if (NUM_CLASSES > 1) {
                objects.push_back(dr);
            }
        }
        std::vector<STrack> output_stracks;
        std::unordered_map<int, std::vector<STrack>> output_stracks_dict;
        int targetX = -1;
        int targetY = -1;
        int frameCenterX = img.cols / 2;
        int frameCenterY = img.rows / 2;
        num_frames++;
        if (NUM_CLASSES == 1)
        {
            output_stracks = bytetracker.update(objects);
            bytetracker.drawTrackSC(output_stracks, num_frames,img);

        }
        else if (NUM_CLASSES > 1)
        {
            output_stracks_dict = bytetracker.updateMCMOT(result);
            bytetracker.drawTrackMC(output_stracks_dict, num_frames,img);
        }
        // 小视野相机控制云台
        if (!output_stracks.empty()) {
            const std::vector<float>& tlwh = output_stracks[0].tlwh;
            targetX = static_cast<int>(tlwh[0] + tlwh[2] / 2);
            targetY = static_cast<int>(tlwh[1] + tlwh[3] / 2);
            //controller.adjustCameraBasedOnTracker(controller, 0x00, frameCenterX, frameCenterY, targetX, targetY);
        }
        else {
            //controller.adjustCameraBasedOnTracker(controller, 0x00, 320, 240, -1, -1);
        }

        // 在图像上绘制跟踪信息
        cv::putText(img, "Tracking ID: " + std::to_string(p->m_trackedId),cv::Point(10, 80), cv::FONT_HERSHEY_SIMPLEX,1.2, cv::Scalar(0, 255, 0), 3);
        const int rect_w = 600;
        const int rect_h = 800;
        cv::Point tl(frameCenterX - rect_w / 2, frameCenterY - rect_h / 2);
        cv::Point br(frameCenterX + rect_w / 2, frameCenterY + rect_h / 2);
        bool is_inside = false;
        if (!output_stracks.empty() && targetX != -1 && targetY != -1) {
            is_inside = (targetX > tl.x) && (targetX < br.x) &&
                        (targetY > tl.y) && (targetY < br.y);
        }
        cv::Scalar color = is_inside ? cv::Scalar(0, 255, 0) : cv::Scalar(255, 0, 0);
        cv::putText(img, "Frame ID: " + to_string(num_frames),cv::Point(10, 30), cv::FONT_HERSHEY_SIMPLEX,1.2, cv::Scalar(0, 0, 255), 3);
        cv::rectangle(img, tl, br, color, 4);
        cv::line(img, cv::Point(tl.x, frameCenterY), cv::Point(br.x, frameCenterY), color, 2);
        cv::line(img, cv::Point(frameCenterX, tl.y), cv::Point(frameCenterX, br.y), color, 2);
        //emit p->finishCamera(img,p->m_cameraId);
        //推流前 resize 到小尺寸
        cv::Mat resized;
        cv::resize(img, resized, cv::Size(640, 480));
        //然后传给 ffmpeg
        emit p->pushframe(resized,p->m_cameraId);
    }
    cudaFree(inputSrcDevice);
    cudaFree(outputSrcDevice);
    cudaStreamDestroy(inferStream);
    cudaStreamDestroy(memcpyStream);
}

//大视野线程，可分为检测和跟踪模式
void BusinessProcess::WideFOVDetectThread(BusinessProcess* p)
{
    const char* enginePath = "/home/moemil/Desktop/best_hunmanoid_target.engine";
    int input_size=960;//需要根据模型大小修改
    cudaSetDevice(0);
    cudaDeviceProp prop;
    cudaGetDeviceProperties(&prop, 0);
    std::shared_ptr<nvinfer1::IExecutionContext> context = creatContext(enginePath);
    cudaStream_t inferStream, memcpyStream;
    cudaStreamCreate(&inferStream);
    cudaStreamCreate(&memcpyStream);
    void* inputSrcDevice;
    void* outputSrcDevice;
    cudaMalloc(&inputSrcDevice, 3 * input_size * input_size * sizeof(float));
    cudaMalloc(&outputSrcDevice, 300 * 6 * sizeof(float));
    std::vector<float> output_data(300 * 6);
    std::vector<float> inputData(input_size * input_size * 3);
    float factor = static_cast<float>(2448) / static_cast<float>(input_size);

    const int NUM_CLASSES = 1;
    const int TRACK_BUFFER = 30;
    const float HIGH_DET_THRESH(0.5f);
    const float NEW_TRACK_THRESH(HIGH_DET_THRESH + 0.1f);
    const float HIGH_MATCH_THRESH(0.8f);
    const float LOW_MATCH_THRESH(0.5f);
    const float UNCONFIRMED_MATCH_THRESH(0.7f);
    BYTETracker bytetracker(NUM_CLASSES, 30, TRACK_BUFFER, HIGH_DET_THRESH, NEW_TRACK_THRESH, HIGH_MATCH_THRESH, LOW_MATCH_THRESH, UNCONFIRMED_MATCH_THRESH);
    bytetracker.initMappings();
    int num_frames = 0;
    cv::Mat img;
    cv::Mat resizedimg;
    // PelcoDController controller;  //串口控制
    // controller.openSerialPort("/dev/ttyUSB0");
    // std::cout << "Serial port opened successfully." << std::endl;
    const int width = 640;
    const int height = 480;
    initFFmpegRTSP(width,height,30, "rtsp://192.168.1.10:8554/stream");
    while (p->m_isRuning) {
        cv::Mat img;
        cv::Mat resizedImg;
        std::unique_lock<std::mutex> lock(p->imageMutex);
        {
            if (p->imgQueue.empty()) {
                continue;
            }
            resizedImg = p->imgQueue.front();
            p->imgQueue.pop_front();
            img = p->imgQueue1.front();
            p->imgQueue1.pop_front();
        }
        preProcess(resizedImg, input_size, &factor, inputData);
        cudaMemcpyAsync(inputSrcDevice, inputData.data(), 3 * input_size * input_size * sizeof(float),
                        cudaMemcpyHostToDevice, memcpyStream);
        void* bindings[] = { inputSrcDevice, outputSrcDevice };
        context->enqueueV2((void**)bindings, inferStream, nullptr);
        cudaMemcpyAsync(output_data.data(), outputSrcDevice, 300 * 6 * sizeof(float),
                        cudaMemcpyDeviceToHost, memcpyStream);
        cudaStreamSynchronize(memcpyStream);
        std::vector<DetResult> result = postProcess(output_data.data(), factor, 300);

        std::vector<DetResult> objects;
        for (DetResult dr : result)
        {
            if (NUM_CLASSES == 1) {
                objects.push_back(dr);
            }
            else if (NUM_CLASSES > 1) {
                objects.push_back(dr);
            }
        }
        std::vector<STrack> output_stracks;
        std::unordered_map<int, std::vector<STrack>> output_stracks_dict;
        int targetX = -1;
        int targetY = -1;
        int frameCenterX = img.cols / 2;
        int frameCenterY = img.rows / 2;
        num_frames++;
        if (NUM_CLASSES == 1)
        {
            output_stracks = bytetracker.update(objects);
            bytetracker.drawTrackSC(output_stracks, num_frames,img);

        }
        else if (NUM_CLASSES > 1)
        {
            output_stracks_dict = bytetracker.updateMCMOT(result);
            bytetracker.drawTrackMC(output_stracks_dict, num_frames,img);
        }
        // 控制云台
       // if (!output_stracks.empty()) {
         //   const std::vector<float>& tlwh = output_stracks[0].tlwh;
         //   targetX = static_cast<int>(tlwh[0] + tlwh[2] / 2);
        //    targetY = static_cast<int>(tlwh[1] + tlwh[3] / 2);
            //发送坐标差值frameCenterX-targetX和frameCenterY-targetY
            // 计算差值
        //    int16_t deltaX = frameCenterX - targetX;
         //   int16_t deltaY = frameCenterY - targetY;

            // 构造坐标差值数据帧（4字节）小端模式
       //     std::vector<uint8_t> data(4);
       //     std::memcpy(&data[0], &deltaX, sizeof(int16_t));  // 前两字节是X差值
         //   std::memcpy(&data[2], &deltaY, sizeof(int16_t));  // 后两字节是Y差值

            // 发送串口数据
           // emit p->pushdata(data);

            // uint8_t buf[4];  // 串口接收到的4个字节,解析

            // int16_t deltaX = static_cast<int16_t>(buf[1] << 8 | buf[0]);
            // int16_t deltaY = static_cast<int16_t>(buf[3] << 8 | buf[2]);
       // }


        // 在图像上绘制跟踪信息
        cv::putText(img, "Tracking ID: " + std::to_string(p->m_trackedId),cv::Point(10, 80), cv::FONT_HERSHEY_SIMPLEX,1.2, cv::Scalar(0, 255, 0), 3);
        const int rect_w = 600;
        const int rect_h = 800;
        cv::Point tl(frameCenterX - rect_w / 2, frameCenterY - rect_h / 2);
        cv::Point br(frameCenterX + rect_w / 2, frameCenterY + rect_h / 2);
        bool is_inside = false;
        if (!output_stracks.empty() && targetX != -1 && targetY != -1) {
            is_inside = (targetX > tl.x) && (targetX < br.x) &&
                        (targetY > tl.y) && (targetY < br.y);
        }
        cv::Scalar color = is_inside ? cv::Scalar(0, 255, 0) : cv::Scalar(255, 0, 0);
        cv::putText(img, "Frame ID: " + to_string(num_frames),cv::Point(10, 30), cv::FONT_HERSHEY_SIMPLEX,1.2, cv::Scalar(0, 0, 255), 3);
        cv::rectangle(img, tl, br, color, 4);
        cv::line(img, cv::Point(tl.x, frameCenterY), cv::Point(br.x, frameCenterY), color, 2);
        cv::line(img, cv::Point(frameCenterX, tl.y), cv::Point(frameCenterX, br.y), color, 2);
        //emit p->finishCamera(img,p->m_cameraId);
        //推流前 resize 到小尺寸
        cv::Mat resized;
        cv::resize(img, resized, cv::Size(640, 480));
        //然后传给 ffmpeg
        emit p->pushframe(resized,p->m_cameraId);
    }
    cudaFree(inputSrcDevice);
    cudaFree(outputSrcDevice);
    cudaStreamDestroy(inferStream);
    cudaStreamDestroy(memcpyStream);
}

