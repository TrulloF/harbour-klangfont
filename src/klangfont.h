#ifndef KLANGFONT_H
#define KLANGFONT_H

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

#include <atomic>

#include "fluidapi.h"
#include "midiinfo.h"
#include "presetloader.h"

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
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY shuffleChanged)
    Q_PROPERTY(QVariantList playlistItems READ playlistItems NOTIFY playlistChanged)
    Q_PROPERTY(double playlistDuration READ playlistDuration NOTIFY playlistChanged)
    // live view: per-channel note activity (16 values 0..1), instruments, voices
    Q_PROPERTY(bool visualize READ visualize WRITE setVisualize NOTIFY visualizeChanged)
    Q_PROPERTY(QVariantList levels READ levels NOTIFY levelsChanged)
    Q_PROPERTY(QVariantList channels READ channels NOTIFY channelsChanged)
    Q_PROPERTY(int voices READ voices NOTIFY levelsChanged)
    // 0 = channels, 1 = spectrum, 2 = oscilloscope
    Q_PROPERTY(int visualStyle READ visualStyle WRITE setVisualStyle NOTIFY visualStyleChanged)
    // 0 = classic (green-yellow-red), 1 = rainbow, 2 = ambience
    Q_PROPERTY(int colorScheme READ colorScheme WRITE setColorScheme NOTIFY colorSchemeChanged)
    Q_PROPERTY(QVariantList spectrum READ spectrum NOTIFY levelsChanged)
    Q_PROPERTY(QVariantList spectrumPeaks READ spectrumPeaks NOTIFY levelsChanged)
    Q_PROPERTY(QVariantList waveform READ waveform NOTIFY levelsChanged)
    // sound settings: reverb*, chorus*, interpolation, polyphony
    Q_PROPERTY(QVariantMap effects READ effects NOTIFY effectsChanged)
    Q_PROPERTY(QString lastFolder READ lastFolder WRITE setLastFolder NOTIFY lastFolderChanged)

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
    bool shuffle() const { return m_shuffle; }
    void setShuffle(bool shuffle);
    QVariantList playlistItems() const { return m_playlistItems; }
    double playlistDuration() const;
    bool visualize() const { return m_visualize; }
    void setVisualize(bool visualize);
    QVariantList levels() const { return m_levelList; }
    QVariantList channels() const { return m_channels; }
    int voices() const { return m_voices; }
    int visualStyle() const { return m_visualStyle; }
    int colorScheme() const { return m_colorScheme; }
    void setColorScheme(int scheme);
    void setVisualStyle(int style);
    QVariantList spectrum() const { return m_spectrumList; }
    QVariantList spectrumPeaks() const { return m_peakList; }
    QVariantList waveform() const { return m_waveList; }
    QVariantMap effects() const { return m_effects; }
    Q_INVOKABLE void setEffect(const QString &key, const QVariant &value);
    Q_INVOKABLE void setEffects(const QVariantMap &values);
    Q_INVOKABLE void resetEffects();
    Q_INVOKABLE QVariantMap defaultEffects() const;

    // file browsing
    QString lastFolder() const;
    void setLastFolder(const QString &folder);
    Q_INVOKABLE QVariantList listDirectory(const QString &path, bool soundfonts) const;
    Q_INVOKABLE QStringList midiFiles(const QString &path, bool recursive) const;
    Q_INVOKABLE QVariantList places() const;
    Q_INVOKABLE QString parentFolder(const QString &path) const;
    Q_INVOKABLE void playFile(const QString &path);
    Q_INVOKABLE void playFolder(const QString &folder, const QString &startFile = QString());
    // replaces the playlist
    Q_INVOKABLE void playFiles(const QStringList &files, int start = 0);

    Q_INVOKABLE void addSoundfont(const QString &path);
    Q_INVOKABLE void useOnlySoundfont(const QString &path);
    Q_INVOKABLE void removeSoundfont(int index);
    Q_INVOKABLE void moveSoundfont(int index, int delta);
    Q_INVOKABLE void addFolder(const QString &path);
    Q_INVOKABLE void removeFolder(const QString &path);
    Q_INVOKABLE void refreshLibrary();

    // A file was moved to target, or deleted if target is empty: the playlist
    // and the SoundFont stack follow.
    void fileGone(const QString &path, const QString &target);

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
    void shuffleChanged();
    void visualizeChanged();
    void levelsChanged();
    void channelsChanged();
    void effectsChanged();
    void visualStyleChanged();
    void colorSchemeChanged();
    void lastFolderChanged();

private:
    struct LoadResult {
        void *synth = nullptr;
        QStringList failed;
        QString log;
        QVector<PresetLoader::Preset> pinned;
        QString prepared;   // the file whose instruments are loaded
    };

    void scheduleReload();
    void reload();
    void onLoaded();
    void prepare(const QString &path);
    void warmUpSoundfonts();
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
    void updatePlaylistItems();
    void updateLevels();
    void updateChannels();
    void resetChannels();
    void updateVisualizeTimer();
    void applyEffects();
    static int playbackEvent(void *data, void *event);
    static int audioCallback(void *data, int len, int nfx, float *fx[], int nout, float *out[]);
    bool updateSpectrum(bool fresh);
    bool updateWaveform(bool fresh);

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
    bool m_shuffle = false;
    QVariantList m_playlistItems;
    bool m_visualize = false;
    double m_level[16] = {};
    QVariantList m_levelList;
    QVariantList m_channels;
    int m_voices = 0;
    QVariantMap m_effects;
    // written by the audio thread in playbackEvent()
    std::atomic<int> m_peak[16];
    std::atomic<bool> m_channelsDirty{false};
    std::atomic<quint32> m_usedChannels{0};
    // no chorus on drum kits: channels whose chorus send is forced to 0
    std::atomic<bool> m_drumChorusOff{true};
    std::atomic<quint32> m_drumGenMask{0};
    QTimer m_levelTimer;
    QElapsedTimer m_trackTimer;     // since the current track was started
    int m_failedTracks = 0;         // in a row

    // audio tap: mono mix of the rendered output, written by the audio thread
    enum { RingSize = 8192, FftSize = 2048, Bands = 32, WavePoints = 256 };
    float m_ring[RingSize] = {};
    std::atomic<quint32> m_ringPos{0};
    quint32 m_lastRingPos = 0;
    int m_visualStyle = 0;
    int m_colorScheme = 0;
    double m_band[Bands] = {};
    double m_bandPeak[Bands] = {};
    double m_waveGain = 4;
    QVariantList m_spectrumList;
    QVariantList m_peakList;
    QVariantList m_waveList;
    QString m_error;
    MidiInfo m_midi;

    bool m_loading = false;
    bool m_reloadPending = false;
    qint64 m_resumeTick = -1;
    qint64 m_pendingSeek = -1;
    bool m_resumePlaying = false;
    QFutureWatcher<LoadResult> m_loadWatcher;
    // instruments kept in memory for the file m_preparedPath
    QVector<PresetLoader::Preset> m_pinned;
    QString m_preparedPath;
    QString m_preparingPath;
    std::atomic<bool> m_abortPrepare{false};
    // background reading of the SoundFonts, waits while instruments are loaded
    QFuture<void> m_warmUp;
    QStringList m_warmFonts;
    std::atomic<bool> m_pauseWarmUp{false};
    std::atomic<bool> m_abortWarmUp{false};
    QTimer m_reloadTimer;
    QTimer m_pollTimer;
    QTimer m_driverIdleTimer;
};

#endif // KLANGFONT_H
