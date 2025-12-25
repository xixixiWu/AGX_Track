#include <iostream>
#include <vector>
#include <Eigen/Dense>
#include <opencv2/opencv.hpp>

// 包含项目头文件
#include "dataType.h"
#include "kalmanFilter.h"
#include "STrack.h"
#include "BYTETracker.h"

int main() {
    std::cout << "项目头文件包含测试" << std::endl;
    
    // 测试 Eigen 是否工作
    DETECTBOX box;
    box << 0, 0, 100, 100;
    std::cout << "DETECTBOX 大小: " << box.size() << std::endl;
    
    // 测试 OpenCV 是否工作
    cv::Mat image = cv::Mat::zeros(480, 640, CV_8UC3);
    std::cout << "OpenCV 图像尺寸: " << image.cols << "x" << image.rows << std::endl;
    
    std::cout << "所有头文件包含测试通过！" << std::endl;
    return 0;
}
