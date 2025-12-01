#ifndef FILEWRITERWORKER_H
#define FILEWRITERWORKER_H

#include <QObject>
#include <QMutex>
#include <QJsonDocument>
#include <QFile>

class FileWriterWorker : public QObject
{
    Q_OBJECT

public:
    explicit FileWriterWorker(QObject *parent = nullptr);
    ~FileWriterWorker();

public slots:
    void writeJsonToFile(const QJsonDocument &doc, const QString &filename);
    void writeStringToFile(const QString &str, const QString &filename);

private:
    QMutex m_mutex; // 使用互斥锁确保线程安全[citation:6]
};

#endif // FILEWRITERWORKER_H
