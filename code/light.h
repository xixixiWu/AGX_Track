//// light.h
//#ifndef LIGHT_H
//#define LIGHT_H

//#include <QObject>

//class LightController : public QObject
//{
//    Q_OBJECT

//public:
//    explicit LightController(QObject *parent = nullptr);
//    ~LightController();

//    // 初始化激光头控制
//    bool initialize(int laserPin = 13);  // 默认使用13号引脚

//    // 控制函数 - 只有开启和关闭
//    void turnOn();
//    void turnOff();

//    // 状态查询
//    bool isOn() const;
//    bool isInitialized() const;

//public slots:
//    void setLight(bool on);  // 设置激光头状态

//signals:
//    void lightStatusChanged(bool isOn);
//    void errorOccurred(const QString& error);

//private:
//    int laserPin;           // 激光头控制引脚
//    bool initialized;       // 是否已初始化
//    bool lightState;        // 当前状态

//    // 硬件连接说明
//    void printConnectionInfo();
//};

//#endif // LIGHT_H
