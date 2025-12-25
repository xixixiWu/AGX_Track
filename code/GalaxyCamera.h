// GalaxyCamera.h
#ifndef _GALAXY_CAMERA_H_
#define _GALAXY_CAMERA_H_

#include <vector>
#include <string>
#include "GxIAPI.h"          // 核心控制API
#include "DxImageProc.h"     // 图像处理API

class CGalaxyCamera
{
public:
    CGalaxyCamera();
    ~CGalaxyCamera();

    //============== 静态函数 (对应海康的静态方法) ==============

    // ch:获取SDK版本号 | en:Get SDK Version
    static const char* GetSDKVersion();

    // ch:枚举所有设备 | en:Enumerate all devices
    // 注意：大恒需要先调用GXInitLib()，这里封装在类内部管理
    static bool EnumDevices(std::vector<GX_DEVICE_BASE_INFO>& deviceList, uint32_t timeout = 1000);

    // ch:枚举特定类型设备 | en:Enumerate specific type devices
    static bool EnumDevicesEx(uint64_t deviceType, std::vector<GX_DEVICE_BASE_INFO>& deviceList, uint32_t timeout = 1000);

    // ch:判断设备是否可达 | en:Is the device accessible
    // 注意：大恒SDK没有直接对应的函数，通常通过打开设备来判断
    static bool IsDeviceAccessible(const GX_DEVICE_BASE_INFO& deviceInfo);

    //============== 设备控制函数 ==============

    // ch:打开设备 (通过索引) | en:Open Device by index
    bool OpenDeviceByIndex(uint32_t index);

    // ch:打开设备 (通过SN、IP等) | en:Open Device by SN, IP, etc.
    bool OpenDevice(const GX_OPEN_PARAM& openParam);

    // ch:关闭设备 | en:Close Device
    bool CloseDevice();

    // ch:判断相机是否处于连接状态 | en:Is The Device Connected
    bool IsDeviceConnected();

    //============== 数据流控制 ==============

    // ch:开始采集 | en:Start Acquisition
    bool StartAcquisition();

    // ch:停止采集 | en:Stop Acquisition
    bool StopAcquisition();

    // ch:注册图像数据回调 | en:Register Image Data CallBack
    // 注意：大恒的回调函数签名与海康不同
    bool RegisterImageCallBack(GXCaptureCallBack callback, void* userParam = nullptr);

    // ch:注销图像数据回调 | en:Unregister Image Data CallBack
    bool UnregisterImageCallBack();

    // ch:主动获取一帧图像数据 (零拷贝) | en:Get one frame initiatively (zero-copy)
    bool GetImageBuffer(PGX_FRAME_BUFFER* ppFrameBuffer, uint32_t timeout);

    // ch:放回图像缓存到SDK | en:Return image buffer to SDK
    bool QBuf(PGX_FRAME_BUFFER pFrameBuffer);

    // ch:清空采集队列 | en:Flush acquisition queue
    bool FlushQueue();

    //============== 参数访问 (最常用) ==============

    // ch:获取设备信息 | en:Get device information
    bool GetDeviceInfo(GX_DEVICE_INFO* deviceInfo);

    // ch:获取Int型参数 | en:Get Int type parameters
    bool GetIntValue(const char* featureName, int64_t* value);
    bool GetIntValue(const char* featureName, GX_INT_VALUE* intValue);

    // ch:设置Int型参数 | en:Set Int type parameters
    bool SetIntValue(const char* featureName, int64_t value);

    // ch:获取Float型参数 | en:Get Float type parameters
    bool GetFloatValue(const char* featureName, double* value);
    bool GetFloatValue(const char* featureName, GX_FLOAT_VALUE* floatValue);

    // ch:设置Float型参数 | en:Set Float type parameters
    bool SetFloatValue(const char* featureName, double value);

    // ch:获取Enum型参数 | en:Get Enum type parameters
    bool GetEnumValue(const char* featureName, int64_t* value);
    bool GetEnumValue(const char* featureName, GX_ENUM_VALUE* enumValue);

    // ch:设置Enum型参数 (数值) | en:Set Enum type parameters (numeric)
    bool SetEnumValue(const char* featureName, int64_t value);

    // ch:设置Enum型参数 (字符串) | en:Set Enum type parameters (string)
    bool SetEnumValueByString(const char* featureName, const char* stringValue);

    // ch:获取Bool型参数 | en:Get Bool type parameters
    bool GetBoolValue(const char* featureName, bool* value);

    // ch:设置Bool型参数 | en:Set Bool type parameters
    bool SetBoolValue(const char* featureName, bool value);

    // ch:获取String型参数 | en:Get String type parameters
    bool GetStringValue(const char* featureName, std::string& value);
    bool GetStringValue(const char* featureName, GX_STRING_VALUE* stringValue);

    // ch:设置String型参数 | en:Set String type parameters
    bool SetStringValue(const char* featureName, const char* stringValue);

    // ch:执行命令 | en:Execute Command
    bool CommandExecute(const char* featureName);

    // ch:获取最优包大小 (仅GigE) | en:Get optimal packet size (GigE only)
    bool GetOptimalPacketSize(uint32_t* packetSize);

    //============== 图像处理功能 ==============

    // ch:像素格式转换 (使用图像处理库) | en:Pixel format conversion
    bool ConvertPixelFormat(void* inputBuffer, void* outputBuffer,
                          GX_PIXEL_FORMAT_ENTRY inputFormat, GX_PIXEL_FORMAT_ENTRY outputFormat,
                          uint32_t width, uint32_t height, bool flip = false);

    // ch:保存图像 | en:Save image
    // 注意：需要根据实际情况实现，这里提供基础框架
    bool SaveImageToFile(const char* filename, void* imageBuffer,
                        uint32_t width, uint32_t height, GX_PIXEL_FORMAT_ENTRY format);

    // ch:Raw8转RGB24 | en:Raw8 to RGB24
    bool Raw8ToRgb24(void* rawBuffer, void* rgbBuffer, uint32_t width, uint32_t height,
                    DX_BAYER_CONVERT_TYPE convertType, DX_PIXEL_COLOR_FILTER bayerType,
                    bool flip = false, DX_RGB_CHANNEL_ORDER channelOrder = DX_ORDER_RGB);

    // ch:Raw16转RGB24 | en:Raw16 to RGB24
    bool Raw16ToRgb24(void* rawBuffer, void* rgbBuffer, uint32_t width, uint32_t height,
                     DX_ACTUAL_BITS actualBits, DX_BAYER_CONVERT_TYPE convertType,
                     DX_PIXEL_COLOR_FILTER bayerType, bool flip = false);

    //============== 高级功能 ==============

    // ch:注册设备离线回调 | en:Register device offline callback
    bool RegisterDeviceOfflineCallback(GXDeviceOfflineCallBack callback, void* userParam = nullptr);

    // ch:注销设备离线回调 | en:Unregister device offline callback
    bool UnregisterDeviceOfflineCallback();

    // ch:注册属性更新回调 | en:Register feature update callback
    bool RegisterFeatureCallback(const char* featureName, GXFeatureCallBackByString callback, void* userParam = nullptr);

    // ch:注销属性更新回调 | en:Unregister feature update callback
    bool UnregisterFeatureCallback(const char* featureName);

    // ch:导出配置文件 | en:Export config file
    bool ExportConfigFile(const char* filePath);

    // ch:导入配置文件 | en:Import config file
    bool ImportConfigFile(const char* filePath, bool verify = false);

    //============== 网络相机专用 ==============

    // ch:强制IP (仅GigE) | en:Force IP (GigE only)
    static bool ForceIp(const char* macAddress, const char* ip, const char* subnetMask, const char* gateway);

    // ch:配置IP方式 | en:IP configuration method
    bool SetIpConfig(GX_IP_CONFIGURE_MODE mode);

    // ch:获取设备永久IP | en:Get device persistent IP
    bool GetDevicePersistentIp(std::string& ip, std::string& subnetMask, std::string& gateway);

    // ch:设置设备永久IP | en:Set device persistent IP
    bool SetDevicePersistentIp(const char* ip, const char* subnetMask, const char* gateway);

private:
    // 私有成员
    GX_DEV_HANDLE m_hDevice;                // 设备句柄
    GX_EVENT_CALLBACK_HANDLE m_hOfflineCallback; // 离线回调句柄
    GX_FEATURE_CALLBACK_BY_STRING_HANDLE m_hFeatureCallback; // 属性回调句柄

    bool m_bDeviceOpened;                   // 设备是否已打开
    bool m_bStreaming;                      // 是否正在采集

    // 静态库初始化标志
    static bool s_bLibraryInitialized;

    // 私有方法
    bool InitializeLibrary();
    void CleanupLibrary();

    // 禁用拷贝构造和赋值
    CGalaxyCamera(const CGalaxyCamera&) = delete;
    CGalaxyCamera& operator=(const CGalaxyCamera&) = delete;
};

#endif // _GALAXY_CAMERA_H_
