#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QMessageBox>
#include <QStyleFactory>
#include <QButtonGroup>
//#include <QTextCodec>
extern void pushFrameToRTSP(const cv::Mat& bgrFrame);
MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow),
    m_serialRunning(false)
{
    ui->setupUi(this);

    // 应用样式表
    applyTheme();

    // 设置窗口图标
   // setWindowIcon(QIcon(":/icons/camera.svg"));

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

    connect(this, &MainWindow::sendimage, wideCamera, &BusinessProcess::ImageCallBack);
    connect(wideCamera,&BusinessProcess::finishCamera, this, &MainWindow::showImage);
    connect(wideCamera,&BusinessProcess::pushframe, this, &MainWindow::rtsp);
    connect(wideCamera,&BusinessProcess::pushdata, this, &MainWindow::senddata);

    connect(this, &MainWindow::sendimage, narrowCamera, &BusinessProcess::ImageCallBack);
    connect(narrowCamera,&BusinessProcess::finishCamera, this, &MainWindow::showImage);
    connect(narrowCamera,&BusinessProcess::pushframe, this, &MainWindow::rtsp);
    connect(narrowCamera,&BusinessProcess::pushdata, this, &MainWindow::senddata);

    start();
    connect(ui->bnOpen, &QPushButton::clicked, this, [=](){
        ui->ComboDevices->clear();
        //QTextCodec::setCodecForLocale(QTextCodec::codecForName("GBK"));
        ui->ComboDevices->setStyle(QStyleFactory::create("Windows"));
        // ch:枚举子网内所有设备 | en:Enumerate all devices within subnet
        memset(&m_stDevList, 0, sizeof(MV_CC_DEVICE_INFO_LIST));
        int nRet = CMvCamera::EnumDevices(MV_GIGE_DEVICE | MV_USB_DEVICE, &m_stDevList);
        if (MV_OK != nRet)
        {
            return;
        }

        // ch:将值加入到信息列表框中并显示出来 | en:Add value to the information list box and display
        for (unsigned int i = 0; i < m_stDevList.nDeviceNum; i++)
        {

            MV_CC_DEVICE_INFO* pDeviceInfo = m_stDevList.pDeviceInfo[i];
            if (NULL == pDeviceInfo)
            {
                continue;
            }
            char strUserName[256] = {0};
            if (pDeviceInfo->nTLayerType == MV_GIGE_DEVICE)
            {
                int nIp1 = ((m_stDevList.pDeviceInfo[i]->SpecialInfo.stGigEInfo.nCurrentIp & 0xff000000) >> 24);
                int nIp2 = ((m_stDevList.pDeviceInfo[i]->SpecialInfo.stGigEInfo.nCurrentIp & 0x00ff0000) >> 16);
                int nIp3 = ((m_stDevList.pDeviceInfo[i]->SpecialInfo.stGigEInfo.nCurrentIp & 0x0000ff00) >> 8);
                int nIp4 = (m_stDevList.pDeviceInfo[i]->SpecialInfo.stGigEInfo.nCurrentIp & 0x000000ff);

                if (strcmp("", (char*)pDeviceInfo->SpecialInfo.stGigEInfo.chUserDefinedName) != 0)
                {
                    snprintf(strUserName, 256, "[%d]GigE:   %s (%s) (%d.%d.%d.%d)", i, pDeviceInfo->SpecialInfo.stGigEInfo.chUserDefinedName,
                             pDeviceInfo->SpecialInfo.stGigEInfo.chSerialNumber, nIp1, nIp2, nIp3, nIp4);
                }
                else
                {
                    snprintf(strUserName, 256, "[%d]GigE:   %s (%s) (%d.%d.%d.%d)", i, pDeviceInfo->SpecialInfo.stGigEInfo.chModelName,
                             pDeviceInfo->SpecialInfo.stGigEInfo.chSerialNumber, nIp1, nIp2, nIp3, nIp4);
                }
            }
            else if (pDeviceInfo->nTLayerType == MV_USB_DEVICE)
            {
                if (strcmp("", (char*)pDeviceInfo->SpecialInfo.stUsb3VInfo.chUserDefinedName) != 0)
                {
                    snprintf(strUserName, 256, "[%d]UsbV3:  %s (%s)", i, pDeviceInfo->SpecialInfo.stUsb3VInfo.chUserDefinedName,
                             pDeviceInfo->SpecialInfo.stUsb3VInfo.chSerialNumber);
                }
                else
                {
                    snprintf(strUserName, 256, "[%d]UsbV3:  %s (%s)", i, pDeviceInfo->SpecialInfo.stUsb3VInfo.chModelName,
                             pDeviceInfo->SpecialInfo.stUsb3VInfo.chSerialNumber);
                }
            }
            else
            {
                ShowErrorMsg("Unknown device enumerated", 0);
            }
            ui->ComboDevices->addItem(QString::fromLocal8Bit(strUserName));
        }

        if (0 == m_stDevList.nDeviceNum)
        {
            ShowErrorMsg("No device", 0);
            return;
        }
        ui->ComboDevices->setCurrentIndex(0);

        // 同时打开两个相机
        for (int i = 0; i < 2 && i < m_stDevList.nDeviceNum; i++) {
            if (i < m_vecCameras.size() && m_vecCameras[i]) continue;

            CMvCamera* pCamera = new CMvCamera;
            if (pCamera->Open(m_stDevList.pDeviceInfo[i]) == MV_OK) {
                if (i >= m_vecCameras.size()) {
                    m_vecCameras.resize(i + 1);
                    m_vecGrabbingStatus.resize(i + 1, false);
                }
                m_vecCameras[i] = pCamera;
                pCamera->SetEnumValue("AcquisitionMode", MV_ACQ_MODE_CONTINUOUS);
                pCamera->SetEnumValue("TriggerMode", MV_TRIGGER_MODE_OFF);
                // 设置自动曝光模式为连续自动曝光
                pCamera->SetEnumValue("ExposureAuto", 2);  // 2表示连续自动曝光
                pCamera->SetEnumValue("BalanceWhiteAuto", 1);  // 1表示连续自动白平衡
                //pCamera->SetEnumValue("BalanceColorTempMode", 1);  // 1表示连续自动白平衡
                // pCamera->SetFloatValue("ExposureTime", 10000);

                // 绑定对应处理实例的回调
                if (i == 0) {
                    pCamera->RegisterImageCallBack(&BusinessProcess::ImageCallBack, wideCamera);
                } else {
                    pCamera->RegisterImageCallBack(&BusinessProcess::ImageCallBack, narrowCamera);
                }
            }
        }
        if (!m_vecCameras.empty() && m_vecCameras[0]) {
            m_nCurrentDisplayIndex = 0;
            m_pCurrentCamera = m_vecCameras[0]; // 初始化当前显示相机
        }
        for (size_t i = 0; i < m_vecCameras.size(); i++) {
            if (m_vecCameras[i] && !m_vecGrabbingStatus[i]) {
                m_vecCameras[i]->StartGrabbing();
                m_vecGrabbingStatus[i] = true;
            }
        }
        updateStatusIndicators();
        UpdateUI();
    });
    connect(ui->bnClose, &QPushButton::clicked, this, [=]() {
        for (size_t i = 0; i < m_vecCameras.size(); i++) {
            if (m_vecCameras[i] && m_vecGrabbingStatus[i]) {
                m_vecCameras[i]->StopGrabbing();
                m_vecGrabbingStatus[i] = false;
            }
            UpdateUI();
            m_vecCameras[i]->Close();
            delete m_vecCameras[i];
            m_vecCameras[i] = nullptr;
        }
        ui->label->clear();
        updateStatusIndicators();
        UpdateUI();
    });

    // 下拉框切换回调
    connect(ui->ComboDevices, QOverload<int>::of(&QComboBox::currentIndexChanged),this, [=](int deviceIndex) { // deviceIndex 是设备列表中的索引
                // 逻辑相机索引：0 对应第一个设备，1 对应第二个设备
                int logicalCameraIndex = deviceIndex < 2 ? deviceIndex : -1; // 确保不超过逻辑相机数量
                if (logicalCameraIndex >= 0) {
                    m_nCurrentDisplayIndex = logicalCameraIndex;
                }
            });

    // 设置参数按钮
    connect(ui->bnSetParam, &QPushButton::clicked, this, [=]() {
        int currentIndex = m_nCurrentDisplayIndex;
        if (currentIndex < 0 || currentIndex >= m_vecCameras.size() || !m_vecCameras[currentIndex]) {
            ShowErrorMsg("No camera selected or camera not opened", 0);
            return;
        }

        CMvCamera* pCurrentCamera = m_vecCameras[currentIndex];
        // float gainValue = ui->tbGain->text().toFloat();

        // int nRet = pCurrentCamera->SetFloatValue("Gain", gainValue);
        // if (MV_OK != nRet) {
        //     ShowErrorMsg("Set Gain Fail", nRet);
        // }
        pCurrentCamera->SetEnumValue("ExposureAuto", 0);

        int nRet = pCurrentCamera->SetFloatValue("ExposureTime", ui->tbGain->text().toFloat());
        if (MV_OK != nRet)
        {
            ShowErrorMsg("Set Exposure Time Fail", nRet);
        }
    });

    memset(&m_stDevList, 0, sizeof(MV_CC_DEVICE_INFO_LIST));
    m_bGrabbing = false;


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
    for (size_t i = 0; i < m_vecCameras.size(); i++) {
        if (m_vecCameras[i]) {
            m_vecCameras[i]->StopGrabbing();
            m_vecCameras[i]->Close();
            delete m_vecCameras[i];
        }
    }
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

void MainWindow::start() {
    ui->ComboDevices->clear();
    //QTextCodec::setCodecForLocale(QTextCodec::codecForName("GBK"));
    ui->ComboDevices->setStyle(QStyleFactory::create("Windows"));
    // ch:枚举子网内所有设备 | en:Enumerate all devices within subnet
    memset(&m_stDevList, 0, sizeof(MV_CC_DEVICE_INFO_LIST));
    int nRet = CMvCamera::EnumDevices(MV_GIGE_DEVICE | MV_USB_DEVICE, &m_stDevList);
    if (MV_OK != nRet)
    {
        return;
    }

    // ch:将值加入到信息列表框中并显示出来 | en:Add value to the information list box and display
    for (unsigned int i = 0; i < m_stDevList.nDeviceNum; i++)
    {

        MV_CC_DEVICE_INFO* pDeviceInfo = m_stDevList.pDeviceInfo[i];
        if (NULL == pDeviceInfo)
        {
            continue;
        }
        char strUserName[256] = {0};
        if (pDeviceInfo->nTLayerType == MV_GIGE_DEVICE)
        {
            int nIp1 = ((m_stDevList.pDeviceInfo[i]->SpecialInfo.stGigEInfo.nCurrentIp & 0xff000000) >> 24);
            int nIp2 = ((m_stDevList.pDeviceInfo[i]->SpecialInfo.stGigEInfo.nCurrentIp & 0x00ff0000) >> 16);
            int nIp3 = ((m_stDevList.pDeviceInfo[i]->SpecialInfo.stGigEInfo.nCurrentIp & 0x0000ff00) >> 8);
            int nIp4 = (m_stDevList.pDeviceInfo[i]->SpecialInfo.stGigEInfo.nCurrentIp & 0x000000ff);

            if (strcmp("", (char*)pDeviceInfo->SpecialInfo.stGigEInfo.chUserDefinedName) != 0)
            {
                snprintf(strUserName, 256, "[%d]GigE:   %s (%s) (%d.%d.%d.%d)", i, pDeviceInfo->SpecialInfo.stGigEInfo.chUserDefinedName,
                         pDeviceInfo->SpecialInfo.stGigEInfo.chSerialNumber, nIp1, nIp2, nIp3, nIp4);
            }
            else
            {
                snprintf(strUserName, 256, "[%d]GigE:   %s (%s) (%d.%d.%d.%d)", i, pDeviceInfo->SpecialInfo.stGigEInfo.chModelName,
                         pDeviceInfo->SpecialInfo.stGigEInfo.chSerialNumber, nIp1, nIp2, nIp3, nIp4);
            }
        }
        else if (pDeviceInfo->nTLayerType == MV_USB_DEVICE)
        {
            if (strcmp("", (char*)pDeviceInfo->SpecialInfo.stUsb3VInfo.chUserDefinedName) != 0)
            {
                snprintf(strUserName, 256, "[%d]UsbV3:  %s (%s)", i, pDeviceInfo->SpecialInfo.stUsb3VInfo.chUserDefinedName,
                         pDeviceInfo->SpecialInfo.stUsb3VInfo.chSerialNumber);
            }
            else
            {
                snprintf(strUserName, 256, "[%d]UsbV3:  %s (%s)", i, pDeviceInfo->SpecialInfo.stUsb3VInfo.chModelName,
                         pDeviceInfo->SpecialInfo.stUsb3VInfo.chSerialNumber);
            }
        }
        else
        {
            ShowErrorMsg("Unknown device enumerated", 0);
        }
        ui->ComboDevices->addItem(QString::fromLocal8Bit(strUserName));
    }

    if (0 == m_stDevList.nDeviceNum)
    {
        ShowErrorMsg("No device", 0);
        return;
    }
    ui->ComboDevices->setCurrentIndex(0);

    // 同时打开两个相机
    for (int i = 0; i < 2 && i < m_stDevList.nDeviceNum; i++) {
        if (i < m_vecCameras.size() && m_vecCameras[i]) continue;

        CMvCamera* pCamera = new CMvCamera;
        if (pCamera->Open(m_stDevList.pDeviceInfo[i]) == MV_OK) {
            if (i >= m_vecCameras.size()) {
                m_vecCameras.resize(i + 1);
                m_vecGrabbingStatus.resize(i + 1, false);
            }
            m_vecCameras[i] = pCamera;
            pCamera->SetEnumValue("AcquisitionMode", MV_ACQ_MODE_CONTINUOUS);
            pCamera->SetEnumValue("TriggerMode", MV_TRIGGER_MODE_OFF);
            // 设置自动曝光模式为连续自动曝光
            pCamera->SetEnumValue("ExposureAuto", 0);  // 2表示连续自动曝光
            pCamera->SetEnumValue("BalanceWhiteAuto", 1);  // 1表示连续自动白平衡
            pCamera->SetEnumValue("BalanceColorTempMode", 1);  // 1表示连续自动白平衡
            pCamera->SetFloatValue("ExposureTime", 30000);

            // 绑定对应处理实例的回调
            if (i == 0) {
                pCamera->RegisterImageCallBack(&BusinessProcess::ImageCallBack, wideCamera);
            } else {
                pCamera->RegisterImageCallBack(&BusinessProcess::ImageCallBack, narrowCamera);
            }
        }
    }
    if (!m_vecCameras.empty() && m_vecCameras[0]) {
        m_nCurrentDisplayIndex = 0;
        m_pCurrentCamera = m_vecCameras[0]; // 初始化当前显示相机
    }
    for (size_t i = 0; i < m_vecCameras.size(); i++) {
        if (m_vecCameras[i] && !m_vecGrabbingStatus[i]) {
            m_vecCameras[i]->StartGrabbing();
            m_vecGrabbingStatus[i] = true;
        }
    }
    updateStatusIndicators();
    UpdateUI();
}


void MainWindow::setupSerialPort()
{
    try {
        int baud=230400;
        m_rs422Controller.openSerialPort("/dev/ttyUSB0",baud);
        // std::cout<<"波特率为："<<baud;
        m_serialRunning = true;
        m_serialThread = std::thread(&MainWindow::serialReadLoop, this);
        //qDebug() <<"串口线程启动";
    } catch (const std::exception& e) {
        throw std::runtime_error(std::string("串口初始化失败: ") + e.what());
    }
}


void MainWindow::serialReadLoop()
{
    while (m_serialRunning) {
        try {
            // 读取完整帧
            std::vector<uint8_t> frame = m_rs422Controller.receiveData(12);
            //printHexData(frame);
            if (frame.size() == 12) {
                processSerialCommand(frame);
               // qDebug() <<frame.size();
            }
            else{qWarning()<<"帧长度错误，实际收到："<<frame.size();}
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

    // 在UI线程执行按钮操作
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


// ch:显示错误信息 | en:Show error message
void MainWindow::ShowErrorMsg(QString csMessage, unsigned int nErrorNum)
{
    QString errorMsg = csMessage;
    if (nErrorNum != 0)
    {
        QString TempMsg;
        TempMsg.asprintf(": Error = %x: ", nErrorNum);
        errorMsg += TempMsg;
    }

    switch(nErrorNum)
    {
    case MV_E_HANDLE:           errorMsg += "Error or invalid handle ";                                         break;
    case MV_E_SUPPORT:          errorMsg += "Not supported function ";                                          break;
    case MV_E_BUFOVER:          errorMsg += "Cache is full ";                                                   break;
    case MV_E_CALLORDER:        errorMsg += "Function calling order error ";                                    break;
    case MV_E_PARAMETER:        errorMsg += "Incorrect parameter ";                                             break;
    case MV_E_RESOURCE:         errorMsg += "Applying resource failed ";                                        break;
    case MV_E_NODATA:           errorMsg += "No data ";                                                         break;
    case MV_E_PRECONDITION:     errorMsg += "Precondition error, or running environment changed ";              break;
    case MV_E_VERSION:          errorMsg += "Version mismatches ";                                              break;
    case MV_E_NOENOUGH_BUF:     errorMsg += "Insufficient memory ";                                             break;
    case MV_E_ABNORMAL_IMAGE:   errorMsg += "Abnormal image, maybe incomplete image because of lost packet ";   break;
    case MV_E_UNKNOW:           errorMsg += "Unknown error ";                                                   break;
    case MV_E_GC_GENERIC:       errorMsg += "General error ";                                                   break;
    case MV_E_GC_ACCESS:        errorMsg += "Node accessing condition error ";                                  break;
    case MV_E_ACCESS_DENIED:	errorMsg += "No permission ";                                                   break;
    case MV_E_BUSY:             errorMsg += "Device is busy, or network disconnected ";                         break;
    case MV_E_NETER:            errorMsg += "Network error ";                                                   break;
    }

    QMessageBox::information(NULL, "PROMPT", errorMsg);
}

void MainWindow::UpdateUI() {
    // 判断是否有至少一个相机已打开（非空）
    bool bAnyCameraOpened = false;
    for (auto camera : m_vecCameras) {
        if (camera != nullptr) {
            bAnyCameraOpened = true;
            break;
        }
    }

    bool bGrabbing = false;
    if (bAnyCameraOpened) {
        // 判断是否有相机正在采集
        for (size_t i = 0; i < m_vecGrabbingStatus.size(); i++) {
            if (m_vecGrabbingStatus[i]) {
                bGrabbing = true;
                break;
            }
        }
    }
    // 按钮使能逻辑基于是否有相机打开，而非当前显示相机
    ui->bnOpen->setEnabled(!bAnyCameraOpened); // 无相机打开时允许打开
    ui->bnClose->setEnabled(bAnyCameraOpened); // 有相机打开时允许关闭

    bool enable = bAnyCameraOpened;
    // ui->bnContinuesMode->setEnabled(enable);
    // ui->bnTriggerMode->setEnabled(enable);
    ui->ComboDevices->setEnabled(enable);
}

void MainWindow::showImage(const cv::Mat& frame, int cameraIndex)
{
    if (cameraIndex == m_nCurrentDisplayIndex) {
        // 保存原始图像尺寸
        m_imageSize = QSize(frame.cols, frame.rows);
        m_labelSize = ui->label->size();

        QImage QmyImage = QImage((const unsigned char*)(frame.data),frame.cols, frame.rows,QImage::Format_RGB888);

        // 计算缩放后的图像
        QPixmap pixmap = QPixmap::fromImage(QmyImage);
        QPixmap scaledPixmap = pixmap.scaled(ui->label->size(), Qt::KeepAspectRatio,Qt::SmoothTransformation);

        // 计算变换矩阵
        m_imageTransform.reset();
        qreal scaleX = static_cast<qreal>(scaledPixmap.width()) / pixmap.width();
        qreal scaleY = static_cast<qreal>(scaledPixmap.height()) / pixmap.height();
        m_imageTransform.scale(scaleX, scaleY);

        // 应用变换并显示
        ui->label->setPixmap(scaledPixmap);
    }
}
void MainWindow::rtsp(const cv::Mat& resized,int cameraIndex)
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
    // 主窗口样式
    setStyleSheet(R"(
        /* ==================== 主窗口样式 ==================== */
        QMainWindow {
            background-color: #F5F5F5;  /* 浅灰色背景 */
            color: #333333;            /* 深灰色文本 */
            font-family: "Segoe UI", "Microsoft YaHei";
            border: 1px solid #E0E0E0; /* 添加细微边框 */
        }

        /* ==================== 分组框样式 ==================== */
        QGroupBox {
            border: 1px solid #D0D0D0;  /* 浅灰色边框 */
            border-radius: 8px;
            margin-top: 15px;
            padding-top: 20px;
            color: #444444;            /* 深灰色标题 */
            font-weight: bold;
            background-color: #FFFFFF;  /* 纯白背景 */
        }

        QGroupBox::title {
            subcontrol-origin: margin;
            left: 10px;
            padding: 0 5px;
            background-color: transparent;
        }

        /* ==================== 按钮样式 ==================== */
        QPushButton {
            background-color: #FFFFFF;  /* 白色背景 */
            color: #333333;            /* 深灰色文本 */
            border: 1px solid #D0D0D0;  /* 浅灰色边框 */
            border-radius: 4px;
            padding: 8px 12px;
            min-width: 100px;
            min-height: 32px;
            font-size: 12px;
        }

        QPushButton:hover {
            background-color: #F0F0F0;  /* 悬停时轻微变暗 */
            border: 1px solid #C0C0C0;
        }

        QPushButton:pressed {
            background-color: #E0E0E0;  /* 按压效果 */
        }

        QPushButton:checked {
            background-color: #1E88E5;  /* Material Blue 600 */
            color: white;
        }

        QPushButton:disabled {
            color: #A0A0A0;           /* 灰色文本表示禁用 */
            background-color: #F0F0F0;
        }
        bnOpenVideo {
            background-color: #FF9800;  /* 橙色 */
            color: white;
            font-weight: bold;
        }

        bnOpenVideo:hover {
            background-color: #F57C00;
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
            selection-background-color: #1E88E5;  /* 选中项使用品牌蓝色 */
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
            background-color: #FFFFFF;  /* 白色背景更好展示图像 */
            border: 1px solid #D0D0D0;
            border-radius: 4px;
        }

        /* ==================== 状态栏样式 ==================== */
 /* 状态栏主样式 */
        QStatusBar {
            background-color: #FFFFFF;  /* 纯白背景 */
            color: #555555;             /* 深灰色文字 */
            border-top: 1px solid #E0E0E0; /* 浅灰色上边框 */
            font-size: 11px;
        }

        /* 版本标签样式 */
        QLabel#VersionLabel {
            color: #333333;             /* 更深灰色 */
            padding-left: 10px;
            border-right: 1px solid #E0E0E0; /* 右侧分隔线 */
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
        #modeStatusLed {
            background-color: %2;
        }
    )";

    // 根据当前状态设置指示灯颜色
    bool cameraActive = !m_vecCameras.empty() && m_vecCameras[0];
    ui->statusBar->setStyleSheet(ledStyle
                                     .arg(cameraActive ? "#4CAF50" : "#F44336")  // 绿色/红色
                                     );
}

void MainWindow::setupButtonIcons()
{
    // 创建图标（实际项目中应使用资源文件）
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
    ui->bnOpen->setIcon(createIcon(QColor(76, 175, 80))); // 绿色
    ui->bnClose->setIcon(createIcon(QColor(244, 67, 54))); // 红色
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


    // 初始状态
    m_cameraActive = false;
    updateStatusIndicators();
}
void MainWindow::updateStatusIndicators()
{
    // 检查是否有活动的相机
    m_cameraActive = !m_vecCameras.empty() && m_vecCameras[0] != nullptr;

    QString ledStyle = R"(
        #camStatusLed {
            background-color: %1;
        }
    )";

    // 设置指示灯颜色
    ui->statusBar->setStyleSheet(ui->statusBar->styleSheet() + ledStyle
                                                                   .arg(m_cameraActive ? "#4CAF50" : "#F44336")  // 绿色表示活动，红色表示非活动
                                                                   );
}
void MainWindow::setupStatusBar()
{
    QStatusBar* statusBar = this->statusBar();

    // 左侧区域 - 版本信息
    QLabel* versionLabel = new QLabel(this);
    versionLabel->setObjectName("VersionLabel");
    versionLabel->setText(QString("版本: v%1").arg(QApplication::applicationVersion()));
    statusBar->addPermanentWidget(versionLabel, 1); // 可伸缩空间


    // 右侧区域 - 版权信息
    QLabel* copyrightLabel = new QLabel(this);
    copyrightLabel->setObjectName("CopyrightLabel");
    copyrightLabel->setText(QString("© 2024-%1 电子科技大学 moemil实验室").arg(QDate::currentDate().year()));
    statusBar->addPermanentWidget(copyrightLabel, 1);
}

