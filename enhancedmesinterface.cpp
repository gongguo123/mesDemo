// enhancedmesinterface.cpp
#include "enhancedmesinterface.h"
#include <QNetworkRequest>
#include <QDateTime>
#include <QJsonDocument>
#include <QDebug>
#include <QNetworkReply>
#include <QPointer>


EnhancedMESInterface::EnhancedMESInterface(QObject *parent)
    : QObject(parent)
    , m_networkManager(new QNetworkAccessManager(this))
    , m_uploadTimer(new QTimer(this))
    , m_retryTimer(new QTimer(this))
    , m_healthCheckTimer(new QTimer(this))
    , m_cacheManager(new CachedData(this))
    , m_settings(new QSettings("YourCompany", "MESClient", this))
    , m_netConfigManager(new QNetworkConfigurationManager(this))
    , m_isOnline(false)
    , m_consecutiveFailures(0)
    , m_maxRetryCount(5)
    , m_retryInterval(30000)
{
    // 初始化缓存管理器
    m_cacheManager->initialize();

    // 连接信号槽
    //connect(m_uploadTimer, &QTimer::timeout, this, &EnhancedMESInterface::onUploadTimerTimeout);
    //connect(m_retryTimer, &QTimer::timeout, this, &EnhancedMESInterface::onRetryTimerTimeout);
    //connect(m_healthCheckTimer, &QTimer::timeout, this, &EnhancedMESInterface::onHealthCheckTimerTimeout);
    connect(m_networkManager, &QNetworkAccessManager::finished,
            this, &EnhancedMESInterface::onReplyFinished);

    // 加载配置
    m_maxRetryCount = m_settings->value("MES/maxRetryCount", 5).toInt();
    m_retryInterval = m_settings->value("MES/retryInterval", 30000).toInt();
}

EnhancedMESInterface::~EnhancedMESInterface()
{
    stopService();

    // 清理所有超时定时器
    for (QTimer *timer : m_requestTimeouts.values()) {
        timer->stop();
        timer->deleteLater();
    }
    m_requestTimeouts.clear();
}

void EnhancedMESInterface::initialize(const QString &serverUrl,
                                      const QString &header,
                                      const QString &raw,
                                      const QString &rawHeader,
                                      const QString &soap,
                                      const QString &test,
                                      const QString &equipmentId,
                                      const QString &stationId)
{
    m_serverUrl = serverUrl;
    m_header = header;
    m_raw = raw;
    m_rawHeader = rawHeader;
    m_soap = soap;
    m_test = test;
    m_equipmentId = equipmentId;
    m_sfc = stationId;
    m_worker = new FileWriterWorker();

    qDebug() << "Enhanced MES Interface initialized:" << m_serverUrl << " header: "<< m_header << " m_rawHeader " << m_rawHeader << " soap: " << m_soap << " test: " << m_test << " equipmentId " << m_equipmentId << " stationId " << m_sfc;

    // 初始网络状态检查
    //checkNetworkConnectivity();
}

void EnhancedMESInterface::uploadCountData(int totalCount, int qualityCount, int defectCount)
{
    // 构建数据对象
    QJsonObject data;
    data["equipmentId"] = m_equipmentId;
    data["stationId"] = m_sfc;
    data["totalCount"] = totalCount;
    data["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    data["productType"] = "default";

    if(qualityCount >= 0) {
        data["qualityCount"] = qualityCount;
    }
    if(defectCount >= 0) {
        data["defectCount"] = defectCount;
    }

    // 如果在线且失败次数不多，直接尝试上传
    //if (m_isOnline && m_consecutiveFailures < 3) {
    if ((m_isOnline && m_consecutiveFailures < 3) || ("true" == m_test) ){
        QJsonObject requestData = buildRequestJson(data);
        QJsonDocument doc(requestData);
        QByteArray postData = doc.toJson();

//        QNetworkRequest request;
//        QString fullUrl = m_serverUrl + "/api/production/count/upload";
//        request.setUrl(QUrl(fullUrl));
//        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
//        request.setRawHeader("X-Equipment-ID", m_equipmentId.toUtf8());
//        QNetworkReply *reply = m_networkManager->post(request, postData);

        //QNetworkReply *reply = ognizeRequest();
        QPointer<QNetworkReply> reply = ognizeRequest();

        // 设置超时定时器 (QT5.12.12 兼容方式)
        QTimer *timeoutTimer = new QTimer(this);
        timeoutTimer->setSingleShot(true);
        connect(timeoutTimer, &QTimer::timeout, [this, reply]() {
            if (reply && reply->isRunning()) {
                qWarning() << "Request timeout, aborting";
                reply->abort();
            }
        });
        timeoutTimer->start(10000); // 10秒超时

        m_requestTimeouts[reply] = timeoutTimer;

        // 存储原始数据用于重试
        reply->setProperty("originalData", QVariant::fromValue(data));
        reply->setProperty("dataType", "count");

        qDebug() << "Uploading count data to MES..." << totalCount;
    } else {
        // 离线或连续失败次数过多，直接缓存
        qDebug() << "Network unavailable, caching count data:" << totalCount;
        saveToCache(data);
    }
}
QString EnhancedMESInterface::buildParameterList(const QVariantMap &params)
{
       QString paramXml;
       for (auto it = params.begin(); it != params.end(); ++it) {
           paramXml += QString(R"(
               <parameter>
                 <name>%1</name>
                 <value>%2</value>
                 <dataType>NUMBER</dataType>
               </parameter>
           )").arg(it.key()).arg(it.value().toString());
       }
       qDebug() << paramXml;
       return paramXml;
}

QNetworkReply* EnhancedMESInterface::ognizeRequest(){

    QString soap;
    QUrl serviceUrl(m_serverUrl);
    QNetworkRequest request(serviceUrl);
    if(m_header != "header")
        request.setHeader(QNetworkRequest::ContentTypeHeader, m_header);

    if(m_sfc != "sfc")
        soap = m_soap.arg(m_sfc);
    return m_networkManager->post(request, soap.toUtf8());

    //request.setRawHeader("SOAPAction", m_rawHeader.toUtf8());
    //QVariantMap params;
    //params.insert("电压", 3.7);
    //params.insert("电流", 1.2);
    //params.insert("温度", 25.5);
    //QString soap = m_soap.arg(m_stationId).arg(buildParameterList(params));

    //return m_networkManager->post(request, soap.toUtf8());
}

QNetworkReply* EnhancedMESInterface::ognizeRequest2(){

    QString soap;
    QUrl serviceUrl(m_serverUrl);
    QNetworkRequest request(serviceUrl);
    if(m_header != "header")
        request.setHeader(QNetworkRequest::ContentTypeHeader, m_header);
    if(m_raw != "raw")
        request.setRawHeader(m_raw.toUtf8(), m_rawHeader.toUtf8());
    if(m_sfc != "sfc")
        soap = m_soap.arg(m_sfc);



    return m_networkManager->post(request, soap.toUtf8());

}
void EnhancedMESInterface::checkNetworkConnectivity()
{
    bool previousStatus = m_isOnline;

    // 使用 QNetworkConfigurationManager 检测网络状态
    m_isOnline = m_netConfigManager->isOnline();

    // 进一步检测目标服务器可达性
    if (m_isOnline) {
        QNetworkRequest request(QUrl(m_serverUrl + "/api/health"));
        //QNetworkReply *reply = m_networkManager->get(request);
        QPointer<QNetworkReply> reply = m_networkManager->get(request);

        // 设置健康检查超时
        QTimer *healthTimer = new QTimer(this);
        healthTimer->setSingleShot(true);
        connect(healthTimer, &QTimer::timeout, [reply]() {
            if (reply && reply->isRunning()) {
                reply->abort();
            }
        });
        healthTimer->start(5000); // 5秒超时

        connect(reply, &QNetworkReply::finished, [this, reply, previousStatus, healthTimer]() {
            healthTimer->deleteLater();

            if (reply->error() == QNetworkReply::NoError) {
                m_isOnline = true;
                m_consecutiveFailures = 0;
            } else {
                m_isOnline = false;
                m_consecutiveFailures++;
            }

            if (previousStatus != m_isOnline) {
                emit networkStatusChanged(m_isOnline);
                qDebug() << "Network status changed:" << (m_isOnline ? "Online" : "Offline");

                if (m_isOnline) {
                    // 网络恢复，立即尝试重试缓存数据
                    QTimer::singleShot(1000, this, &EnhancedMESInterface::retryCachedData);
                }
            }

            reply->deleteLater();
        });
    } else {
        if (previousStatus != m_isOnline) {
            emit networkStatusChanged(m_isOnline);
            qDebug() << "Network status changed: Offline";
        }
    }
}

void EnhancedMESInterface::startService()
{
    m_uploadTimer->start(60000); // 1分钟上传间隔
    m_retryTimer->start(m_retryInterval); // 重试间隔
    m_healthCheckTimer->start(30000); // 30秒健康检查

    qDebug() << "Enhanced MES service started";
}

void EnhancedMESInterface::stopService()
{
    m_uploadTimer->stop();
    m_retryTimer->stop();
    m_healthCheckTimer->stop();

    qDebug() << "Enhanced MES service stopped";
}

void EnhancedMESInterface::onUploadTimerTimeout()
{
//    static int mockCount = 0;
//    mockCount += 100;

//    uploadCountData(mockCount, mockCount - 5, 5);
}

void EnhancedMESInterface::onRetryTimerTimeout()
{
    if (m_isOnline) {
        retryCachedData();
    }

    updateRetryStrategy();
}

void EnhancedMESInterface::onHealthCheckTimerTimeout()
{
    checkNetworkConnectivity();

    // 定期清理过期缓存
    static int cleanupCounter = 0;
    if (++cleanupCounter >= 20) { // 每10分钟清理一次
        m_cacheManager->cleanupExpired(1);
        cleanupCounter = 0;

        emit cacheStatusUpdated(m_cacheManager->getCacheStats());
    }

    logStatistics();
}

void EnhancedMESInterface::onReplyFinished(QNetworkReply *reply) {
    if (reply->error() != QNetworkReply::NoError) {
        qDebug() << "reply error： " << reply->errorString();
        recordXmlResult(QString("请求错误reply error： ---%1").arg(reply->errorString()));
        reply->deleteLater();
        return;
    }

    // 解析SOAP响应
    QString response = QString::fromUtf8(reply->readAll());
    qDebug() << "响应内容：" << response;
    recordXmlResult(QString("response---%1").arg(response));

    // 示例：解析响应结果（需根据实际返回XML结构调整）
    QXmlStreamReader xml(response);
    while (!xml.atEnd() && !xml.hasError()) {
        recordXmlResult(QString("xml---%1").arg(xml.Comment));
        if (xml.readNextStartElement()) {
            if (xml.name() == "dataCollectForSfcResponse") {
                // 读取响应结果
                while (xml.readNextStartElement()) {
                    if (xml.name() == "result") {
                        qDebug() << "接口返回结果：" << xml.readElementText();
                        recordXmlResult(QString("readElementText---%1").arg(xml.readElementText()));

                    } else {
                        xml.skipCurrentElement();
                         recordXmlResult(QString("skipCurrentElement---"));
                    }
                }
            }
        }
    }

    reply->deleteLater();
}
void EnhancedMESInterface::recordXmlResult(QString str){
    QDateTime currentDateTime = QDateTime::currentDateTime();
    QString dateTimeStr = currentDateTime.toString("yyyy-MM-dd hh:mm:ss");
    QString data = QString("%1  %2").arg(dateTimeStr).arg(str);
    QMetaObject::invokeMethod(m_worker, "writeStringToFile",
                                 Qt::QueuedConnection,
                                 Q_ARG(QString, data),
                                 Q_ARG(QString, "mesResponse"));
}

void EnhancedMESInterface::onNetworkReplyFinished(QNetworkReply *reply)
{
    // 清理超时定时器
    if (m_requestTimeouts.contains(reply)) {
        QTimer *timer = m_requestTimeouts.take(reply);
        timer->stop();
        timer->deleteLater();
    }

    QJsonObject originalData = reply->property("originalData").toJsonObject();
    QString dataType = reply->property("dataType").toString();
    int cacheId = reply->property("cacheId").toInt();

    if (reply->error() == QNetworkReply::NoError) {
        QByteArray response = reply->readAll();
        QJsonDocument doc = QJsonDocument::fromJson(response);

        if (!doc.isNull()) {
            QJsonObject json = doc.object();
            if (json.contains("success") && json["success"].toBool()) {
                // 上传成功
                m_consecutiveFailures = 0;

                // 如果是重试数据，更新缓存状态
                if (reply->property("isRetry").toBool()) {
                    m_cacheManager->updateStatus(cacheId, "success");
                }

                emit uploadSuccess("Data uploaded successfully");
                qDebug() << "MES upload successful";

                reply->deleteLater();
                return;
            }
        }

        // 服务器返回错误
        m_consecutiveFailures++;
        QString errorMsg = "Server returned error";
        if (!doc.isNull() && doc.object().contains("message")) {
            errorMsg = doc.object()["message"].toString();
        }

        handleUploadFailure(originalData, errorMsg, cacheId);

    } else {
        // 网络错误
        m_consecutiveFailures++;
        QString errorMsg = QString("Network error: %1").arg(reply->errorString());

        handleUploadFailure(originalData, errorMsg, cacheId);
    }

    reply->deleteLater();
}

void EnhancedMESInterface::handleUploadFailure(const QJsonObject &data,
                                              const QString &error,
                                              int cacheId)
{
    qWarning() << "Upload failed:" << error;
    emit uploadFailed(error);

    // 保存到缓存（如果不是从缓存重试的）
    if (cacheId == 0) {
        saveToCache(data);
    } else {
        // 更新缓存状态为重试中
        m_cacheManager->updateStatus(cacheId, "retrying", error);
    }
}

void EnhancedMESInterface::saveToCache(const QJsonObject &data)
{
    if (m_cacheManager->addToCache("count", data)) {
        qDebug() << "Data saved to cache";
    } else {
        qWarning() << "Failed to save data to cache";
    }
}

void EnhancedMESInterface::retryCachedData()
{
    if (!m_isOnline) {
        return;
    }

    QList<CachedData::CacheEntry> pendingData = m_cacheManager->getPendingData(10);

    for (const auto &entry : pendingData) {
        // 检查重试次数
        if (entry.retryCount >= m_maxRetryCount) {
            m_cacheManager->updateStatus(entry.id, "failed", "Exceeded max retry count");
            continue;
        }

        // 构建请求
        QJsonObject requestData = buildRequestJson(entry.data);
        QJsonDocument doc(requestData);
        QByteArray postData = doc.toJson();

//        QNetworkRequest request;
//        QString fullUrl = m_serverUrl + "/api/production/count/upload";
//        request.setUrl(QUrl(fullUrl));
//        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
//        request.setRawHeader("X-Equipment-ID", m_equipmentId.toUtf8());

//        QNetworkReply *reply = m_networkManager->post(request, postData);

        //QNetworkReply *reply = ognizeRequest();
        QPointer<QNetworkReply> reply = ognizeRequest();

        // 设置超时
        QTimer *timeoutTimer = new QTimer(this);
        timeoutTimer->setSingleShot(true);
        connect(timeoutTimer, &QTimer::timeout, [reply]() {
            if (reply && reply->isRunning()) {
                reply->abort();
            }
        });
        timeoutTimer->start(10000);

        m_requestTimeouts[reply] = timeoutTimer;

        reply->setProperty("originalData", QVariant::fromValue(entry.data));
        reply->setProperty("dataType", "count");
        reply->setProperty("isRetry", true);
        reply->setProperty("cacheId", entry.id);

        qDebug() << "Retrying cached data, id:" << entry.id << "retry count:" << entry.retryCount;
    }
}

QJsonObject EnhancedMESInterface::buildRequestJson(const QJsonObject &data)
{
    QJsonObject requestData = data;
    requestData["uploadAttemptTime"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    requestData["clientVersion"] = "1.0.0";

    return requestData;
}

void EnhancedMESInterface::updateRetryStrategy()
{
    // 根据连续失败次数动态调整重试策略
    if (m_consecutiveFailures > 5) {
        m_retryInterval = 120000; // 2分钟
    } else if (m_consecutiveFailures > 2) {
        m_retryInterval = 60000; // 1分钟
    } else {
        m_retryInterval = 30000; // 30秒
    }

    if (m_retryTimer->interval() != m_retryInterval) {
        m_retryTimer->setInterval(m_retryInterval);
        qDebug() << "Retry interval updated to:" << m_retryInterval << "ms";
    }
}

void EnhancedMESInterface::logStatistics()
{
    static QDateTime lastLogTime = QDateTime::currentDateTime();

    if (lastLogTime.secsTo(QDateTime::currentDateTime()) >= 300) {
        QJsonObject cacheStats = m_cacheManager->getCacheStats();
        qDebug() << "=== MES Interface Statistics ===";
        qDebug() << "Network status:" << (m_isOnline ? "Online" : "Offline");
        qDebug() << "Consecutive failures:" << m_consecutiveFailures;
        qDebug() << "Retry interval:" << m_retryInterval << "ms";
        qDebug() << "Cache stats - Total:" << cacheStats["total"].toInt()
                 << "Pending:" << cacheStats["pending"].toInt()
                 << "Retrying:" << cacheStats["retrying"].toInt();

        lastLogTime = QDateTime::currentDateTime();
    }
}

void EnhancedMESInterface::onRequestTimeout()
{
    // 已使用 lambda 表达式处理超时，此槽函数保留用于兼容
}
