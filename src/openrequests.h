#pragma once
// MIDI files to play, from the command line and over D-Bus.
//
// A file manager's "open" starts Klangfont through D-Bus (X-Maemo-Service in
// the desktop file) and calls openUrl(). If Klangfont runs already, the call
// reaches the running app, which plays the new files; before, they were lost
// (the launcher only raised the running window). Same as Flimmer's.

#include <QObject>
#include <QString>
#include <QStringList>

class OpenRequests : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.trullof.klangfont")

public:
    static const char *serviceName();  // "io.github.trullof.harbour-klangfont"
    static const char *objectPath();   // "/io/github/trullof/klangfont"

    explicit OpenRequests(QObject *parent = nullptr);

    // Registers on the session bus. False if the name is taken.
    bool registerOnBus();
    // A command-line argument or URL as a local path, empty if none.
    static QString normalize(const QString &arg);

    // For QML: the files that came before QML was ready, then cleared.
    // From then on new files arrive as openRequested().
    Q_INVOKABLE QStringList takePending();

public slots:
    // Called over D-Bus with the files to open.
    Q_SCRIPTABLE void openUrl(const QStringList &urls);

signals:
    void openRequested(const QStringList &files);

private:
    QStringList m_pending;
    bool m_ready = false;  // QML has taken the pending files and listens
};
