//// light.cpp
//#include "light.h"
//#include <JetsonGPIO.h>
//#include <QDebug>
//#include <iostream>

//LightController::LightController(QObject *parent)
//    : QObject(parent)
//    , laserPin(13)          // 默认使用13号引脚
//    , initialized(false)
//    , lightState(false)
//{
//}

//LightController::~LightController()
//{
//    // 清理资源
//    if (initialized) {
//        try {
//            turnOff();  // 先关闭激光头
//            GPIO::cleanup();
//        } catch (...) {
//            // 忽略清理时的异常
//        }
//    }
//}

//bool LightController::initialize(int pin)
//{
//    if (initialized) {
//        qWarning() << "激光头控制器已经初始化";
//        return true;
//    }

//    try {
//        // 设置GPIO模式为BOARD（物理引脚编号）
//        GPIO::setmode(GPIO::BOARD);

//        // 设置激光头控制引脚为输出，初始状态为低电平（关闭）
//        laserPin = pin;
//        GPIO::setup(laserPin, GPIO::OUT, GPIO::LOW);

//        initialized = true;
//        lightState = false;

//        qDebug() << "激光头控制器初始化成功";
//        printConnectionInfo();

//        emit lightStatusChanged(false);
//        return true;

//    } catch (const std::exception& e) {
//        QString error = QString("激光头初始化失败: %1").arg(e.what());
//        qCritical() << error;
//        emit errorOccurred(error);
//        initialized = false;
//        return false;
//    }
//}

//void LightController::turnOn()
//{
//    if (!initialized) {
//        emit errorOccurred("激光头未初始化，请先调用initialize()");
//        return;
//    }

//    try {
//        GPIO::output(laserPin, GPIO::HIGH);
//        lightState = true;
//        qDebug() << "激光头已打开";
//        emit lightStatusChanged(true);

//    } catch (const std::exception& e) {
//        QString error = QString("打开激光头失败: %1").arg(e.what());
//        qCritical() << error;
//        emit errorOccurred(error);
//    }
//}

//void LightController::turnOff()
//{
//    if (!initialized) {
//        emit errorOccurred("激光头未初始化，请先调用initialize()");
//        return;
//    }

//    try {
//        GPIO::output(laserPin, GPIO::LOW);
//        lightState = false;
//        qDebug() << "激光头已关闭";
//        emit lightStatusChanged(false);

//    } catch (const std::exception& e) {
//        QString error = QString("关闭激光头失败: %1").arg(e.what());
//        qCritical() << error;
//        emit errorOccurred(error);
//    }
//}

//void LightController::setLight(bool on)
//{
//    if (on) {
//        turnOn();
//    } else {
//        turnOff();
//    }
//}

//bool LightController::isOn() const
//{
//    return lightState;
//}

//bool LightController::isInitialized() const
//{
//    return initialized;
//}

//void LightController::printConnectionInfo()
//{
//    std::cout << "================================================" << std::endl;
//    std::cout << "激光头传感器模块连接说明：" << std::endl;
//    std::cout << "------------------------------------------------" << std::endl;
//    std::cout << "根据商品描述：" << std::endl;
//    std::cout << "- 中间引脚(+) -> 3.3V电源(引脚1或17)" << std::endl;
//    std::cout << "- S(信号)     -> 引脚" << laserPin << " (GPIO控制)" << std::endl;
//    std::cout << "- -(负极)     -> GND(引脚6)" << std::endl;
//    std::cout << "================================================" << std::endl;

//    qDebug() << "控制引脚:" << laserPin;
//    qDebug() << "注意: 商品描述中'S是信号，无用不接'可能有误，按代码示例应连接信号引脚";
//}
