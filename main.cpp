// main.cpp
#include "enhancedmesinterface.h"
#include <QApplication>
#include <QMainWindow>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QDateTime>
#include <QJsonObject>
#include <QDir>

class MainWindow : public QMainWindow
{
    Q_OBJECT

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
                             .arg(stats.value("pending").toInt())
                             .arg(stats.value("retrying").toInt())
                             .arg(stats.value("total").toInt()));
    }

    void onManualUpload()
    {
        static int manualCount = 0;
        manualCount += 50;
        m_mesInterface->uploadCountData(manualCount, manualCount - 2, 2);
    }
    void onManualUpload2()
    {
        m_mesInterface->ognizeRequest2();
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
        QPushButton *uploadButton2 = new QPushButton("手动上传测试数据2", this);
        connect(uploadButton2, &QPushButton::clicked, this, &MainWindow::onManualUpload2);

        layout->addWidget(m_statusLabel);
        layout->addWidget(m_networkLabel);
        layout->addWidget(m_cacheLabel);
        layout->addWidget(uploadButton);
        layout->addWidget(uploadButton2);
        layout->addStretch();
    }

    void setupMES()
    {
        m_mesInterface = new EnhancedMESInterface(this);
        QSettings settings("config.ini", QSettings::IniFormat);
        settings.setIniCodec("UTF-8");
        qDebug() << "Actual config path:" << settings.fileName();
        settings.beginGroup("MES");
        QString url = settings.value("ServerUrl", "http://scmes6.catlbattery.com:8103/atlmeswebservice/MachineIntegrationServiceService?wsdl").toString().trimmed();
        QString header = settings.value("Header", "text/xml; charset=utf-8").toString().trimmed();
        // 去掉首尾的双引号
        if (header.startsWith("\"") && header.endsWith("\"")) {
            header = header.mid(1, header.length() - 2);
        }
        QString rawHeader = settings.value("RawHeader", "http://machine.ws.atlmes.com/dataCollectForSfc").toString().trimmed();
        QString soap = settings.value("SOAP", "soapWrong").toString();
        QString eqpId = settings.value("EquipmentId", "EQP-001").toString().trimmed();
        QString sttId = settings.value("StationId", "STATION-01").toString().trimmed();
        QString test = settings.value("Test", "true").toString().trimmed();
        QString raw = settings.value("raw", "SOAPAction").toString().trimmed();
        settings.endGroup();
        m_mesInterface->initialize(
            url,
            header,
            raw,
            rawHeader,
            soap,
            test,
            eqpId,
            sttId
        );

        // 连接信号
        connect(m_mesInterface, &EnhancedMESInterface::uploadSuccess,
                this, &MainWindow::onUploadSuccess);
        connect(m_mesInterface, &EnhancedMESInterface::uploadFailed,
                this, &MainWindow::onUploadFailed);
        connect(m_mesInterface, &EnhancedMESInterface::networkStatusChanged,
                this, &MainWindow::onNetworkStatusChanged);
        connect(m_mesInterface, &EnhancedMESInterface::cacheStatusUpdated,
                this, &MainWindow::onCacheStatusUpdated);

        m_mesInterface->startService();

        // 或者手动上传
        // m_mesInterface->uploadCountData(1000, 980, 20);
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

    qputenv("QML_DISABLE_DISK_CACHE", "1"); // 禁用QML磁盘缓存
    // 设置临时目录为系统Temp
    //QString tempPath = QDir::tempPath();
    QString tempPath = QApplication::applicationDirPath() + "/temp";
    QDir dir(tempPath);
    if (!dir.exists()) {
        dir.mkpath(tempPath);
    }
    qputenv("QT_QML_CACHE_DIR", tempPath.toUtf8());

    MainWindow window;
    window.show();

    return app.exec();
}

#include "main.moc"
