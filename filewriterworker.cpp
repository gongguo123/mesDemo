#include "filewriterworker.h"
#include <QDebug>
#include <QTextStream>
#include <QDir>

FileWriterWorker::FileWriterWorker(QObject *parent) : QObject(parent) {}

FileWriterWorker::~FileWriterWorker() {}

void FileWriterWorker::writeJsonToFile(const QJsonDocument &doc, const QString &filename)
{
    // 加锁确保线程安全[citation:6]
    m_mutex.lock();

    QFile file(filename);

    // 尝试以只写和文本模式打开文件，如果文件不存在则创建
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qDebug() << "无法打开文件进行写入:" << filename;
        m_mutex.unlock();
        return;
    }

    // 将JSON文档转换为文本并写入文件[citation:1]
    QTextStream out(&file);
    out << doc.toJson();
    file.close();

    qDebug() << "JSON数据已成功写入文件:" << filename;

    // 解锁[citation:6]
    m_mutex.unlock();
}

void FileWriterWorker::writeStringToFile(const QString &str, const QString &filename)
{
    m_mutex.lock();
    QString currentDir = QDir::currentPath(); // 获取当前工作目录
    QString parentDir = QFileInfo(currentDir).dir().absolutePath(); // 当前目录的上级目录
    QString filePathInParentDir = parentDir + QDir::separator() + filename;

    QFile file(filePathInParentDir);

    // 尝试以只写和文本模式打开文件，如果文件不存在则创建
    if (!file.open(QIODevice::Append  | QIODevice::Text)) {
        qDebug() << "can not open: " << filePathInParentDir;
        m_mutex.unlock();
        return;
    }

    QTextStream out(&file);
    out << str << "\n";
    file.close();
    qDebug() << "success put in: " << filePathInParentDir;

    m_mutex.unlock();
}
