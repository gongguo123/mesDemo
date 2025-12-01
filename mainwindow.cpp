#include "mainwindow.h"
#include "ui_mainwindow.h"

// main.cpp
#include "enhancedmesinterface.h"
#include <QApplication>
#include <QMainWindow>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>

class MainWindow : public QMainWindow
{

public:
    MainWindow(QWidget *parent = nullptr) : QMainWindow(parent)
    {
        setupUI();
        setupMES();
    }

private slots:
    void onUploadSuccess(const QString &message)
    {
        statusBar()->showMessage("上传成功: " + QDateTime::currentDateTime().toString(), 5000);
        m_statusLabel->setText("状态: 在线 - " + message);
        m_statusLabel->setStyleSheet("color: green;");
    }

    void onUploadFailed(const QString &error)
    {
        statusBar()->showMessage("上传失败: " + error, 5000);
        m_statusLabel->setText("状态: 离线 - " + error);
        m_statusLabel->setStyleSheet("color: red;");
    }

    void onNetworkStatusChanged(bool connected)
    {
        if (connected) {
            m_networkLabel->setText("网络: 已连接");
            m_networkLabel->setStyleSheet("color: green;");
        } else {
            m_networkLabel->setText("网络: 断开");
            m_networkLabel->setStyleSheet("color: red;");
        }
    }

    void onCacheStatusUpdated(const QJsonObject &stats)
    {
        m_cacheLabel->setText(QString("缓存: 待处理 %1 | 重试中 %2 | 总计 %3")
                             .arg(stats["pending"].toInt())
                             .arg(stats["retrying"].toInt())
                             .arg(stats["total"].toInt()));
    }

    void onManualUpload()
    {
        static int manualCount = 0;
        manualCount += 50;
        m_mesInterface->uploadCountData(manualCount, manualCount - 2, 2);
    }

private:
    void setupUI()
    {
        setWindowTitle("MES客户端 - QT5.12.12");
        setMinimumSize(400, 300);

        QWidget *centralWidget = new QWidget(this);
        setCentralWidget(centralWidget);

        QVBoxLayout *layout = new QVBoxLayout(centralWidget);

        m_statusLabel = new QLabel("状态: 初始化中...", this);
        m_networkLabel = new QLabel("网络: 检测中...", this);
        m_cacheLabel = new QLabel("缓存: 加载中...", this);

        QPushButton *uploadButton = new QPushButton("手动上传测试数据", this);
        connect(uploadButton, &QPushButton::clicked, this, &MainWindow::onManualUpload);

        layout->addWidget(m_statusLabel);
        layout->addWidget(m_networkLabel);
        layout->addWidget(m_cacheLabel);
        layout->addWidget(uploadButton);
        layout->addStretch();
    }

    void setupMES()
    {
        m_mesInterface = new EnhancedMESInterface(this);
        m_mesInterface->initialize(
            "http://your-mes-server.com:8080",
            "EQP-001",
            "STATION-01"
        );

        connect(m_mesInterface, &EnhancedMESInterface::uploadSuccess,
                this, &MainWindow::onUploadSuccess);
        connect(m_mesInterface, &EnhancedMESInterface::uploadFailed,
                this, &MainWindow::onUploadFailed);
        connect(m_mesInterface, &EnhancedMESInterface::networkStatusChanged,
                this, &MainWindow::onNetworkStatusChanged);
        connect(m_mesInterface, &EnhancedMESInterface::cacheStatusUpdated,
                this, &MainWindow::onCacheStatusUpdated);

        m_mesInterface->startService();
    }

private:
    EnhancedMESInterface *m_mesInterface;
    QLabel *m_statusLabel;
    QLabel *m_networkLabel;
    QLabel *m_cacheLabel;
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    MainWindow window;
    window.show();

    return app.exec();
}

#include "main.moc"

