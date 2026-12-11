#include "klangfont.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QStandardPaths>
#include <QUrl>
#include <QtConcurrent>
#include <QDebug>

namespace {

QMutex logMutex;
QStringList logLines;

void fluidLog(int level, const char *message, void *)
{
    Q_UNUSED(level)
    qWarning("fluidsynth: %s", message);
    QMutexLocker lock(&logMutex);
    logLines << QString::fromUtf8(message);
    while (logLines.size() > 10)
        logLines.removeFirst();
}

QString takeLastLog()
{
    QMutexLocker lock(&logMutex);
    const QString last = logLines.isEmpty() ? QString() : logLines.last();
    logLines.clear();
    return last;
}

QString configFile()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/klangfont.conf");
}

const QStringList systemFolders = {
    QStringLiteral("/usr/share/sounds/sf2"),
    QStringLiteral("/usr/share/sounds/sf3"),
};

} // namespace

Klangfont::Klangfont(QObject *parent)
    : QObject(parent)
    , m_store(configFile(), QSettings::IniFormat)
{
    m_soundfonts = m_store.value(QStringLiteral("soundfonts")).toStringList();
    m_folders = m_store.value(QStringLiteral("folders")).toStringList();
    m_playlist = m_store.value(QStringLiteral("playlist")).toStringList();
    m_current = m_playlist.isEmpty() ? -1
              : qBound(0, m_store.value(QStringLiteral("current"), 0).toInt(), m_playlist.size() - 1);
    m_gain = m_store.value(QStringLiteral("gain"), 0.3).toDouble();
    m_repeat = m_store.value(QStringLiteral("repeat"), false).toBool();

    m_reloadTimer.setSingleShot(true);
    m_reloadTimer.setInterval(400);
    connect(&m_reloadTimer, &QTimer::timeout, this, &Klangfont::reload);

    m_pollTimer.setInterval(250);
    connect(&m_pollTimer, &QTimer::timeout, this, &Klangfont::poll);

    // keep the PulseAudio stream briefly after pausing, so the player can
    // finish its stop handling; then release it
    m_driverIdleTimer.setSingleShot(true);
    m_driverIdleTimer.setInterval(2000);
    connect(&m_driverIdleTimer, &QTimer::timeout, this, [this]() {
        if (m_state != Playing)
            deleteDriver();
    });

    connect(&m_loadWatcher, &QFutureWatcher<LoadResult>::finished, this, &Klangfont::onLoaded);

    refreshLibrary();

    if (!m_api.load()) {
        m_error = tr("FluidSynth ist nicht installiert. Bitte das Paket „fluidsynth“ aus SailfishOS:Chum installieren.");
        return;
    }

    m_api.set_log_function(FLUID_ERR_, fluidLog, nullptr);
    m_api.set_log_function(FLUID_WARN_, nullptr, nullptr);
    m_api.set_log_function(FLUID_INFO_, nullptr, nullptr);
    m_api.set_log_function(FLUID_DBG_, nullptr, nullptr);

    m_settings = m_api.new_settings();
    m_api.settings_setstr(m_settings, "audio.driver", "pulseaudio");
    m_api.settings_setstr(m_settings, "audio.pulseaudio.media-role", "x-maemo");
    m_api.settings_setint(m_settings, "audio.period-size", 1024);
    m_api.settings_setint(m_settings, "audio.periods", 8);
    m_api.settings_setnum(m_settings, "synth.sample-rate", 48000.0);
    // Load samples only for the presets in use: big SoundFonts would
    // otherwise need several times their size in RAM.
    m_api.settings_setint(m_settings, "synth.dynamic-sample-loading", 1);
    m_api.settings_setnum(m_settings, "synth.gain", m_gain);

    if (!m_soundfonts.isEmpty())
        reload();
}

Klangfont::~Klangfont()
{
    m_loadWatcher.waitForFinished();
    deletePlayer();
    deleteDriver();
    if (m_synth)
        m_api.delete_synth(m_synth);
    if (m_settings)
        m_api.delete_settings(m_settings);
}

QString Klangfont::title() const
{
    if (m_current < 0 || m_current >= m_playlist.size())
        return QString();
    return QFileInfo(m_playlist.at(m_current)).completeBaseName();
}

void Klangfont::setGain(double gain)
{
    gain = qBound(0.0, gain, 2.0);
    if (qFuzzyCompare(gain, m_gain))
        return;
    m_gain = gain;
    if (m_synth)
        m_api.set_gain(m_synth, float(gain));
    m_store.setValue(QStringLiteral("gain"), gain);
    emit gainChanged();
}

void Klangfont::setRepeat(bool repeat)
{
    if (repeat == m_repeat)
        return;
    m_repeat = repeat;
    m_store.setValue(QStringLiteral("repeat"), repeat);
    emit repeatChanged();
}

// ---------------------------------------------------------------- soundfonts

void Klangfont::addSoundfont(const QString &path)
{
    if (path.isEmpty() || m_soundfonts.contains(path))
        return;
    m_soundfonts.prepend(path); // a new SoundFont gets the highest priority
    addFolder(QFileInfo(path).absolutePath());
    saveSoundfonts();
}

void Klangfont::useOnlySoundfont(const QString &path)
{
    if (m_soundfonts == QStringList{path})
        return;
    m_soundfonts = QStringList{path};
    addFolder(QFileInfo(path).absolutePath());
    saveSoundfonts();
}

void Klangfont::removeSoundfont(int index)
{
    if (index < 0 || index >= m_soundfonts.size())
        return;
    m_soundfonts.removeAt(index);
    saveSoundfonts();
}

void Klangfont::moveSoundfont(int index, int delta)
{
    const int to = index + delta;
    if (index < 0 || index >= m_soundfonts.size() || to < 0 || to >= m_soundfonts.size())
        return;
    m_soundfonts.move(index, to);
    saveSoundfonts();
}

void Klangfont::saveSoundfonts()
{
    m_store.setValue(QStringLiteral("soundfonts"), m_soundfonts);
    emit soundfontsChanged();
    refreshLibrary();
    scheduleReload();
}

void Klangfont::addFolder(const QString &path)
{
    const QString folder = QDir::cleanPath(path);
    if (folder.isEmpty() || m_folders.contains(folder) || systemFolders.contains(folder))
        return;
    m_folders.append(folder);
    m_store.setValue(QStringLiteral("folders"), m_folders);
    refreshLibrary();
}

void Klangfont::removeFolder(const QString &path)
{
    if (m_folders.removeAll(path) > 0) {
        m_store.setValue(QStringLiteral("folders"), m_folders);
        refreshLibrary();
    }
}

void Klangfont::refreshLibrary()
{
    QVariantList library;
    const QStringList folders = m_folders + systemFolders;
    for (const QString &folder : folders) {
        const QFileInfoList files = QDir(folder).entryInfoList(
                    {QStringLiteral("*.sf2"), QStringLiteral("*.sf3"),
                     QStringLiteral("*.SF2"), QStringLiteral("*.SF3")},
                    QDir::Files | QDir::Readable, QDir::Name | QDir::IgnoreCase);
        for (const QFileInfo &fi : files) {
            QVariantMap entry;
            entry.insert(QStringLiteral("path"), fi.absoluteFilePath());
            entry.insert(QStringLiteral("name"), fi.completeBaseName());
            entry.insert(QStringLiteral("folder"), folder);
            entry.insert(QStringLiteral("size"), double(fi.size()));
            entry.insert(QStringLiteral("rank"), m_soundfonts.indexOf(fi.absoluteFilePath()));
            entry.insert(QStringLiteral("removable"), !systemFolders.contains(folder));
            library.append(entry);
        }
    }
    m_library = library;
    emit libraryChanged();
}

// ------------------------------------------------------------ synth loading

void Klangfont::scheduleReload()
{
    if (available())
        m_reloadTimer.start();
}

void Klangfont::reload()
{
    if (!available())
        return;
    if (m_loadWatcher.isRunning()) {
        m_reloadPending = true;
        return;
    }

    if (m_player && m_state != Stopped) {
        m_resumeTick = m_pendingSeek >= 0 ? m_pendingSeek
                                          : m_api.player_get_current_tick(m_player);
        m_resumePlaying = m_state == Playing;
    }
    m_pendingSeek = -1;
    deletePlayer();
    deleteDriver();

    void *oldSynth = m_synth;
    m_synth = nullptr;
    m_loading = true;
    emit loadingChanged();

    const FluidApi *api = &m_api;
    void *settings = m_settings;
    const QStringList fonts = m_soundfonts;
    m_loadWatcher.setFuture(QtConcurrent::run([api, settings, oldSynth, fonts]() {
        LoadResult result;
        if (oldSynth)
            api->delete_synth(oldSynth);
        if (fonts.isEmpty())
            return result;
        result.synth = api->new_synth(settings);
        if (!result.synth) {
            result.failed = fonts;
        } else {
            // fluid_synth_sfload puts each SoundFont on top of the stack:
            // load the lowest priority first
            for (int i = fonts.size() - 1; i >= 0; --i) {
                if (api->sfload(result.synth, QFile::encodeName(fonts.at(i)).constData(), 1) == FLUID_FAILED_)
                    result.failed << fonts.at(i);
            }
        }
        result.log = takeLastLog();
        return result;
    }));
}

void Klangfont::onLoaded()
{
    const LoadResult result = m_loadWatcher.result();
    m_synth = result.synth;
    m_loading = false;
    emit loadingChanged();

    if (!result.failed.isEmpty()) {
        QStringList names;
        for (const QString &f : result.failed)
            names << QFileInfo(f).fileName();
        QString message = tr("SoundFont konnte nicht geladen werden: %1").arg(names.join(QStringLiteral(", ")));
        if (!result.log.isEmpty())
            message += QStringLiteral(" (") + result.log + QLatin1Char(')');
        setError(message);
    }
    if (m_synth)
        m_api.set_gain(m_synth, float(m_gain));

    if (m_reloadPending) {
        m_reloadPending = false;
        reload();
        return;
    }

    if (m_resumeTick >= 0 && m_current >= 0 && m_synth) {
        const qint64 tick = m_resumeTick;
        m_resumeTick = -1;
        startTrack(m_current, tick, m_resumePlaying);
    } else {
        m_resumeTick = -1;
        if (!m_synth && m_state != Stopped)
            stop();
    }
}

// ----------------------------------------------------------------- playlist

void Klangfont::addFiles(const QStringList &paths, bool playFirst)
{
    const int first = m_playlist.size();
    for (const QString &p : paths) {
        const QString path = p.startsWith(QLatin1String("file://")) ? QUrl(p).toLocalFile() : p;
        if (QFileInfo(path).isFile())
            m_playlist.append(QFileInfo(path).absoluteFilePath());
    }
    if (m_playlist.size() == first)
        return;
    savePlaylist();
    emit playlistChanged();
    if (playFirst)
        playIndex(first);
    else if (m_current < 0)
        setCurrent(first);
}

void Klangfont::removeFile(int index)
{
    if (index < 0 || index >= m_playlist.size())
        return;
    if (index == m_current) {
        stop();
        m_playlist.removeAt(index);
        setCurrent(m_playlist.isEmpty() ? -1 : qMin(index, m_playlist.size() - 1));
    } else {
        m_playlist.removeAt(index);
        if (index < m_current)
            setCurrent(m_current - 1);
    }
    savePlaylist();
    emit playlistChanged();
}

void Klangfont::clearPlaylist()
{
    stop();
    m_playlist.clear();
    setCurrent(-1);
    savePlaylist();
    emit playlistChanged();
}

void Klangfont::savePlaylist()
{
    m_store.setValue(QStringLiteral("playlist"), m_playlist);
    m_store.setValue(QStringLiteral("current"), m_current);
}

void Klangfont::setCurrent(int index)
{
    if (index == m_current)
        return;
    m_current = index;
    m_store.setValue(QStringLiteral("current"), m_current);
    emit currentIndexChanged();
}

// ----------------------------------------------------------------- playback

void Klangfont::startTrack(int index, qint64 startTick, bool play)
{
    if (index < 0 || index >= m_playlist.size()) {
        stop();
        return;
    }
    deletePlayer();
    setCurrent(index);
    const QString path = m_playlist.at(index);

    m_midi.load(path);
    m_duration = m_midi.isValid() ? m_midi.duration() : 0;
    emit durationChanged();
    m_position = m_midi.isValid() ? m_midi.tickToSeconds(startTick) : 0;
    emit positionChanged();

    if (m_loading) {
        // started again from onLoaded()
        m_resumeTick = startTick;
        m_resumePlaying = play;
        setState(play ? Playing : Paused);
        return;
    }
    if (!m_synth) {
        setError(m_soundfonts.isEmpty() ? tr("Keine SoundFont ausgewählt.")
                                        : tr("Die SoundFonts konnten nicht geladen werden."));
        setState(Stopped);
        return;
    }

    m_api.system_reset(m_synth);
    m_player = m_api.new_player(m_synth);
    if (!m_player || m_api.player_add(m_player, QFile::encodeName(path).constData()) != FLUID_OK_) {
        setError(tr("Datei kann nicht gelesen werden: %1").arg(QFileInfo(path).fileName()));
        deletePlayer();
        setState(Stopped);
        return;
    }

    m_pendingSeek = startTick > 0 ? startTick : -1;
    if (play) {
        m_driverIdleTimer.stop();
        ensureDriver();
        m_api.player_play(m_player);
        if (m_pendingSeek >= 0) {
            m_api.player_seek(m_player, int(m_pendingSeek));
            m_pendingSeek = -1;
        }
        setState(Playing);
    } else {
        setState(Paused);
    }
}

void Klangfont::playIndex(int index)
{
    if (!available())
        return;
    startTrack(index, 0, true);
}

void Klangfont::playPause()
{
    if (!available())
        return;
    if (m_loading && m_resumeTick >= 0) {
        m_resumePlaying = !m_resumePlaying;
        setState(m_resumePlaying ? Playing : Paused);
        return;
    }
    switch (m_state) {
    case Playing:
        if (m_player) {
            m_api.player_stop(m_player);
            m_api.all_sounds_off(m_synth, -1);
        }
        setState(Paused);
        m_driverIdleTimer.start();
        break;
    case Paused:
        if (!m_player) {
            startTrack(m_current, m_pendingSeek > 0 ? m_pendingSeek : 0, true);
            break;
        }
        m_driverIdleTimer.stop();
        ensureDriver();
        m_api.player_play(m_player);
        if (m_pendingSeek >= 0) {
            m_api.player_seek(m_player, int(m_pendingSeek));
            m_pendingSeek = -1;
        }
        setState(Playing);
        break;
    case Stopped:
        if (!m_playlist.isEmpty())
            playIndex(m_current >= 0 ? m_current : 0);
        break;
    }
}

void Klangfont::stop()
{
    m_resumeTick = -1;
    m_pendingSeek = -1;
    deletePlayer();
    deleteDriver();
    if (m_position != 0) {
        m_position = 0;
        emit positionChanged();
    }
    setState(Stopped);
}

void Klangfont::next()
{
    if (m_current + 1 < m_playlist.size())
        startTrack(m_current + 1, 0, m_state != Paused);
    else if (m_repeat && !m_playlist.isEmpty())
        startTrack(0, 0, m_state != Paused);
    else
        stop();
}

void Klangfont::previous()
{
    if (m_position > 3 || m_current <= 0)
        seek(0);
    else
        startTrack(m_current - 1, 0, m_state != Paused);
}

void Klangfont::seek(double seconds)
{
    if (m_current < 0)
        return;
    const qint64 tick = m_midi.isValid()
            ? qBound<qint64>(0, m_midi.secondsToTick(seconds), qMax<qint64>(0, m_midi.totalTicks() - 1))
            : 0;
    if (m_state == Playing && m_player) {
        m_api.player_seek(m_player, int(tick));
    } else if (m_loading && m_resumeTick >= 0) {
        m_resumeTick = tick;
    } else if (m_state == Stopped) {
        startTrack(m_current, tick, false);
    } else {
        m_pendingSeek = tick;
    }
    m_position = m_midi.isValid() ? m_midi.tickToSeconds(tick) : 0;
    emit positionChanged();
}

void Klangfont::poll()
{
    if (m_state != Playing || !m_player)
        return;
    if (m_api.player_get_status(m_player) == FLUID_PLAYER_DONE_) {
        next();
        return;
    }
    if (m_midi.isValid()) {
        const double pos = m_midi.tickToSeconds(m_api.player_get_current_tick(m_player));
        if (!qFuzzyCompare(pos + 1, m_position + 1)) {
            m_position = pos;
            emit positionChanged();
        }
    }
}

void Klangfont::deletePlayer()
{
    if (!m_player)
        return;
    m_api.player_stop(m_player);
    m_api.delete_player(m_player);
    m_player = nullptr;
    if (m_synth)
        m_api.all_sounds_off(m_synth, -1);
}

void Klangfont::ensureDriver()
{
    if (!m_driver && m_synth) {
        m_driver = m_api.new_driver(m_settings, m_synth);
        if (!m_driver)
            setError(tr("Audioausgabe konnte nicht geöffnet werden. %1").arg(takeLastLog()));
    }
}

void Klangfont::deleteDriver()
{
    m_driverIdleTimer.stop();
    if (m_driver) {
        m_api.delete_driver(m_driver);
        m_driver = nullptr;
    }
}

void Klangfont::setState(State state)
{
    if (state == Playing)
        m_pollTimer.start();
    else
        m_pollTimer.stop();
    if (state == m_state)
        return;
    m_state = state;
    emit stateChanged();
}

void Klangfont::setError(const QString &error)
{
    qWarning() << "Klangfont:" << error;
    m_error = error;
    emit errorStringChanged();
}

void Klangfont::clearError()
{
    if (m_error.isEmpty() || !available())
        return;
    m_error.clear();
    emit errorStringChanged();
}
