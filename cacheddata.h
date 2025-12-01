// cacheddata.h
#ifndef CACHEDDATA_H
#define CACHEDDATA_H

#include <QObject>
#include <QDateTime>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>

class CachedData : public QObject
{
    Q_OBJECT
public:
    explicit CachedData(QObject *parent = nullptr);
    ~CachedData();

    struct CacheEntry {
        int id;
        QString dataType;
        QJsonObject data;
        QDateTime timestamp;
        QDateTime cacheTime;
        int retryCount;
        QString status;
        QString lastError;
    };

    bool initialize();
    bool addToCache(const QString &dataType, const QJsonObject &data);
    QList<CacheEntry> getPendingData(int limit = 50);
    bool updateStatus(int id, const QString &status, const QString &error = "");
    int cleanupExpired(int days = 7);
    QJsonObject getCacheStats();

private:
    bool createTable();
    QString m_dbPath;
    QSqlDatabase m_database;
};

#endif // CACHEDDATA_H
