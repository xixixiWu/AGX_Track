#pragma once
#include <QQueue>
#include <thread>
#include <mutex>
#include "MvCamera.h"
#include <opencv2/opencv.hpp>
#include <opencv2/imgproc.hpp>
#include "yolov10_tensorrt.h"
#include <QObject>
#include <condition_variable>
#include <time.h>
#include "BYTETracker.h"
#include <filesystem>
#include <QDir>
#include "PelcoDControl.h"

class BusinessProcess : public QObject
{
    Q_OBJECT
public:
    enum CameraType { WIDE_FOV, NARROW_FOV };  // 大视野/小视野

    explicit BusinessProcess(QObject* parent = nullptr);
    explicit BusinessProcess(int cameraId, CameraType type, QObject* parent = nullptr);
    ~BusinessProcess();
    static void NarrowFOVDetectThread(BusinessProcess* p);
    static void WideFOVDetectThread(BusinessProcess* p);
    static void ImageCallBack(unsigned char * pData, MV_FRAME_OUT_INFO_EX* pFrameInfo, void* pUser);

signals:
    void finishCamera(const cv::Mat& frame, int cameraIndex);
    void pushframe(const cv::Mat& frame, int cameraIndex);
    void pushdata(const std::vector<uint8_t> data);
private:
    std::thread m_detectThread; // 统一线程变量，根据类型执行不同逻辑
    std::thread m_videoThread;
    bool m_isRuning;
    QQueue<cv::Mat> imgQueue;
    QQueue<cv::Mat> imgQueue1;
    std::mutex imageMutex;
    CameraType m_cameraType;
    int m_cameraId;  // 相机ID

    // 相机类型常量
    static constexpr int CAMERA_WIDE = 0;
    static constexpr int CAMERA_NARROW = 1;
    int m_currentCameraId = CAMERA_WIDE; // 当前显示的相机ID
    int m_trackedId = -1;  // 当前跟踪的目标ID

};
