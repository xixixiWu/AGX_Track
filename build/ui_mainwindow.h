/********************************************************************************
** Form generated from reading UI file 'mainwindow.ui'
**
** Created by: Qt User Interface Compiler version 6.7.0
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_MAINWINDOW_H
#define UI_MAINWINDOW_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_MainWindow
{
public:
    QWidget *centralWidget;
    QHBoxLayout *mainLayout;
    QLabel *label;
    QVBoxLayout *controlPanelLayout;
    QGroupBox *deviceGroupBox;
    QVBoxLayout *deviceLayout;
    QComboBox *ComboDevices;
    QHBoxLayout *deviceButtonsLayout;
    QPushButton *bnOpen;
    QPushButton *bnClose;
    QGroupBox *modeGroupBox;
    QVBoxLayout *modeLayout;
    QRadioButton *detectButton;
    QRadioButton *trackingButton;
    QLineEdit *tbGain;
    QPushButton *bnSetParam;
    QPushButton *bnOpenVideo;
    QSpacerItem *verticalSpacer;
    QStatusBar *statusBar;

    void setupUi(QMainWindow *MainWindow)
    {
        if (MainWindow->objectName().isEmpty())
            MainWindow->setObjectName("MainWindow");
        MainWindow->resize(1000, 700);
        centralWidget = new QWidget(MainWindow);
        centralWidget->setObjectName("centralWidget");
        mainLayout = new QHBoxLayout(centralWidget);
        mainLayout->setObjectName("mainLayout");
        label = new QLabel(centralWidget);
        label->setObjectName("label");
        QSizePolicy sizePolicy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Expanding);
        sizePolicy.setHorizontalStretch(7);
        sizePolicy.setVerticalStretch(0);
        sizePolicy.setHeightForWidth(label->sizePolicy().hasHeightForWidth());
        label->setSizePolicy(sizePolicy);

        mainLayout->addWidget(label);

        controlPanelLayout = new QVBoxLayout();
        controlPanelLayout->setSpacing(15);
        controlPanelLayout->setObjectName("controlPanelLayout");
        controlPanelLayout->setContentsMargins(10, 10, 10, 10);
        deviceGroupBox = new QGroupBox(centralWidget);
        deviceGroupBox->setObjectName("deviceGroupBox");
        deviceLayout = new QVBoxLayout(deviceGroupBox);
        deviceLayout->setSpacing(10);
        deviceLayout->setObjectName("deviceLayout");
        deviceLayout->setContentsMargins(10, 20, 10, 10);
        ComboDevices = new QComboBox(deviceGroupBox);
        ComboDevices->setObjectName("ComboDevices");

        deviceLayout->addWidget(ComboDevices);

        deviceButtonsLayout = new QHBoxLayout();
        deviceButtonsLayout->setObjectName("deviceButtonsLayout");
        bnOpen = new QPushButton(deviceGroupBox);
        bnOpen->setObjectName("bnOpen");
        bnOpen->setIconSize(QSize(16, 16));

        deviceButtonsLayout->addWidget(bnOpen);

        bnClose = new QPushButton(deviceGroupBox);
        bnClose->setObjectName("bnClose");
        bnClose->setEnabled(false);
        bnClose->setIconSize(QSize(16, 16));

        deviceButtonsLayout->addWidget(bnClose);


        deviceLayout->addLayout(deviceButtonsLayout);


        controlPanelLayout->addWidget(deviceGroupBox);

        modeGroupBox = new QGroupBox(centralWidget);
        modeGroupBox->setObjectName("modeGroupBox");
        modeLayout = new QVBoxLayout(modeGroupBox);
        modeLayout->setSpacing(8);
        modeLayout->setObjectName("modeLayout");
        modeLayout->setContentsMargins(10, 20, 10, 10);
        detectButton = new QRadioButton(modeGroupBox);
        detectButton->setObjectName("detectButton");
        detectButton->setIconSize(QSize(16, 16));

        modeLayout->addWidget(detectButton);

        trackingButton = new QRadioButton(modeGroupBox);
        trackingButton->setObjectName("trackingButton");
        trackingButton->setIconSize(QSize(16, 16));

        modeLayout->addWidget(trackingButton);


        controlPanelLayout->addWidget(modeGroupBox);

        tbGain = new QLineEdit(centralWidget);
        tbGain->setObjectName("tbGain");

        controlPanelLayout->addWidget(tbGain);

        bnSetParam = new QPushButton(centralWidget);
        bnSetParam->setObjectName("bnSetParam");

        controlPanelLayout->addWidget(bnSetParam);

        bnOpenVideo = new QPushButton(centralWidget);
        bnOpenVideo->setObjectName("bnOpenVideo");

        controlPanelLayout->addWidget(bnOpenVideo);

        verticalSpacer = new QSpacerItem(20, 40, QSizePolicy::Policy::Minimum, QSizePolicy::Policy::Expanding);

        controlPanelLayout->addItem(verticalSpacer);


        mainLayout->addLayout(controlPanelLayout);

        MainWindow->setCentralWidget(centralWidget);
        statusBar = new QStatusBar(MainWindow);
        statusBar->setObjectName("statusBar");
        statusBar->setSizeGripEnabled(false);
        MainWindow->setStatusBar(statusBar);
        QWidget::setTabOrder(ComboDevices, bnOpen);
        QWidget::setTabOrder(bnOpen, bnClose);
        QWidget::setTabOrder(bnClose, detectButton);
        QWidget::setTabOrder(detectButton, trackingButton);

        retranslateUi(MainWindow);

        QMetaObject::connectSlotsByName(MainWindow);
    } // setupUi

    void retranslateUi(QMainWindow *MainWindow)
    {
        MainWindow->setWindowTitle(QCoreApplication::translate("MainWindow", "\345\244\215\346\235\202\347\216\257\345\242\203\344\270\213XXXX\345\244\232\347\233\256\346\240\207\346\243\200\346\265\213\350\267\237\350\270\252\347\263\273\347\273\237", nullptr));
        label->setText(QString());
        deviceGroupBox->setTitle(QCoreApplication::translate("MainWindow", "\350\256\276\345\244\207\346\216\247\345\210\266", nullptr));
        bnOpen->setText(QCoreApplication::translate("MainWindow", "\346\211\223\345\274\200\350\256\276\345\244\207", nullptr));
        bnClose->setText(QCoreApplication::translate("MainWindow", "\345\205\263\351\227\255\350\256\276\345\244\207", nullptr));
        modeGroupBox->setTitle(QCoreApplication::translate("MainWindow", "\345\267\245\344\275\234\346\250\241\345\274\217", nullptr));
        detectButton->setText(QCoreApplication::translate("MainWindow", "\346\243\200\346\265\213\346\250\241\345\274\217", nullptr));
        trackingButton->setText(QCoreApplication::translate("MainWindow", "\350\267\237\350\270\252\346\250\241\345\274\217", nullptr));
        bnSetParam->setText(QCoreApplication::translate("MainWindow", "\350\256\276\347\275\256\346\233\235\345\205\211\346\227\266\351\227\264", nullptr));
        bnOpenVideo->setText(QCoreApplication::translate("MainWindow", "\346\211\223\345\274\200\350\247\206\351\242\221", nullptr));
    } // retranslateUi

};

namespace Ui {
    class MainWindow: public Ui_MainWindow {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_MAINWINDOW_H
