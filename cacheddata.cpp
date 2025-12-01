// cacheddata.cpp
#include "cacheddata.h"
#include <QDir>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QDebug>

CachedData::CachedData(QObject *parent)
    : QObject(parent)
{
    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir dir(dataDir);
    if (!dir.exists()) {
        dir.mkpath(dataDir);
    }
    m_dbPath = dataDir + "/mes_cache.db";
}

CachedData::~CachedData()
{
    if (m_database.isOpen()) {
        m_database.close();
    }
}

bool CachedData::initialize()
{
    m_database = QSqlDatabase::addDatabase("QSQLITE", "mes_cache_connection");
    m_database.setDatabaseName(m_dbPath);

    if (!m_database.open()) {
        qWarning() << "Failed to open cache database:" << m_database.lastError().text();
        return false;
    }

    return createTable();
}

bool CachedData::createTable()
{
    QSqlQuery query(m_database);

    QString createTable = R"(
        CREATE TABLE IF NOT EXISTS mes_data_cache (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            data_type TEXT NOT NULL,
            data_json TEXT NOT NULL,
            timestamp TEXT NOT NULL,
            cache_time TEXT NOT NULL,
            retry_count INTEGER DEFAULT 0,
            status TEXT DEFAULT 'pending',
            last_error TEXT,
            created_at TEXT DEFAULT CURRENT_TIMESTAMP
        )
    )";

    if (!query.exec(createTable)) {
        qWarning() << "Failed to create cache table:" << query.lastError().text();
        return false;
    }

    // 创建索引
    QStringList indexes = {
        "CREATE INDEX IF NOT EXISTS idx_status ON mes_data_cache(status)",
        "CREATE INDEX IF NOT EXISTS idx_data_type ON mes_data_cache(data_type)",
        "CREATE INDEX IF NOT EXISTS idx_timestamp ON mes_data_cache(timestamp)"
    };

    for (const QString &indexSql : indexes) {
        if (!query.exec(indexSql)) {
            qWarning() << "Failed to create index:" << query.lastError().text();
        }
    }

    return true;
}

bool CachedData::addToCache(const QString &dataType, const QJsonObject &data)
{
    if (!m_database.isOpen()) {
        if (!initialize()) {
            return false;
        }
    }

    QSqlQuery query(m_database);

    query.prepare(R"(
        INSERT INTO mes_data_cache
        (data_type, data_json, timestamp, cache_time, status)
        VALUES (?, ?, ?, ?, 'pending')
    )");

    QJsonDocument doc(data);
    QString dataStr = doc.toJson(QJsonDocument::Compact);
    QString timestamp = data.value("timestamp").toString();
    QString cacheTime = QDateTime::currentDateTime().toString(Qt::ISODate);

    query.addBindValue(dataType);
    query.addBindValue(dataStr);
    query.addBindValue(timestamp);
    query.addBindValue(cacheTime);

    if (!query.exec()) {
        qWarning() << "Failed to add data to cache:" << query.lastError().text();
        return false;
    }

    qDebug() << "Data cached successfully, type:" << dataType;
    return true;
}

QList<CachedData::CacheEntry> CachedData::getPendingData(int limit)
{
    QList<CacheEntry> result;

    if (!m_database.isOpen()) {
        if (!initialize()) {
            return result;
        }
    }

    QSqlQuery query(m_database);

    query.prepare(R"(
        SELECT id, data_type, data_json, timestamp, cache_time, retry_count, status, last_error
        FROM mes_data_cache
        WHERE status IN ('pending', 'retrying')
        ORDER BY timestamp ASC
        LIMIT ?
    )");

    query.addBindValue(limit);

    if (!query.exec()) {
        qWarning() << "Failed to get pending data:" << query.lastError().text();
        return result;
    }

    while (query.next()) {
        CacheEntry entry;
        entry.id = query.value(0).toInt();
        entry.dataType = query.value(1).toString();

        QJsonDocument doc = QJsonDocument::fromJson(query.value(2).toString().toUtf8());
        if (!doc.isNull()) {
            entry.data = doc.object();
        }

        entry.timestamp = QDateTime::fromString(query.value(3).toString(), Qt::ISODate);
        entry.cacheTime = QDateTime::fromString(query.value(4).toString(), Qt::ISODate);
        entry.retryCount = query.value(5).toInt();
        entry.status = query.value(6).toString();
        entry.lastError = query.value(7).toString();

        result.append(entry);
    }

    return result;
}

bool CachedData::updateStatus(int id, const QString &status, const QString &error)
{
    if (!m_database.isOpen()) {
        if (!initialize()) {
            return false;
        }
    }

    QSqlQuery query(m_database);

    if (status == "retrying") {
        query.prepare(R"(
            UPDATE mes_data_cache
            SET status = ?, last_error = ?, retry_count = retry_count + 1
            WHERE id = ?
        )");
    } else {
        query.prepare(R"(
            UPDATE mes_data_cache
            SET status = ?, last_error = ?
            WHERE id = ?
        )");
    }

    query.addBindValue(status);
    query.addBindValue(error);
    query.addBindValue(id);

    if (!query.exec()) {
        qWarning() << "Failed to update cache status:" << query.lastError().text();
        return false;
    }

    return true;
}

int CachedData::cleanupExpired(int days)
{
    if (!m_database.isOpen()) {
        if (!initialize()) {
            return 0;
        }
    }

    QSqlQuery query(m_database);

    QString cutoffDate = QDateTime::currentDateTime().addDays(-days).toString(Qt::ISODate);

    query.prepare(R"(
        DELETE FROM mes_data_cache
        WHERE datetime(cache_time) < datetime(?)
        AND status IN ('success', 'failed')
    )");

    query.addBindValue(cutoffDate);

    if (!query.exec()) {
        qWarning() << "Failed to cleanup expired cache:" << query.lastError().text();
        return 0;
    }

    int deletedCount = query.numRowsAffected();
    qDebug() << "Cleaned up" << deletedCount << "expired cache entries";

    return deletedCount;
}

QJsonObject CachedData::getCacheStats()
{
    QJsonObject stats;

    if (!m_database.isOpen()) {
        if (!initialize()) {
            return stats;
        }
    }

    QSqlQuery query(m_database);

    QStringList statuses = {"pending", "retrying", "success", "failed"};

    for (const QString &status : statuses) {
        query.prepare("SELECT COUNT(*) FROM mes_data_cache WHERE status = ?");
        query.addBindValue(status);
        if (query.exec() && query.next()) {
            stats[status] = query.value(0).toInt();
        }
    }

    // 总记录数
    if (query.exec("SELECT COUNT(*) FROM mes_data_cache") && query.next()) {
        stats["total"] = query.value(0).toInt();
    }

    // 最早缓存时间
    if (query.exec("SELECT MIN(cache_time) FROM mes_data_cache") && query.next()) {
        stats["oldest_cache"] = query.value(0).toString();
    }

    return stats;
}
