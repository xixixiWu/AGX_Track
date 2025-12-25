#ifndef RS422CONTROLLER_H
#define RS422CONTROLLER_H

#include <iostream>
#include <vector>
#include <stdexcept>
#include <string>
#include <cstdint>
#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#include <cstring>
#include <mutex>
#include <chrono>
#include <thread>
//   |--------|------|-------|-------|-------|-------|--------|
//   |  0x50  | 0x60 | 0x11  | 0x08  | 0xA1  | 0x01  | 0x01   |  0x00  | 0x00  |  0x00  | 0x00  | 0XAF |  X1倍
//   |  0x50  | 0x60 | 0x11  | 0x08  | 0xA1  | 0x01  | 0x02   |  0x00  | 0x00  |  0x00  | 0x00  | 0XAF |  X2倍
//echo -n -e '\x50\x60\x11\x08\xA1\x01\x02\x00\x00\x00\x00\xAF' > /dev/ttyUSB0


class RS422Controller {
private:
    int fd; // 串口文件描述符
    std::mutex mutex_;

    // 计算校验和（地址 + cmd1 + cmd2 + data1 + data2）
    uint8_t calculateChecksum(const std::vector<uint8_t>& data) {
        uint8_t sum = 0;
        for (size_t i = 1; i < data.size(); ++i) { // 跳过同步字节
            sum += data[i];
        }
        return sum & 0xFF;
    }


public:
    RS422Controller() : fd(-1){}
    ~RS422Controller() { closeSerialPort(); }

    // 打开并配置串口
    void openSerialPort(const std::string& portName, int baudRate) {
        std::lock_guard<std::mutex> lock(mutex_);

        // 如果已经打开，先关闭
        if (fd >= 0) {
            close(fd);
        }

        // 打开串口设备（非阻塞模式）
        fd = open(portName.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
        if (fd < 0) {
            throw std::runtime_error("无法打开串口: " + portName + " - " + strerror(errno));
        }

        // 配置串口参数
        struct termios tty;
        memset(&tty, 0, sizeof(tty));

        // 获取当前配置
        if (tcgetattr(fd, &tty) != 0) {
            close(fd);
            fd = -1;
            throw std::runtime_error("获取串口属性失败: " + std::string(strerror(errno)));
        }

        // 设置波特率
        cfsetospeed(&tty, baudRate);
        cfsetispeed(&tty, baudRate);

        // 8位数据位，无校验位，1位停止位
        tty.c_cflag &= ~PARENB;   // 无奇偶校验
        tty.c_cflag &= ~CSTOPB;   // 1位停止位
        tty.c_cflag &= ~CSIZE;    // 清除数据位设置
        tty.c_cflag |= CS8;       // 8位数据位

        // 本地模式，使能接收
        tty.c_cflag |= (CLOCAL | CREAD);

        // 原始输入模式（禁用特殊处理）
        tty.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

        // 禁用软件流控
        tty.c_iflag &= ~(IXON | IXOFF | IXANY);

        // 原始输出模式
        tty.c_oflag &= ~OPOST;

        // 设置超时 - 在非规范模式下，读取将阻塞直到有数据或超时
        tty.c_cc[VMIN] = 0;      // 读取最小字符数
        tty.c_cc[VTIME] = 5;     // 超时时间（0.5秒）

        // 应用配置
        if (tcsetattr(fd, TCSANOW, &tty) != 0) {
            close(fd);
            fd = -1;
            throw std::runtime_error("设置串口属性失败: " + std::string(strerror(errno)));
        }

        // 清空输入输出缓冲区
        tcflush(fd, TCIOFLUSH);
    }

    // 关闭串口
    void closeSerialPort() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (fd >= 0) {
            close(fd);
            fd = -1;
        }
    }

    // 发送数据
    void sendData(const std::vector<uint8_t>& data) {
        if (fd < 0) {
            throw std::runtime_error("串口未打开");
        }

        std::lock_guard<std::mutex> lock(mutex_);
        ssize_t n = write(fd, data.data(), data.size());
        if (n < 0) {
            throw std::runtime_error("写入串口失败: " + std::string(strerror(errno)));
        } else if (static_cast<size_t>(n) != data.size()) {
            throw std::runtime_error("写入不完整，已写入 " + std::to_string(n) + "/" +
                                     std::to_string(data.size()) + " 字节");
        }
    }

    // 接收数据
    std::vector<uint8_t> receiveData(size_t expectedSize) {
        if (fd < 0) {
            throw std::runtime_error("串口未打开");
        }
        std::vector<uint8_t> buffer(expectedSize);
        size_t totalReceived = 0;
        while (totalReceived < expectedSize) {
            // 尝试读取数据
            std::lock_guard<std::mutex> lock(mutex_);
            ssize_t n = read(fd, buffer.data(), expectedSize);
            if (n < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    // 没有数据可读，短暂等待后重试
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    continue;
                } else {
                    throw std::runtime_error("读取串口失败: " + std::string(strerror(errno)));
                }
            } else if (n == 0) {
                // 文件结束（通常表示连接断开）
                throw std::runtime_error("串口连接已断开");
            }

            totalReceived += n;
        }
        return buffer;
    }


  void sendCommand(uint8_t address, uint8_t cmd1, uint8_t cmd2, uint8_t data1, uint8_t data2) {
        std::vector<uint8_t> command = {0xFF, address, cmd1, cmd2, data1, data2};
        command.push_back(calculateChecksum(command));
        sendData(command);
    }
    //------------------ 方向控制 ------------------
    void moveLeft(uint8_t address, uint8_t speed) {
        if (speed < 0x01 || speed > 0x3F) throw std::invalid_argument("Invalid speed");
        sendCommand(address, 0x00, 0x04, speed, 0x00);
    }

    void moveRight(uint8_t address, uint8_t speed) {
        if (speed < 0x01 || speed > 0x3F) throw std::invalid_argument("Invalid speed");
        sendCommand(address, 0x00, 0x02, speed, 0x00);
    }

    void moveUp(uint8_t address, uint8_t speed) {
        if (speed < 0x01 || speed > 0x3F) throw std::invalid_argument("Invalid speed");
        sendCommand(address, 0x00, 0x08, 0x00, speed);
    }

    void moveDown(uint8_t address, uint8_t speed) {
        if (speed < 0x01 || speed > 0x3F) throw std::invalid_argument("Invalid speed");
        sendCommand(address, 0x00, 0x10, 0x00, speed);
    }
    // void adjustCameraBasedOnTracker(RS422Controller& controller, uint8_t address,int currentX, int currentY, int targetX, int targetY) {
    //     // 计算 x 和 y 方向的偏差
    //     int diffX = targetX - currentX;  // 正数表示目标在右边，负数表示在左边
    //     int diffY = targetY - currentY;  // 正数表示目标在下边，负数表示在上边

    //     if (targetX == -1 && targetY == -1) {
    //         controller.stopMovement(address);
    //         return;
    //     }
    //     // 设置一个最小阈值，只有偏差超过该阈值才会开始转动
    //     //const int threshold = 100;

    //     // 速度计算：简单使用差值绝对值的一定比例，且限定在 1~0x3F 之间
    //     auto calcSpeed = [](int diff) -> uint8_t {
    //         int speed = std::min(std::max(std::abs(diff) / 2, 1), 0x3F);
    //         return static_cast<uint8_t>(speed);
    //     };

    //     uint8_t speedX = 0x02;
    //     uint8_t speedY = 0x02;
    //     // 根据水平和垂直偏差进行转动
    //     if (std::abs(diffX) > 100&& std::abs(diffY) > 100) {
    //         if (diffX > 0) {
    //             if (diffY > 0) {
    //                 controller.moveRightDown(address, speedX, speedY);
    //             } else {
    //                 controller.moveRightUp(address, speedX, speedY);
    //             }
    //         } else {
    //             if (diffY > 0) {
    //                 controller.moveLeftDown(address, speedX, speedY);
    //             } else {
    //                 controller.moveLeftUp(address, speedX, speedY);
    //             }
    //         }
    //     } else {
    //         // 如果水平方向偏差较小，则停止左右运动
    //         controller.stopMovement(address);
    //     }
    //     // 根据水平偏差进行左右转动
    //     if (std::abs(diffX) > 100) {
    //         //uint8_t speedX = calcSpeed(diffX);
    //         if (diffX > 0) {
    //             controller.moveRight(address, speedX);
    //         } else {
    //             controller.moveLeft(address, speedX);
    //         }
    //     }
    //     // 根据垂直偏差进行上下转动
    //     if (std::abs(diffY) > 100) {
    //         //uint8_t speedY = calcSpeed(diffY);
    //         if (diffY > 0) {
    //             controller.moveDown(address, speedY);
    //         } else {
    //             controller.moveUp(address, speedY);
    //         }
    //     }
    // }
};

#endif // RS422CONTROLLER_H
