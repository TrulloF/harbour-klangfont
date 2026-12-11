#ifndef KLANGFONT_H
#define KLANGFONT_H

#include <QFutureWatcher>
#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

#include "fluidapi.h"
#include "midiinfo.h"

class Klangfont : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)
    Q_PROPERTY(QStringList soundfonts READ soundfonts NOTIFY soundfontsChanged)
    Q_PROPERTY(QVariantList library READ library NOTIFY libraryChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QStringList playlist READ playlist NOTIFY playlistChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(QString title READ title NOTIFY currentIndexChanged)
    Q_PROPERTY(int state READ state NOTIFY stateChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(double gain READ gain WRITE setGain NOTIFY gainChanged)
    Q_PROPERTY(bool repeat READ repeat WRITE setRepeat NOTIFY repeatChanged)

public:
    enum State { Stopped = 0, Playing = 1, Paused = 2 };
    Q_ENUM(State)

    explicit Klangfont(QObject *parent = nullptr);
    ~Klangfont() override;

    bool available() const { return m_api.handle != nullptr; }
    QString errorString() const { return m_error; }
    QStringList soundfonts() const { return m_soundfonts; }
    QVariantList library() const { return m_library; }
    bool loading() const { return m_loading; }
    QStringList playlist() const { return m_playlist; }
    int currentIndex() const { return m_current; }
    QString title() const;
    int state() const { return m_state; }
    double position() const { return m_position; }
    double duration() const { return m_duration; }
    double gain() const { return m_gain; }
    void setGain(double gain);
    bool repeat() const { return m_repeat; }
    void setRepeat(bool repeat);

    Q_INVOKABLE void addSoundfont(const QString &path);
    Q_INVOKABLE void useOnlySoundfont(const QString &path);
    Q_INVOKABLE void removeSoundfont(int index);
    Q_INVOKABLE void moveSoundfont(int index, int delta);
    Q_INVOKABLE void addFolder(const QString &path);
    Q_INVOKABLE void removeFolder(const QString &path);
    Q_INVOKABLE void refreshLibrary();

    Q_INVOKABLE void addFiles(const QStringList &paths, bool playFirst = false);
    Q_INVOKABLE void removeFile(int index);
    Q_INVOKABLE void clearPlaylist();

    Q_INVOKABLE void playIndex(int index);
    Q_INVOKABLE void playPause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void seek(double seconds);
    Q_INVOKABLE void clearError();

signals:
    void errorStringChanged();
    void soundfontsChanged();
    void libraryChanged();
    void loadingChanged();
    void playlistChanged();
    void currentIndexChanged();
    void stateChanged();
    void positionChanged();
    void durationChanged();
    void gainChanged();
    void repeatChanged();

private:
    struct LoadResult { void *synth = nullptr; QStringList failed; QString log; };

    void scheduleReload();
    void reload();
    void onLoaded();
    void startTrack(int index, qint64 startTick, bool play);
    void deletePlayer();
    void ensureDriver();
    void deleteDriver();
    void setState(State state);
    void setError(const QString &error);
    void setCurrent(int index);
    void poll();
    void saveSoundfonts();
    void savePlaylist();

    FluidApi m_api;
    void *m_settings = nullptr;
    void *m_synth = nullptr;
    void *m_driver = nullptr;
    void *m_player = nullptr;

    QSettings m_store;
    QStringList m_soundfonts;
    QStringList m_folders;
    QVariantList m_library;
    QStringList m_playlist;
    int m_current = -1;
    State m_state = Stopped;
    double m_position = 0;
    double m_duration = 0;
    double m_gain = 0.3;
    bool m_repeat = false;
    QString m_error;
    MidiInfo m_midi;

    bool m_loading = false;
    bool m_reloadPending = false;
    qint64 m_resumeTick = -1;
    qint64 m_pendingSeek = -1;
    bool m_resumePlaying = false;
    QFutureWatcher<LoadResult> m_loadWatcher;
    QTimer m_reloadTimer;
    QTimer m_pollTimer;
    QTimer m_driverIdleTimer;
};

#endif // KLANGFONT_H
