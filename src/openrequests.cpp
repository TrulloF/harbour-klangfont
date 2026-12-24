#include "openrequests.h"

#include <QDBusConnection>
#include <QDBusError>
#include <QDir>
#include <QUrl>

const char *OpenRequests::serviceName() { return "io.github.trullof.harbour-klangfont"; }
const char *OpenRequests::objectPath() { return "/io/github/trullof/klangfont"; }

OpenRequests::OpenRequests(QObject *parent)
    : QObject(parent)
{
}

bool OpenRequests::registerOnBus()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.registerObject(QString::fromLatin1(objectPath()), this,
                            QDBusConnection::ExportScriptableSlots)) {
        qWarning("Klangfont: cannot register %s on the session bus", objectPath());
        return false;
    }
    if (!bus.registerService(QString::fromLatin1(serviceName()))) {
        qWarning("Klangfont: cannot own %s: %s", serviceName(),
                 qPrintable(bus.lastError().message()));
        return false;
    }
    return true;
}

QString OpenRequests::normalize(const QString &arg)
{
    const QString a = arg.trimmed();
    if (a.isEmpty() || a.startsWith(QLatin1Char('-')))
        return QString();
    if (a.startsWith(QLatin1String("file://")))
        return QUrl(a).toLocalFile();
    if (a.contains(QLatin1String("://")))
        return QString();  // MIDI files are local only
    return QDir::current().absoluteFilePath(a);
}

QStringList OpenRequests::takePending()
{
    const QStringList files = m_pending;
    m_pending.clear();
    m_ready = true;
    return files;
}

void OpenRequests::openUrl(const QStringList &urls)
{
    QStringList files;
    for (const QString &u : urls) {
        const QString f = normalize(u);
        if (!f.isEmpty())
            files << f;
    }
    if (files.isEmpty())
        return;
    if (m_ready)
        emit openRequested(files);
    else
        m_pending = files;  // QML is not loaded yet: it asks with takePending()
}
