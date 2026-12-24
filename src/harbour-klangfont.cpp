#ifdef QT_QML_DEBUG
#include <QtQuick>
#endif

#include <sailfishapp.h>
#include <QDir>
#include <QGuiApplication>
#include <QQmlContext>
#include <QQuickView>
#include <QUrl>
#include <QtQml>

#include "klangfont.h"
#include "filejobs.h"
#include "openrequests.h"

Q_DECL_EXPORT int main(int argc, char *argv[])
{
    // Classify our PulseAudio stream as media playback, so Sailfish's audio
    // policy routes it like other players and the volume keys control it.
    qputenv("PULSE_PROP_media.role", "x-maemo");

    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    app->setOrganizationName(QStringLiteral("io.github.trullof"));
    app->setApplicationName(QStringLiteral("harbour-klangfont"));

    qmlRegisterUncreatableType<Klangfont>("harbour.klangfont", 1, 0, "Klangfont",
                                          QStringLiteral("use the klangfont context property"));

    // MIDI files to play: the command line ("Open with" when started that
    // way) and D-Bus openUrl(), which also reaches an already running Klangfont.
    OpenRequests openRequests;
    openRequests.openUrl(app->arguments().mid(1));
    openRequests.registerOnBus();

    Klangfont klangfont; // declared before the view, so it outlives the QML engine
    FileJobs fileJobs;
    QObject::connect(&fileJobs, &FileJobs::finished, &klangfont,
                     [&klangfont](const QString &op, const QString &path, const QString &target, bool ok) {
        if (ok && op == QLatin1String("copy"))
            klangfont.refreshLibrary();
        else if (ok)
            klangfont.fileGone(path, target);
    });
    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->rootContext()->setContextProperty(QStringLiteral("appVersion"), QStringLiteral(APP_VERSION));
    view->rootContext()->setContextProperty(QStringLiteral("klangfont"), &klangfont);
    view->rootContext()->setContextProperty(QStringLiteral("openRequests"), &openRequests);
    view->rootContext()->setContextProperty(QStringLiteral("fileJobs"), &fileJobs);
    view->setSource(SailfishApp::pathToMainQml());
    view->showFullScreen();

    return app->exec();
}
