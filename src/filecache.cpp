#include "filecache.h"

#include <QFile>
#include <QFileInfo>
#include <QThread>

static qint64 availableMemory()
{
    QFile file(QStringLiteral("/proc/meminfo"));
    if (!file.open(QIODevice::ReadOnly))
        return 0;
    for (const QByteArray &line : file.readAll().split('\n'))
        if (line.startsWith("MemAvailable:"))
            return line.mid(13).trimmed().split(' ').first().toLongLong() * 1024;
    return 0;
}

void FileCache::warmUp(const QStringList &files, const std::atomic<bool> &pause, const std::atomic<bool> &abort)
{
    qint64 size = 0;
    for (const QString &name : files)
        size += QFileInfo(name).size();
    if (size > availableMemory() / 2)
        return;

    QByteArray buffer(1024 * 1024, Qt::Uninitialized);
    for (const QString &name : files) {
        QFile file(name);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Unbuffered))
            continue;
        while (!abort) {
            if (pause)
                QThread::msleep(50);
            else if (file.read(buffer.data(), buffer.size()) <= 0)
                break;
        }
    }
}
