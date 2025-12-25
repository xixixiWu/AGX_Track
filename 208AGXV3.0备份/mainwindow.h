#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include "MvCamera.h"
#include <opencv2/opencv.hpp>
#include "yolov10_tensorrt.h"
#include <QObject>
#include <condition_variable>
#include"mybusinessprocess.h"
#include <QButtonGroup>
#include "RS422Control.h"
#include <QMouseEvent>
#include <QTransform>
#include <QPainter>
#include <QTimer>
#include <QFileDialog>
namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = 0);
    ~MainWindow();

   void static __stdcall ImageCallBack(unsigned char * pData, MV_FRAME_OUT_INFO_EX* pFrameInfo, void* pUser);
signals:
   void sendimage(unsigned char * pData, MV_FRAME_OUT_INFO_EX* pFrameInfo,void* pUser);

private:
   void UpdateUI();
   void ShowErrorMsg(QString csMessage, unsigned int nErrorNum); // ch:显示错误信息窗口 | en: Show the window of error message
   void start();
private slots:
    void showImage(const cv::Mat& frame, int cameraIndex);
    void rtsp(const cv::Mat& resized,int cameraIndex);
    void senddata(const std::vector<uint8_t> data);
private:
    Ui::MainWindow *ui;
    RS422Controller m_rs422Controller;
    MV_CC_DEVICE_INFO_LIST  m_stDevList;   // ch:设备信息链表 | en:The list of device info
    std::vector<CMvCamera*> m_vecCameras;       // 所有相机实例
    std::vector<bool> m_vecGrabbingStatus; // 记录每个相机的采集状态
    CMvCamera* m_pCurrentCamera = nullptr;      // 当前显示的相机
    QImage m_currentImage;                      // 当前显示的画面
    int m_nCurrentDisplayIndex ;                   // 当前选中相机的索引
    bool                    m_bGrabbing;   // ch:是否开始抓图 | en:The flag of Grabbing
    BusinessProcess* wideCamera;
    BusinessProcess* narrowCamera;

    std::thread m_serialThread;
    bool m_serialRunning;

    void setupSerialPort();  //422串口
    void serialReadLoop();
    void processSerialCommand(const std::vector<uint8_t>& command);

    QSize m_imageSize;  // 当前显示图像的原始尺寸
    QSize m_labelSize;  // QLabel的显示尺寸
    QTransform m_imageTransform;  // 图像缩放变换矩阵


    // UI组件
    QLabel* m_camStatusLed;
    QLabel* m_modeStatusLed;

    bool m_cameraActive;
    void applyTheme();
    void setupButtonIcons();
    void setupStatusIndicators();
    void updateStatusIndicators();
    void setupStatusBar();

};

#endif // MAINWINDOW_H
