
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QMessageBox>
#include <QStyleFactory>
#include <QButtonGroup>
#include <QDebug>
#include <chrono>
#include <thread>

extern void pushFrameToRTSP(const cv::Mat& bgrFrame);

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow),
    m_serialRunning(false),
    m_cameraActive(false),
    m_nCurrentDisplayIndex(-1),
    m_bGrabbing(false),
    m_pCurrentCamera(nullptr)
{
    ui->setupUi(this);

    // 应用样式表
    applyTheme();

    // 设置按钮图标
    setupButtonIcons();

    // 设置状态指示器
    setupStatusIndicators();

    setupStatusBar();

    // 设置QLabel接收鼠标事件
    ui->label->setMouseTracking(true);
    ui->label->installEventFilter(this);

    // 索引0是大视野，1是小视野
    wideCamera = new BusinessProcess(0, BusinessProcess::WIDE_FOV, this);
    narrowCamera = new BusinessProcess(1, BusinessProcess::NARROW_FOV, this);

    // 使用OpenCV相机的连接方式
    connect(this, &MainWindow::sendImage, wideCamera, &BusinessProcess::processFrame);
    connect(wideCamera, &BusinessProcess::finishCamera, this, &MainWindow::showImage);
    connect(wideCamera, &BusinessProcess::pushframe, this, &MainWindow::rtsp);
    connect(wideCamera, &BusinessProcess::pushdata, this, &MainWindow::senddata);

    connect(this, &MainWindow::sendImage, narrowCamera, &BusinessProcess::processFrame);
    connect(narrowCamera, &BusinessProcess::finishCamera, this, &MainWindow::showImage);
    connect(narrowCamera, &BusinessProcess::pushframe, this, &MainWindow::rtsp);
    connect(narrowCamera, &BusinessProcess::pushdata, this, &MainWindow::senddata);

    // 初始化OpenCV相机
    initOpenCVCameras();

    // 连接打开相机按钮
    connect(ui->bnOpen, &QPushButton::clicked, this, [=](){
        openCameras();
    });

    // 连接关闭相机按钮
    connect(ui->bnClose, &QPushButton::clicked, this, [=]() {
        closeCameras();
    });

    // 下拉框切换回调
    connect(ui->ComboDevices, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=](int deviceIndex) {
        switchCamera(deviceIndex);
    });

    // 设置参数按钮
    connect(ui->bnSetParam, &QPushButton::clicked, this, [=]() {
        setCameraParameters();
    });

    // 初始化串口
    try {
        setupSerialPort();
    } catch (const std::exception& e) {
        qWarning() << "串口初始化失败:" << e.what();
    }
}

MainWindow::~MainWindow()
{
    // 停止所有采集
    closeCameras();

    // 停止串口线程
    m_serialRunning = false;
    if (m_serialThread.joinable()) {
        m_serialThread.join();
    }

    // 关闭串口
    m_rs422Controller.closeSerialPort();
    delete wideCamera;
    delete narrowCamera;
    delete ui;
}

// 初始化OpenCV相机
void MainWindow::initOpenCVCameras()
{
    // 清空设备列表
    ui->ComboDevices->clear();

    // 添加相机选项
    ui->ComboDevices->addItem("相机 0 (USB 0)");
    ui->ComboDevices->addItem("相机 1 (USB 1)");
    ui->ComboDevices->addItem("RTSP相机");

    // 初始化相机列表（假设最多2个相机）
    m_vecCameras.resize(2);
    m_vecGrabbingStatus.resize(2, false);
    m_cameraSources.resize(2);

    // 设置相机源
    m_cameraSources[0] = "0";  // USB相机索引0
    m_cameraSources[1] = "1";  // USB相机索引1
    // 如果需要RTSP，可以设置为：
    // m_cameraSources[0] = "rtsp://192.168.1.100:554/stream";
    // m_cameraSources[1] = "rtsp://192.168.1.101:554/stream";
}

// 打开所有相机
void MainWindow::openCameras()
{
    qDebug() << "尝试打开相机...";

    bool anyCameraOpened = false;

    // 尝试打开两个相机
    for (int i = 0; i < 2; i++) {
        if (openCamera(i)) {
            anyCameraOpened = true;
        }
    }

    if (anyCameraOpened) {
        m_bGrabbing = true;
        m_cameraActive = true;
        qDebug() << "相机打开成功";
    } else {
        ShowErrorMsg("无法打开任何相机", 0);
    }

    updateStatusIndicators();
    UpdateUI();
}

// 打开单个相机
bool MainWindow::openCamera(int index)
{
    if (index < 0 || index >= m_vecCameras.size()) {
        qDebug() << "相机索引无效:" << index;
        return false;
    }

    if (m_vecCameras[index].isOpened()) {
        qDebug() << "相机" << index << "已经打开";
        return true;
    }

    bool opened = false;
    if (m_cameraSources[index].empty()) {
        // 使用默认索引
        opened = m_vecCameras[index].open(index);
    } else {
        // 尝试解析为索引或RTSP地址
        try {
            int cameraIndex = std::stoi(m_cameraSources[index]);
            opened = m_vecCameras[index].open(cameraIndex);
        } catch (const std::exception&) {
            // 如果不是数字，当作RTSP地址
            opened = m_vecCameras[index].open(m_cameraSources[index]);
        }
    }

    if (opened) {
        qDebug() << "成功打开相机" << index;

        // 设置相机参数
        m_vecCameras[index].set(cv::CAP_PROP_FRAME_WIDTH, 1920);
        m_vecCameras[index].set(cv::CAP_PROP_FRAME_HEIGHT, 1080);
        m_vecCameras[index].set(cv::CAP_PROP_FPS, 30);
        m_vecCameras[index].set(cv::CAP_PROP_AUTO_EXPOSURE, 0.25); // 手动曝光
        m_vecCameras[index].set(cv::CAP_PROP_EXPOSURE, 30); // 设置曝光值

        m_vecGrabbingStatus[index] = true;

        // 如果这是第一个打开的相机，设置为当前显示相机
        if (m_pCurrentCamera == nullptr) {
            m_pCurrentCamera = &m_vecCameras[index];
            m_nCurrentDisplayIndex = index;
        }

        // 启动一个线程来持续抓取帧
        std::thread([this, index]() {
            while (m_vecGrabbingStatus[index] && m_vecCameras[index].isOpened()) {
                cv::Mat frame;
                if (m_vecCameras[index].read(frame) && !frame.empty()) {
                    // 发送帧到对应的处理实例
                    emit sendImage(frame);

                    // 如果是当前显示的相机，更新显示
                    if (index == m_nCurrentDisplayIndex) {
                        QMetaObject::invokeMethod(this, [this, frame]() {
                            showImage(frame, m_nCurrentDisplayIndex);
                        });
                    }
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(33)); // 约30fps
            }
        }).detach();

        return true;
    } else {
        qDebug() << "无法打开相机" << index;
        return false;
    }
}

// 关闭所有相机
void MainWindow::closeCameras()
{
    qDebug() << "关闭所有相机...";

    for (size_t i = 0; i < m_vecCameras.size(); ++i) {
        m_vecGrabbingStatus[i] = false;
        if (m_vecCameras[i].isOpened()) {
            m_vecCameras[i].release();
        }
    }

    m_pCurrentCamera = nullptr;
    m_nCurrentDisplayIndex = -1;
    m_bGrabbing = false;
    m_cameraActive = false;

    ui->label->clear();
    updateStatusIndicators();
    UpdateUI();

    std::this_thread::sleep_for(std::chrono::milliseconds(100)); // 等待线程结束
    qDebug() << "所有相机已关闭";
}

// 切换当前显示的相机
void MainWindow::switchCamera(int deviceIndex)
{
    if (deviceIndex < 0 || deviceIndex >= m_vecCameras.size()) {
        return;
    }

    if (m_vecCameras[deviceIndex].isOpened()) {
        m_nCurrentDisplayIndex = deviceIndex;
        m_pCurrentCamera = &m_vecCameras[deviceIndex];
        qDebug() << "切换到相机" << deviceIndex;
    }
}

// 设置相机参数
void MainWindow::setCameraParameters()
{
    int currentIndex = m_nCurrentDisplayIndex;
    if (currentIndex < 0 || currentIndex >= m_vecCameras.size() || !m_vecCameras[currentIndex].isOpened()) {
        ShowErrorMsg("没有选择相机或相机未打开", 0);
        return;
    }

    try {
        float exposureValue = ui->tbGain->text().toFloat();
        if (exposureValue > 0) {
            bool success = m_vecCameras[currentIndex].set(cv::CAP_PROP_EXPOSURE, exposureValue);
            if (success) {
                qDebug() << "设置曝光时间:" << exposureValue;
            } else {
                ShowErrorMsg("设置曝光时间失败", 0);
            }
        }
    } catch (const std::exception& e) {
        ShowErrorMsg(QString("参数设置错误: %1").arg(e.what()), 0);
    }
}

// 串口相关函数保持不变
void MainWindow::setupSerialPort()
{
    try {
        int baud = 230400;
        m_rs422Controller.openSerialPort("/dev/ttyUSB0", baud);
        m_serialRunning = true;
        m_serialThread = std::thread(&MainWindow::serialReadLoop, this);
    } catch (const std::exception& e) {
        throw std::runtime_error(std::string("串口初始化失败: ") + e.what());
    }
}

void MainWindow::serialReadLoop()
{
    while (m_serialRunning) {
        try {
            std::vector<uint8_t> frame = m_rs422Controller.receiveData(12);
            if (frame.size() == 12) {
                processSerialCommand(frame);
            } else {
                qWarning() << "帧长度错误，实际收到：" << frame.size();
            }
        } catch (const std::exception& e) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
}

void MainWindow::processSerialCommand(const std::vector<uint8_t>& command)
{
    if (command.size() != 12) return;
    uint8_t cmd5 = command[5];
    uint8_t cmd6 = command[6];

    QMetaObject::invokeMethod(this, [this, cmd5, cmd6]() {
        switch(cmd5) {
        case 0x01: // 模式控制
            if (cmd6 == 0x01) ui->ComboDevices->setCurrentIndex(0);
            else if (cmd6 == 0x02) ui->ComboDevices->setCurrentIndex(1);
            break;
        default:
            qWarning() << "未知命令:" << cmd5 << cmd6;
        }
    }, Qt::QueuedConnection);
}

void MainWindow::ShowErrorMsg(QString csMessage, unsigned int nErrorNum)
{
    QString errorMsg = csMessage;
    if (nErrorNum != 0) {
        QString TempMsg;
        TempMsg.asprintf(": Error = %x: ", nErrorNum);
        errorMsg += TempMsg;
    }

    QMessageBox::information(NULL, "PROMPT", errorMsg);
}

void MainWindow::UpdateUI() {
    bool bAnyCameraOpened = false;
    for (const auto& camera : m_vecCameras) {
        if (camera.isOpened()) {
            bAnyCameraOpened = true;
            break;
        }
    }

    bool bGrabbing = false;
    if (bAnyCameraOpened) {
        for (size_t i = 0; i < m_vecGrabbingStatus.size(); i++) {
            if (m_vecGrabbingStatus[i]) {
                bGrabbing = true;
                break;
            }
        }
    }

    ui->bnOpen->setEnabled(!bAnyCameraOpened);
    ui->bnClose->setEnabled(bAnyCameraOpened);

    bool enable = bAnyCameraOpened;
    ui->ComboDevices->setEnabled(enable);
}

void MainWindow::showImage(const cv::Mat& frame, int cameraIndex)
{
    if (cameraIndex == m_nCurrentDisplayIndex) {
        m_imageSize = QSize(frame.cols, frame.rows);
        m_labelSize = ui->label->size();

        // 转换颜色空间 BGR 到 RGB
        cv::Mat rgbFrame;
        cv::cvtColor(frame, rgbFrame, cv::COLOR_BGR2RGB);

        QImage QmyImage = QImage((const unsigned char*)(rgbFrame.data),
                                 rgbFrame.cols, rgbFrame.rows,
                                 static_cast<int>(rgbFrame.step),
                                 QImage::Format_RGB888);

        // 计算缩放后的图像
        QPixmap pixmap = QPixmap::fromImage(QmyImage);
        QPixmap scaledPixmap = pixmap.scaled(ui->label->size(),
                                             Qt::KeepAspectRatio,
                                             Qt::SmoothTransformation);

        // 计算变换矩阵
        m_imageTransform.reset();
        qreal scaleX = static_cast<qreal>(scaledPixmap.width()) / pixmap.width();
        qreal scaleY = static_cast<qreal>(scaledPixmap.height()) / pixmap.height();
        m_imageTransform.scale(scaleX, scaleY);

        // 应用变换并显示
        ui->label->setPixmap(scaledPixmap);
    }
}

void MainWindow::rtsp(const cv::Mat& resized, int cameraIndex)
{
    if (cameraIndex == m_nCurrentDisplayIndex) {
        pushFrameToRTSP(resized);
    }
}

void MainWindow::senddata(const std::vector<uint8_t> data)
{
    m_rs422Controller.sendData(data);
}

void MainWindow::applyTheme()
{
    // 样式表保持不变
    setStyleSheet(R"(
        /* ==================== 主窗口样式 ==================== */
        QMainWindow {
            background-color: #F5F5F5;
            color: #333333;
            font-family: "Segoe UI", "Microsoft YaHei";
            border: 1px solid #E0E0E0;
        }

        /* ==================== 分组框样式 ==================== */
        QGroupBox {
            border: 1px solid #D0D0D0;
            border-radius: 8px;
            margin-top: 15px;
            padding-top: 20px;
            color: #444444;
            font-weight: bold;
            background-color: #FFFFFF;
        }

        QGroupBox::title {
            subcontrol-origin: margin;
            left: 10px;
            padding: 0 5px;
            background-color: transparent;
        }

        /* ==================== 按钮样式 ==================== */
        QPushButton {
            background-color: #FFFFFF;
            color: #333333;
            border: 1px solid #D0D0D0;
            border-radius: 4px;
            padding: 8px 12px;
            min-width: 100px;
            min-height: 32px;
            font-size: 12px;
        }

        QPushButton:hover {
            background-color: #F0F0F0;
            border: 1px solid #C0C0C0;
        }

        QPushButton:pressed {
            background-color: #E0E0E0;
        }

        QPushButton:checked {
            background-color: #1E88E5;
            color: white;
        }

        QPushButton:disabled {
            color: #A0A0A0;
            background-color: #F0F0F0;
        }

        /* ==================== 组合框样式 ==================== */
        QComboBox {
            background-color: #FFFFFF;
            color: #333333;
            border: 1px solid #D0D0D0;
            border-radius: 4px;
            padding: 5px 25px 5px 10px;
            min-width: 150px;
            font-size: 12px;
        }

        QComboBox::drop-down {
            subcontrol-origin: padding;
            subcontrol-position: top right;
            width: 20px;
            border-left-width: 1px;
            border-left-color: #D0D0D0;
            border-left-style: solid;
            border-top-right-radius: 4px;
            border-bottom-right-radius: 4px;
        }

        QComboBox QAbstractItemView {
            background-color: #FFFFFF;
            color: #333333;
            selection-background-color: #1E88E5;
            selection-color: white;
            border: 1px solid #D0D0D0;
        }

        /* ==================== 标签样式 ==================== */
        QLabel {
            color: #333333;
            font-size: 12px;
        }

        /* 图像显示专用标签 */
        #imageLabel {
            background-color: #FFFFFF;
            border: 1px solid #D0D0D0;
            border-radius: 4px;
        }

        /* ==================== 状态栏样式 ==================== */
        QStatusBar {
            background-color: #FFFFFF;
            color: #555555;
            border-top: 1px solid #E0E0E0;
            font-size: 11px;
        }

        /* 版本标签样式 */
        QLabel#VersionLabel {
            color: #333333;
            padding-left: 10px;
            border-right: 1px solid #E0E0E0;
            margin-right: 5px;
        }

        /* 状态信息标签样式 */
        QLabel#StatusLabel {
            color: #666666;
            padding: 0 5px;
        }

        /* 版权标签样式 */
        QLabel#CopyrightLabel {
            color: #777777;
            padding-right: 10px;
        }

        /* ==================== 指示灯样式 ==================== */
        .status-led {
            border-radius: 8px;
            min-width: 16px;
            min-height: 16px;
            max-width: 16px;
            max-height: 16px;
        }

        /* ==================== 滚动条样式 ==================== */
        QScrollBar:vertical {
            border: none;
            background: #F0F0F0;
            width: 10px;
            margin: 0;
        }

        QScrollBar::handle:vertical {
            background: #C0C0C0;
            min-height: 20px;
            border-radius: 5px;
        }

        QScrollBar::add-line:vertical,
        QScrollBar::sub-line:vertical {
            height: 0;
            background: none;
        }
    )");

    // 动态设置指示灯颜色
    QString ledStyle = R"(
        #camStatusLed {
            background-color: %1;
        }
    )";

    // 根据当前状态设置指示灯颜色
    ui->statusBar->setStyleSheet(ledStyle.arg(m_cameraActive ? "#4CAF50" : "#F44336"));
}

void MainWindow::setupButtonIcons()
{
    // 创建图标
    auto createIcon = [](const QColor& color) -> QIcon {
        QPixmap pixmap(24, 24);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(4, 4, 16, 16);
        return QIcon(pixmap);
    };

    // 设置按钮图标
    ui->bnOpen->setIcon(createIcon(QColor(76, 175, 80)));
    ui->bnClose->setIcon(createIcon(QColor(244, 67, 54)));
}

void MainWindow::setupStatusIndicators()
{
    // 相机状态指示灯
    m_camStatusLed = new QLabel();
    m_camStatusLed->setObjectName("camStatusLed");
    m_camStatusLed->setProperty("class", "status-led");

    // 添加到状态栏
    ui->statusBar->addPermanentWidget(new QLabel("相机状态:"));
    ui->statusBar->addPermanentWidget(m_camStatusLed);

    updateStatusIndicators();
}

void MainWindow::updateStatusIndicators()
{
    // 检查是否有活动的相机
    m_cameraActive = false;
    for (const auto& camera : m_vecCameras) {
        if (camera.isOpened()) {
            m_cameraActive = true;
            break;
        }
    }

    QString ledStyle = R"(
        #camStatusLed {
            background-color: %1;
        }
    )";

    // 设置指示灯颜色
    ui->statusBar->setStyleSheet(ui->statusBar->styleSheet() + ledStyle
                                   .arg(m_cameraActive ? "#4CAF50" : "#F44336"));
}

void MainWindow::setupStatusBar()
{
    QStatusBar* statusBar = this->statusBar();

    // 左侧区域 - 版本信息
    QLabel* versionLabel = new QLabel(this);
    versionLabel->setObjectName("VersionLabel");
    versionLabel->setText(QString("版本: v%1").arg(QApplication::applicationVersion()));
    statusBar->addPermanentWidget(versionLabel, 1);

    // 右侧区域 - 版权信息
    QLabel* copyrightLabel = new QLabel(this);
    copyrightLabel->setObjectName("CopyrightLabel");
    copyrightLabel->setText(QString("© 2024-%1 电子科技大学 moemil实验室").arg(QDate::currentDate().year()));
    statusBar->addPermanentWidget(copyrightLabel, 1);
}


