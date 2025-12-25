#include <iostream>
#include <vector>
#include <stdexcept>
#include <string>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include<fcntl.h>
#include<unistd.h>
#include<termios.h>
#include<cstring>

class PelcoDController {
private:
    int fd; //串口文件描述符
    const uint8_t SYNC_BYTE = 0xFF;

    // 计算校验和（地址 + cmd1 + cmd2 + data1 + data2）
    uint8_t calculateChecksum(const std::vector<uint8_t>& data) {
        uint8_t sum = 0;
        for (size_t i = 1; i < data.size(); ++i) { // 跳过同步字节
            sum += data[i];
        }
        return sum & 0xFF;
    }

    // 发送指令到串口
    void sendCommand(const std::vector<uint8_t>& command) {
        ssize_t n= write(fd,command.data(),command.size());
        if(n<0||static_cast<size_t>(n)!=command.size()){
            throw std::runtime_error("Incomplete write to serial port");
          }
    }

public:
    PelcoDController() : fd(-1) {}

    // 打开并配置串口
    void openSerialPort(const std::string& portName, int baudRate = B9600) {
        //linux下的串口设备名称
        fd=open(portName.c_str(),O_RDWR|O_NOCTTY|O_SYNC);
        if(fd<0)
        {
            throw std::runtime_error("Failed to open serial port:" + portName);
        }
        struct termios tty;
        memset(&tty,0,sizeof tty);
        if(tcgetattr(fd,&tty)!=0)
        {
            close(fd);
            throw std::runtime_error("Error from tcgetattr");
        }
        cfsetospeed(&tty,baudRate);
        cfsetispeed(&tty,baudRate);

        tty.c_cflag=(tty.c_cflag& ~CSIZE)|CS8;
        tty.c_cflag &= ~IGNBRK;
        tty.c_cflag=0;
        tty.c_oflag=0;
        tty.c_cc[VMIN]=0;
        tty.c_cc[VTIME]=5;

        tty.c_iflag&=~(IXON|IXOFF|IXANY);
        tty.c_cflag|=(CLOCAL|CREAD);
        tty.c_cflag&=~(PARENB|PARODD);
        tty.c_cflag&=~CSTOPB;
        tty.c_cflag&=~CRTSCTS;


        if(tcsetattr(fd,TCSANOW,&tty) !=0)
        {
            close(fd);
            throw std::runtime_error("Error from tcsetattr");
        }
    }

    // 关闭串口
    void closeSerialPort() {
        if (fd>=0) {
            close(fd);
            fd=-1;
        }
    }

    // 通用指令构造方法
    void sendPelcoCommand(uint8_t address, uint8_t cmd1, uint8_t cmd2, uint8_t data1, uint8_t data2) {
        std::vector<uint8_t> command = {SYNC_BYTE, address, cmd1, cmd2, data1, data2};
        command.push_back(calculateChecksum(command));
        sendCommand(command);
    }

    //------------------ 方向控制 ------------------
    void moveLeft(uint8_t address, uint8_t speed) {
        if (speed < 0x01 || speed > 0x3F) throw std::invalid_argument("Invalid speed");
        sendPelcoCommand(address, 0x00, 0x04, speed, 0x00);
    }

    void moveRight(uint8_t address, uint8_t speed) {
        if (speed < 0x01 || speed > 0x3F) throw std::invalid_argument("Invalid speed");
        sendPelcoCommand(address, 0x00, 0x02, speed, 0x00);
    }

    void moveUp(uint8_t address, uint8_t speed) {
        if (speed < 0x01 || speed > 0x3F) throw std::invalid_argument("Invalid speed");
        sendPelcoCommand(address, 0x00, 0x08, 0x00, speed);
    }

    void moveDown(uint8_t address, uint8_t speed) {
        if (speed < 0x01 || speed > 0x3F) throw std::invalid_argument("Invalid speed");
        sendPelcoCommand(address, 0x00, 0x10, 0x00, speed);
    }

    //------------------ 停止指令 ------------------
    void stopMovement(uint8_t address) {
        sendPelcoCommand(address, 0x00, 0x00, 0x00, 0x00);
    }
};

// 根据跟踪器返回的坐标差值调整转动方向和速度
// currentX, currentY：当前视野中心（例如图像中心）的坐标
// targetX, targetY：跟踪器返回的目标坐标
// speed 计算公式可以根据需要调整，下面仅为示例
void adjustCameraBasedOnTracker(PelcoDController& controller, uint8_t address,
                                int currentX, int currentY, int targetX, int targetY) {
    // 计算 x 和 y 方向的偏差
    int diffX = targetX - currentX;  // 正数表示目标在右边，负数表示在左边
    int diffY = targetY - currentY;  // 正数表示目标在下边，负数表示在上边

    // 设置一个最小阈值，只有偏差超过该阈值才会开始转动
    const int threshold = 10;
    
    // 速度计算：简单使用差值绝对值的一定比例，且限定在 1~0x3F 之间
    auto calcSpeed = [](int diff) -> uint8_t {
        int speed = std::min(std::max(std::abs(diff) / 2, 1), 0x3F);
        return static_cast<uint8_t>(speed);
    };

    // 根据水平偏差进行左右转动
    if (std::abs(diffX) > threshold) {
        uint8_t speedX = calcSpeed(diffX);
        if (diffX > 0) {
            std::cout << "Moving Right with speed: " << (int)speedX << std::endl;
            controller.moveRight(address, speedX);
        } else {
            std::cout << "Moving Left with speed: " << (int)speedX << std::endl;
            controller.moveLeft(address, speedX);
        }
    } else {
        // 如果水平方向偏差较小，则停止左右运动
        // 注：实际应用中可以只发送停止指令一次综合控制左右与上下
        controller.stopMovement(address);
    }

    // 根据垂直偏差进行上下转动
    if (std::abs(diffY) > threshold) {
        uint8_t speedY = calcSpeed(diffY);
        if (diffY > 0) {
            std::cout << "Moving Down with speed: " << (int)speedY << std::endl;
            controller.moveDown(address, speedY);
        } else {
            std::cout << "Moving Up with speed: " << (int)speedY << std::endl;
            controller.moveUp(address, speedY);
        }
    } else {
        controller.stopMovement(address);
    }
}

// 模拟跟踪器返回的坐标
int main() {
    PelcoDController controller;
    try {
        controller.openSerialPort("ttyUSB0");  // 打开端口

        // 假设当前视野中心为 (320, 240)
        int currentX = 320, currentY = 240;

        // 模拟跟踪器返回目标坐标（例如目标在右上角）
        int targetX = 600, targetY = 600;

        // 根据差值调整转动方向和速度
        adjustCameraBasedOnTracker(controller, 0x00, currentX, currentY, targetX, targetY);

        // 停顿一段时间，观察运动效果
        usleep(2000);

        // 停止运动
        controller.stopMovement(0x00);

        controller.closeSerialPort();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}
