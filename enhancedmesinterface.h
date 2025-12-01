// enhancedmesinterface.h
#ifndef ENHANCEDMESINTERFACE_H
#define ENHANCEDMESINTERFACE_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QTimer>
#include <QSettings>
#include <QNetworkConfigurationManager>
#include <QXmlStreamReader>
#include "cacheddata.h"
#include "filewriterworker.h"

class EnhancedMESInterface : public QObject
{
    Q_OBJECT

public:
    explicit EnhancedMESInterface(QObject *parent = nullptr);
    ~EnhancedMESInterface();

    void initialize(const QString &serverUrl,
                   const QString &header,
                   const QString &raw,
                   const QString &rawHeader,
                   const QString &soap,
                   const QString &test,
                   const QString &equipmentId,
                   const QString &stationId);

    void uploadCountData(int totalCount, int qualityCount = -1, int defectCount = -1);
    QNetworkReply* ognizeRequest2();
    void checkNetworkConnectivity();
    void startService();
    void stopService();

signals:
    void uploadSuccess(const QString &message);
    void uploadFailed(const QString &error);
    void networkStatusChanged(bool connected);
    void cacheStatusUpdated(const QJsonObject &stats);

private slots:
    void onUploadTimerTimeout();
    void onRetryTimerTimeout();
    void onHealthCheckTimerTimeout();
    void onNetworkReplyFinished(QNetworkReply *reply);
    void onReplyFinished(QNetworkReply *reply);
    void onRequestTimeout();

private:
    QNetworkAccessManager *m_networkManager;
    QTimer *m_uploadTimer;
    QTimer *m_retryTimer;
    QTimer *m_healthCheckTimer;

    CachedData *m_cacheManager;
    QSettings *m_settings;
    QNetworkConfigurationManager *m_netConfigManager;

    QString m_serverUrl;
    QString m_header;
    QString m_raw;
    QString m_rawHeader;
    QString m_soap;
    QString m_equipmentId;
    QString m_sfc;
    QString m_test;

    bool m_isOnline;
    int m_consecutiveFailures;
    int m_maxRetryCount;
    int m_retryInterval;
    FileWriterWorker *m_worker;

    // 超时管理
    QMap<QNetworkReply*, QTimer*> m_requestTimeouts;

    QJsonObject buildRequestJson(const QJsonObject &data);
    void saveToCache(const QJsonObject &data);
    void retryCachedData();
    void handleUploadFailure(const QJsonObject &data, const QString &error, int cacheId = 0);
    void updateRetryStrategy();
    void logStatistics();

    // 网络检测辅助函数
    bool isNetworkAvailable();
    QString buildParameterList(const QVariantMap &params);
    QNetworkReply* ognizeRequest();    
    void recordXmlResult(QString str);
};

#endif // ENHANCEDMESINTERFACE_H
