// GalaxyCamera.cpp
#include "GalaxyCamera.h"
#include <chrono>
#include <thread>
#include <cstring>
#include <arpa/inet.h>  // 用于IP地址转换

// 静态成员初始化
bool CGalaxyCamera::s_bLibraryInitialized = false;

CGalaxyCamera::CGalaxyCamera()
    : m_hDevice(nullptr)
    , m_hOfflineCallback(nullptr)
    , m_hFeatureCallback(nullptr)
    , m_bDeviceOpened(false)
    , m_bStreaming(false)
{
    InitializeLibrary();
}

CGalaxyCamera::~CGalaxyCamera()
{
    // 如果设备还在采集，先停止
    if (m_bStreaming) {
        StopAcquisition();
    }

    // 如果设备已打开，先关闭
    if (m_bDeviceOpened) {
        CloseDevice();
    }

    // 清理库
    CleanupLibrary();
}

//============== 静态函数实现 ==============

const char* CGalaxyCamera::GetSDKVersion()
{
    static char version[64] = {0};
    GXGetLibraryVersion(version, sizeof(version));
    return version;
}

bool CGalaxyCamera::EnumDevices(std::vector<GX_DEVICE_BASE_INFO>& deviceList, uint32_t timeout)
{
    if (!InitializeLibrary()) {
        return false;
    }

    uint32_t deviceCount = 0;
    GX_STATUS status = GXUpdateDeviceList(&deviceCount, timeout);
    if (status != GX_STATUS_SUCCESS || deviceCount == 0) {
        return false;
    }

    // 分配设备信息数组
    GX_DEVICE_BASE_INFO* pDeviceInfo = new GX_DEVICE_BASE_INFO[deviceCount];
    status = GXGetAllDeviceBaseInfo(pDeviceInfo, &deviceCount);
    if (status == GX_STATUS_SUCCESS) {
        deviceList.clear();
        deviceList.reserve(deviceCount);
        for (uint32_t i = 0; i < deviceCount; i++) {
            deviceList.push_back(pDeviceInfo[i]);
        }
    }

    delete[] pDeviceInfo;
    return status == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::EnumDevicesEx(uint64_t deviceType, std::vector<GX_DEVICE_BASE_INFO>& deviceList, uint32_t timeout)
{
    if (!InitializeLibrary()) {
        return false;
    }

    // 获取所有设备
    std::vector<GX_DEVICE_BASE_INFO> allDevices;
    if (!EnumDevices(allDevices, timeout)) {
        return false;
    }

    // 过滤特定类型的设备
    deviceList.clear();
    for (const auto& device : allDevices) {
        if (deviceType == 0 || device.deviceClass == deviceType) {
            deviceList.push_back(device);
        }
    }

    return !deviceList.empty();
}

bool CGalaxyCamera::IsDeviceAccessible(const GX_DEVICE_BASE_INFO& deviceInfo)
{
    // 尝试打开设备来判断是否可达
    GX_OPEN_PARAM openParam;
    openParam.accessMode = GX_ACCESS_EXCLUSIVE;
    openParam.openMode = GX_OPEN_SN;
    openParam.pszContent = const_cast<char*>(deviceInfo.szSN);

    GX_DEV_HANDLE hDevice = nullptr;
    GX_STATUS status = GXOpenDevice(&openParam, &hDevice);

    if (status == GX_STATUS_SUCCESS) {
        GXCloseDevice(hDevice);
        return true;
    }

    return false;
}

//============== 设备控制函数实现 ==============

bool CGalaxyCamera::OpenDeviceByIndex(uint32_t index)
{
    if (m_bDeviceOpened) {
        // 设备已经打开
        return false;
    }

    if (!InitializeLibrary()) {
        return false;
    }

    // 获取设备列表
    std::vector<GX_DEVICE_BASE_INFO> devices;
    if (!EnumDevices(devices)) {
        return false;
    }

    if (index >= devices.size()) {
        return false;
    }

    // 通过序列号打开设备
    GX_OPEN_PARAM openParam;
    openParam.accessMode = GX_ACCESS_EXCLUSIVE;
    openParam.openMode = GX_OPEN_SN;
    openParam.pszContent = const_cast<char*>(devices[index].szSN);

    GX_STATUS status = GXOpenDevice(&openParam, &m_hDevice);
    if (status == GX_STATUS_SUCCESS) {
        m_bDeviceOpened = true;

        // 设置设备事件回调（用于检测设备离线）
        status = GXRegisterDeviceOfflineCallback(m_hDevice, nullptr, nullptr, &m_hOfflineCallback);
        if (status != GX_STATUS_SUCCESS) {
            // 注册回调失败，但设备仍然打开成功
        }
    }

    return status == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::OpenDevice(const GX_OPEN_PARAM& openParam)
{
    if (m_bDeviceOpened) {
        return false;
    }

    if (!InitializeLibrary()) {
        return false;
    }

    GX_STATUS status = GXOpenDevice(&openParam, &m_hDevice);
    if (status == GX_STATUS_SUCCESS) {
        m_bDeviceOpened = true;

        // 设置设备事件回调
        status = GXRegisterDeviceOfflineCallback(m_hDevice, nullptr, nullptr, &m_hOfflineCallback);
    }

    return status == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::CloseDevice()
{
    if (!m_bDeviceOpened || !m_hDevice) {
        return false;
    }

    // 注销所有回调
    if (m_hOfflineCallback) {
        GXUnregisterDeviceOfflineCallback(m_hDevice, m_hOfflineCallback);
        m_hOfflineCallback = nullptr;
    }

    if (m_hFeatureCallback) {
        GXUnregisterFeatureCallbackByString(m_hDevice, m_hFeatureCallback);
        m_hFeatureCallback = nullptr;
    }

    // 停止采集
    if (m_bStreaming) {
        StopAcquisition();
    }

    // 关闭设备
    GX_STATUS status = GXCloseDevice(m_hDevice);
    if (status == GX_STATUS_SUCCESS) {
        m_hDevice = nullptr;
        m_bDeviceOpened = false;
    }

    return status == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::IsDeviceConnected()
{
    if (!m_bDeviceOpened || !m_hDevice) {
        return false;
    }

    // 大恒SDK没有直接的连接状态查询函数
    // 可以通过尝试获取一个简单参数来判断设备是否在线
    int64_t value = 0;
    return GetIntValue("Width", &value);
}

//============== 数据流控制实现 ==============

bool CGalaxyCamera::StartAcquisition()
{
    if (!m_bDeviceOpened || !m_hDevice) {
        return false;
    }

    GX_STATUS status = GXStreamOn(m_hDevice);
    if (status == GX_STATUS_SUCCESS) {
        m_bStreaming = true;
    }

    return status == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::StopAcquisition()
{
    if (!m_bStreaming || !m_hDevice) {
        return false;
    }

    GX_STATUS status = GXStreamOff(m_hDevice);
    if (status == GX_STATUS_SUCCESS) {
        m_bStreaming = false;
    }

    return status == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::RegisterImageCallBack(GXCaptureCallBack callback, void* userParam)
{
    if (!m_bDeviceOpened || !m_hDevice) {
        return false;
    }

    // 注销之前的回调（如果有）
    GXUnregisterCaptureCallback(m_hDevice);

    // 注册新的回调
    GX_STATUS status = GXRegisterCaptureCallback(m_hDevice, userParam, callback);
    return status == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::UnregisterImageCallBack()
{
    if (!m_bDeviceOpened || !m_hDevice) {
        return false;
    }

    GX_STATUS status = GXUnregisterCaptureCallback(m_hDevice);
    return status == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::GetImageBuffer(PGX_FRAME_BUFFER* ppFrameBuffer, uint32_t timeout)
{
    if (!m_bDeviceOpened || !m_hDevice) {
        return false;
    }

    GX_STATUS status = GXDQGetFrame(m_hDevice, ppFrameBuffer, timeout);
    return status == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::QBuf(PGX_FRAME_BUFFER pFrameBuffer)
{
    if (!m_bDeviceOpened || !m_hDevice || !pFrameBuffer) {
        return false;
    }

    GX_STATUS status = GXDQBuf(m_hDevice, pFrameBuffer);
    return status == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::FlushQueue()
{
    if (!m_bDeviceOpened || !m_hDevice) {
        return false;
    }

    GX_STATUS status = GXFlushQueue(m_hDevice);
    return status == GX_STATUS_SUCCESS;
}

//============== 参数访问函数实现 ==============

bool CGalaxyCamera::GetDeviceInfo(GX_DEVICE_INFO* deviceInfo)
{
    if (!m_bDeviceOpened || !m_hDevice || !deviceInfo) {
        return false;
    }

    GX_STATUS status = GXGetDeviceInfo(m_hDevice, deviceInfo);
    return status == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::GetIntValue(const char* featureName, int64_t* value)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName || !value) {
        return false;
    }

    return GXGetInt(m_hDevice, featureName, value) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::GetIntValue(const char* featureName, GX_INT_VALUE* intValue)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName || !intValue) {
        return false;
    }

    return GXGetIntRange(m_hDevice, featureName,
                         &intValue->nMin,
                         &intValue->nMax,
                         &intValue->nInc) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::SetIntValue(const char* featureName, int64_t value)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName) {
        return false;
    }

    return GXSetInt(m_hDevice, featureName, value) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::GetFloatValue(const char* featureName, double* value)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName || !value) {
        return false;
    }

    return GXGetFloat(m_hDevice, featureName, value) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::GetFloatValue(const char* featureName, GX_FLOAT_VALUE* floatValue)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName || !floatValue) {
        return false;
    }

    return GXGetFloatRange(m_hDevice, featureName,
                          &floatValue->dMin,
                          &floatValue->dMax,
                          &floatValue->dInc) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::SetFloatValue(const char* featureName, double value)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName) {
        return false;
    }

    return GXSetFloat(m_hDevice, featureName, value) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::GetEnumValue(const char* featureName, int64_t* value)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName || !value) {
        return false;
    }

    return GXGetEnum(m_hDevice, featureName, value) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::GetEnumValue(const char* featureName, GX_ENUM_VALUE* enumValue)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName || !enumValue) {
        return false;
    }

    // 获取枚举条目数量
    GX_STATUS status = GXGetEnumEntryNums(m_hDevice, featureName, &enumValue->nCount);
    if (status != GX_STATUS_SUCCESS) {
        return false;
    }

    // 分配内存存储枚举条目
    if (enumValue->entries) {
        delete[] enumValue->entries;
    }
    enumValue->entries = new GX_ENUM_ENTRY[enumValue->nCount];

    // 获取所有枚举条目
    size_t bufferSize = enumValue->nCount * sizeof(GX_ENUM_ENTRY);
    return GXGetEnumDescription(m_hDevice, featureName,
                               enumValue->entries,
                               &bufferSize) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::SetEnumValue(const char* featureName, int64_t value)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName) {
        return false;
    }

    return GXSetEnum(m_hDevice, featureName, value) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::SetEnumValueByString(const char* featureName, const char* stringValue)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName || !stringValue) {
        return false;
    }

    // 首先通过字符串获取枚举值
    int64_t enumValue = 0;
    GX_STATUS status = GXGetEnumValueByString(m_hDevice, featureName,
                                             stringValue, &enumValue);
    if (status != GX_STATUS_SUCCESS) {
        return false;
    }

    // 设置枚举值
    return SetEnumValue(featureName, enumValue);
}

bool CGalaxyCamera::GetBoolValue(const char* featureName, bool* value)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName || !value) {
        return false;
    }

    bool8_t boolValue = 0;
    GX_STATUS status = GXGetBool(m_hDevice, featureName, &boolValue);
    if (status == GX_STATUS_SUCCESS) {
        *value = (boolValue != 0);
        return true;
    }

    return false;
}

bool CGalaxyCamera::SetBoolValue(const char* featureName, bool value)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName) {
        return false;
    }

    bool8_t boolValue = value ? 1 : 0;
    return GXSetBool(m_hDevice, featureName, boolValue) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::GetStringValue(const char* featureName, std::string& value)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName) {
        return false;
    }

    char buffer[256] = {0};
    size_t bufferSize = sizeof(buffer);
    GX_STATUS status = GXGetString(m_hDevice, featureName, buffer, &bufferSize);
    if (status == GX_STATUS_SUCCESS) {
        value = buffer;
        return true;
    }

    return false;
}

bool CGalaxyCamera::GetStringValue(const char* featureName, GX_STRING_VALUE* stringValue)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName || !stringValue) {
        return false;
    }

    // 获取字符串长度
    size_t stringLength = 0;
    GX_STATUS status = GXGetStringLength(m_hDevice, featureName, &stringLength);
    if (status != GX_STATUS_SUCCESS) {
        return false;
    }

    stringValue->nLength = static_cast<int32_t>(stringLength);
    return true;
}

bool CGalaxyCamera::SetStringValue(const char* featureName, const char* stringValue)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName || !stringValue) {
        return false;
    }

    return GXSetString(m_hDevice, featureName, stringValue) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::CommandExecute(const char* featureName)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName) {
        return false;
    }

    return GXExecuteCommand(m_hDevice, featureName) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::GetOptimalPacketSize(uint32_t* packetSize)
{
    if (!m_bDeviceOpened || !m_hDevice || !packetSize) {
        return false;
    }

    // 对于GigE设备，获取最优包大小
    int64_t packetSizeValue = 0;
    if (GetIntValue("GevSCPSPacketSize", &packetSizeValue)) {
        *packetSize = static_cast<uint32_t>(packetSizeValue);
        return true;
    }

    return false;
}

//============== 图像处理功能实现 ==============

bool CGalaxyCamera::ConvertPixelFormat(void* inputBuffer, void* outputBuffer,
                                     GX_PIXEL_FORMAT_ENTRY inputFormat, GX_PIXEL_FORMAT_ENTRY outputFormat,
                                     uint32_t width, uint32_t height, bool flip)
{
    if (!inputBuffer || !outputBuffer || width == 0 || height == 0) {
        return false;
    }

    VxInt32 dxStatus = DX_OK;

    // 创建图像处理参数
    DX_PIXEL_CONVERT_PARAM convertParam;
    convertParam.nWidth = width;
    convertParam.nHeight = height;
    convertParam.eDstPixelFormat = static_cast<DX_PIXEL_FORMAT_ENTRY>(outputFormat);
    convertParam.eSrcPixelFormat = static_cast<DX_PIXEL_FORMAT_ENTRY>(inputFormat);
    convertParam.pSrcBuffer = inputBuffer;
    convertParam.pDstBuffer = outputBuffer;
    convertParam.nSrcBufferSize = 0;  // 0表示自动计算
    convertParam.nDstBufferSize = 0;  // 0表示自动计算
    convertParam.eBayerType = DX_BAYER_BG;  // 默认值
    convertParam.eFlipMode = flip ? DX_FLIP_MODE_UD : DX_FLIP_MODE_NONE;

    // 执行像素格式转换
    dxStatus = DxPixelConvert(&convertParam);

    return dxStatus == DX_OK;
}

bool CGalaxyCamera::SaveImageToFile(const char* filename, void* imageBuffer,
                                  uint32_t width, uint32_t height, GX_PIXEL_FORMAT_ENTRY format)
{
    if (!filename || !imageBuffer || width == 0 || height == 0) {
        return false;
    }

    // 这里需要根据实际情况实现图像保存
    // 大恒SDK通常需要先将图像转换为标准格式，然后使用第三方库保存
    // 例如，可以使用OpenCV来保存图像

    // 注意：这里只是框架，实际实现需要根据具体需求
    // 返回false表示功能未实现
    return false;
}

bool CGalaxyCamera::Raw8ToRgb24(void* rawBuffer, void* rgbBuffer, uint32_t width, uint32_t height,
                              DX_BAYER_CONVERT_TYPE convertType, DX_PIXEL_COLOR_FILTER bayerType,
                              bool flip, DX_RGB_CHANNEL_ORDER channelOrder)
{
    if (!rawBuffer || !rgbBuffer || width == 0 || height == 0) {
        return false;
    }

    VxInt32 dxStatus = DX_OK;

    // 计算缓冲区大小
    size_t rawBufferSize = width * height;
    size_t rgbBufferSize = width * height * 3;

    // 设置Raw转RGB参数
    DX_RAW2RGB_PARAM raw2RgbParam;
    raw2RgbParam.nWidth = width;
    raw2RgbParam.nHeight = height;
    raw2RgbParam.eBayerType = bayerType;
    raw2RgbParam.eConvertType = convertType;
    raw2RgbParam.eFlipMode = flip ? DX_FLIP_MODE_UD : DX_FLIP_MODE_NONE;
    raw2RgbParam.eChannelOrder = channelOrder;

    // 执行Raw8到RGB24转换
    dxStatus = DxRaw8toRgb24Ex(static_cast<unsigned char*>(rawBuffer),
                              static_cast<unsigned char*>(rgbBuffer),
                              rawBufferSize, rgbBufferSize, &raw2RgbParam);

    return dxStatus == DX_OK;
}

bool CGalaxyCamera::Raw16ToRgb24(void* rawBuffer, void* rgbBuffer, uint32_t width, uint32_t height,
                               DX_ACTUAL_BITS actualBits, DX_BAYER_CONVERT_TYPE convertType,
                               DX_PIXEL_COLOR_FILTER bayerType, bool flip)
{
    if (!rawBuffer || !rgbBuffer || width == 0 || height == 0) {
        return false;
    }

    VxInt32 dxStatus = DX_OK;

    // 计算缓冲区大小
    size_t rawBufferSize = width * height * 2;  // 16位 = 2字节每像素
    size_t rgbBufferSize = width * height * 3;

    // 设置Raw转RGB参数
    DX_RAW2RGB_PARAM raw2RgbParam;
    raw2RgbParam.nWidth = width;
    raw2RgbParam.nHeight = height;
    raw2RgbParam.eBayerType = bayerType;
    raw2RgbParam.eConvertType = convertType;
    raw2RgbParam.eFlipMode = flip ? DX_FLIP_MODE_UD : DX_FLIP_MODE_NONE;
    raw2RgbParam.eChannelOrder = DX_ORDER_RGB;  // 默认RGB顺序

    // 执行Raw16到RGB24转换
    dxStatus = DxRaw16toRgb24Ex(static_cast<unsigned char*>(rawBuffer),
                               static_cast<unsigned char*>(rgbBuffer),
                               rawBufferSize, rgbBufferSize, actualBits, &raw2RgbParam);

    return dxStatus == DX_OK;
}

//============== 高级功能实现 ==============

bool CGalaxyCamera::RegisterDeviceOfflineCallback(GXDeviceOfflineCallBack callback, void* userParam)
{
    if (!m_bDeviceOpened || !m_hDevice) {
        return false;
    }

    // 注销之前的回调（如果有）
    if (m_hOfflineCallback) {
        GXUnregisterDeviceOfflineCallback(m_hDevice, m_hOfflineCallback);
    }

    // 注册新的回调
    GX_STATUS status = GXRegisterDeviceOfflineCallback(m_hDevice, userParam, callback, &m_hOfflineCallback);
    return status == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::UnregisterDeviceOfflineCallback()
{
    if (!m_bDeviceOpened || !m_hDevice || !m_hOfflineCallback) {
        return false;
    }

    GX_STATUS status = GXUnregisterDeviceOfflineCallback(m_hDevice, m_hOfflineCallback);
    if (status == GX_STATUS_SUCCESS) {
        m_hOfflineCallback = nullptr;
        return true;
    }

    return false;
}

bool CGalaxyCamera::RegisterFeatureCallback(const char* featureName, GXFeatureCallBackByString callback, void* userParam)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName || !callback) {
        return false;
    }

    // 注销之前的回调（如果有）
    if (m_hFeatureCallback) {
        GXUnregisterFeatureCallbackByString(m_hDevice, m_hFeatureCallback);
    }

    // 注册新的回调
    GX_STATUS status = GXRegisterFeatureCallbackByString(m_hDevice, featureName,
                                                        userParam, callback,
                                                        &m_hFeatureCallback);
    return status == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::UnregisterFeatureCallback(const char* featureName)
{
    if (!m_bDeviceOpened || !m_hDevice || !featureName || !m_hFeatureCallback) {
        return false;
    }

    GX_STATUS status = GXUnregisterFeatureCallbackByString(m_hDevice, m_hFeatureCallback);
    if (status == GX_STATUS_SUCCESS) {
        m_hFeatureCallback = nullptr;
        return true;
    }

    return false;
}

bool CGalaxyCamera::ExportConfigFile(const char* filePath)
{
    if (!m_bDeviceOpened || !m_hDevice || !filePath) {
        return false;
    }

    return GXExportConfigFile(m_hDevice, const_cast<char*>(filePath)) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::ImportConfigFile(const char* filePath, bool verify)
{
    if (!m_bDeviceOpened || !m_hDevice || !filePath) {
        return false;
    }

    GX_STATUS status = GXImportConfigFile(m_hDevice, const_cast<char*>(filePath),
                                         verify ? GX_VERIFY_ON : GX_VERIFY_OFF);
    return status == GX_STATUS_SUCCESS;
}

//============== 网络相机专用功能实现 ==============

bool CGalaxyCamera::ForceIp(const char* macAddress, const char* ip, const char* subnetMask, const char* gateway)
{
    if (!macAddress || !ip) {
        return false;
    }

    // 转换MAC地址格式
    uint8_t macBytes[6] = {0};
    if (sscanf(macAddress, "%02hhx:%02hhx:%02hhx:%02hhx:%02hhx:%02hhx",
              &macBytes[0], &macBytes[1], &macBytes[2],
              &macBytes[3], &macBytes[4], &macBytes[5]) != 6) {
        return false;
    }

    // 注意：大恒SDK的强制IP功能可能需要使用特定的API
    // 这里只是一个框架，需要根据实际SDK版本调整
    // 通常大恒的强制IP功能在特定的工具中实现，而不是在常规API中

    return false;
}

bool CGalaxyCamera::SetIpConfig(GX_IP_CONFIGURE_MODE mode)
{
    if (!m_bDeviceOpened || !m_hDevice) {
        return false;
    }

    return GXSetIpConfig(m_hDevice, mode) == GX_STATUS_SUCCESS;
}

bool CGalaxyCamera::GetDevicePersistentIp(std::string& ip, std::string& subnetMask, std::string& gateway)
{
    if (!m_bDeviceOpened || !m_hDevice) {
        return false;
    }

    char ipBuffer[16] = {0};
    char maskBuffer[16] = {0};
    char gatewayBuffer[16] = {0};

    GX_STATUS status = GXGetDevicePersistentIp(m_hDevice, ipBuffer, maskBuffer, gatewayBuffer);
    if (status == GX_STATUS_SUCCESS) {
        ip = ipBuffer;
        subnetMask = maskBuffer;
        gateway = gatewayBuffer;
        return true;
    }

    return false;
}

bool CGalaxyCamera::SetDevicePersistentIp(const char* ip, const char* subnetMask, const char* gateway)
{
    if (!m_bDeviceOpened || !m_hDevice || !ip) {
        return false;
    }

    const char* mask = subnetMask ? subnetMask : "255.255.255.0";
    const char* gw = gateway ? gateway : "";

    return GXSetDevicePersistentIp(m_hDevice, const_cast<char*>(ip),
                                  const_cast<char*>(mask),
                                  const_cast<char*>(gw)) == GX_STATUS_SUCCESS;
}

//============== 私有方法实现 ==============

bool CGalaxyCamera::InitializeLibrary()
{
    if (s_bLibraryInitialized) {
        return true;
    }

    GX_STATUS status = GXInitLib();
    if (status == GX_STATUS_SUCCESS) {
        s_bLibraryInitialized = true;
        return true;
    }

    return false;
}

void CGalaxyCamera::CleanupLibrary()
{
    if (s_bLibraryInitialized) {
        GXCloseLib();
        s_bLibraryInitialized = false;
    }
}
