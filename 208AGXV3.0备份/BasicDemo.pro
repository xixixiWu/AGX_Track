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


SOURCES += \
        main.cpp \
        mainwindow.cpp \
        MvCamera.cpp \
        yolov10_tensorrt.cpp \
        mybuisnessprocess.cpp \
        BYTETracker.cpp \
        kalmanFilter.cpp \
        STrack.cpp \
        utils.cpp \
        lapjv.cpp

HEADERS += \
        RS422Control.h \
        PelcoDControl.h \
        mainwindow.h \
        MvCamera.h \
        yolov10_tensorrt.h \
        mybusinessprocess.h \
        BYTETracker.h \
        kalmanFilter.h \
        STrack.h \
        dataType.h \
        lapjv.h

FORMS += \
        mainwindow.ui

#opencv路径
INCLUDEPATH +=/usr/local/include/opencv4
LIBS += -L/usr/local/lib \
     -lopencv_core \
     -lopencv_imgproc \
     -lopencv_highgui \
     -lopencv_imgcodecs \
     -lopencv_cudaarithm \
     -lopencv_cudafilters \
     -lopencv_cudawarping \
     -lopencv_videoio

#cuda路径
INCLUDEPATH += /usr/local/cuda/include
LIBS += -L/usr/local/cuda/lib64 \
     -lcudart \
     -lcublas \
     -lcurand

#tensorrt路径
INCLUDEPATH += /usr/lib/aarch64-linux-gnu/include
LIBS+= -L/usr/lib/aarch64-linux-gnu \
    -lnvinfer \
    -lnvinfer_plugin \
    -lcudnn \
    -lnvonnxparser


INCLUDEPATH += ../../../../include/
INCLUDEPATH +=/opt/MVS/include
INCLUDEPATH +=/usr/include/eigen3

LIBS += -L../../../..//bin -L../../../../lib/aarch64/ -lMvCameraControl
LIBS += -L /opt/MVS/bin -L/opt/MVS/lib/aarch64/ -lMvCameraControl

RESOURCES += \
    resource.qrc
