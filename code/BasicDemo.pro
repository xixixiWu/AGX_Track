#-------------------------------------------------
#
# Project created by QtCreator 2024-10-24T09:44:38
#
#-------------------------------------------------

QT += core gui widgets

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets
TRANSLATIONS = BasicDemo_zh_EN.ts


TARGET = Demo
TEMPLATE = app

# The following define makes your compiler emit warnings if you use
# any feature of Qt which has been marked as deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
# Based on Qt5 development.
DEFINES += QT_DEPRECATED_WARNINGS

# You can also make your code fail to compile if you use deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

DEFINES += QT_DEPRECATED_WARNINGS
# 通用相机接口
DEFINES += USE_OPENCV_CAMERA


SOURCES += $$PWD/light.cpp \
           $$PWD/main.cpp \
           $$PWD/mainwindow.cpp \
           $$PWD/yolov10_tensorrt.cpp \
           $$PWD/mybusinessprocess.cpp \
           $$PWD/BYTETracker.cpp \
           $$PWD/kalmanFilter.cpp \
           $$PWD/STrack.cpp \
           $$PWD/utils.cpp \
           $$PWD/lapjv.cpp\
           $$PWD/GalaxyCamera.cpp


HEADERS += $$PWD/RS422Control.h \
           $$PWD/PelcoDControl.h \
           $$PWD/light.h \
           $$PWD/mainwindow.h \
           $$PWD/yolov10_tensorrt.h \
           $$PWD/mybusinessprocess.h \
           $$PWD/BYTETracker.h \
           $$PWD/kalmanFilter.h \
           $$PWD/STrack.h \
           $$PWD/dataType.h \
           $$PWD/lapjv.h\
           $$PWD/GalaxyCamera.h
FORMS += mainwindow.ui

# OpenCV 路径
INCLUDEPATH += /usr/local/include/opencv4
LIBS += -L/usr/local/lib \
     -lopencv_core \
     -lopencv_imgproc \
     -lopencv_highgui \
     -lopencv_imgcodecs \
     -lopencv_videoio

# CUDA 路径
INCLUDEPATH += /usr/local/cuda-11.4/targets/aarch64-linux/include
LIBS += -L/usr/local/cuda-11.4/targets/aarch64-linux/lib \
     -lcudart \
     -lcublas \
     -lcurand

# TensorRT 路径
INCLUDEPATH += /usr/include/aarch64-linux-gnu
LIBS += -L/usr/lib/aarch64-linux-gnu \
    -lnvinfer \
    -lnvinfer_plugin \
    -lnvonnxparser

# Eigen3 路径
INCLUDEPATH += /usr/include/eigen3
DEFINES += EIGEN_MPL2_ONLY


# 大恒相机SDK路径
INCLUDEPATH += /home/moemil/208AGX3.0/env/Galaxy_Linux-arm64_Gige-U3_2.4.2507.8231/Galaxy_camera/inc
LIBS += -L/home/moemil/208AGX3.0/env/Galaxy_Linux-arm64_Gige-U3_2.4.2507.8231/Galaxy_camera/lib/armv8
LIBS += -lgxiapi -llog4cplus_gx

# 其他通用库路径
INCLUDEPATH += ../../../../include/

RESOURCES += resource.qrc

# ARM64 特定设置
#QMAKE_CXXFLAGS += -march=armv8-a -mtune=cortex-a72
#QMAKE_CXXFLAGS += -std=c++17
#QMAKE_CXXFLAGS += -O2
# ARM64 特定设置
QMAKE_CXXFLAGS += -march=armv8-a -mtune=cortex-a72
QMAKE_CXXFLAGS += -std=gnu++17  # 改为 gnu++17
QMAKE_CXXFLAGS += -O2
QMAKE_CXXFLAGS += -D_GLIBCXX_USE_CXX11_ABI=1

# 调试信息
CONFIG += debug
CONFIG -= silent

# 生成map文件，便于调试
QMAKE_LFLAGS += -Wl,-Map=Demo.map

