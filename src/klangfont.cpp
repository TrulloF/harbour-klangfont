#include "klangfont.h"
#include "filecache.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QStandardPaths>
#include <QUrl>
#include <QtConcurrent>
#include <QDebug>
#include <QCollator>
#include <QDirIterator>
#include <QStorageInfo>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>
#include <random>
#include <vector>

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
    // named after the app like in all of our apps (klangfont.conf up to 0.7.2)
    const QString file = dir + QStringLiteral("/harbour-klangfont.conf");
    if (!QFileInfo::exists(file))
        QFile::rename(dir + QStringLiteral("/klangfont.conf"), file);
    return file;
}

// Drum kits, timpani and the GM "percussive" group (Tinkle Bell ... Synth
// Drum, Reverse Cymbal): instruments that sound phasey with chorus.
bool isPercussion(const FluidApi &api, void *preset)
{
    if (!preset)
        return false;
    if (api.preset_get_banknum(preset) == DRUM_BANK_)
        return true;
    const int program = api.preset_get_num(preset); // 0-based
    return program == 47 || (program >= 112 && program <= 119);
}

const QStringList midiFilters = {
    QStringLiteral("*.mid"), QStringLiteral("*.midi"), QStringLiteral("*.kar"),
    QStringLiteral("*.rmi"), QStringLiteral("*.smf"),
};
const QStringList soundfontFilters = {QStringLiteral("*.sf2"), QStringLiteral("*.sf3")};

// "Track 2" before "Track 10"
void naturalSort(QFileInfoList &list)
{
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(list.begin(), list.end(), [&collator](const QFileInfo &a, const QFileInfo &b) {
        return collator.compare(a.fileName(), b.fileName()) < 0;
    });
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
    m_shuffle = m_store.value(QStringLiteral("shuffle"), false).toBool();
    m_effects = defaultEffects();
    {
        const QVariantMap stored = m_store.value(QStringLiteral("effects")).toMap();
        for (auto it = stored.constBegin(); it != stored.constEnd(); ++it)
            if (m_effects.contains(it.key()))
                m_effects.insert(it.key(), it.value());
    }
    for (int i = 0; i < 16; ++i) {
        m_peak[i] = 0;
        m_levelList.append(0.0);
    }
    for (int i = 0; i < Bands; ++i) {
        m_spectrumList.append(0.0);
        m_peakList.append(0.0);
    }
    for (int i = 0; i < WavePoints; ++i)
        m_waveList.append(0.0);
    m_visualStyle = qBound(0, m_store.value(QStringLiteral("visualStyle"), 0).toInt(), 2);
    m_colorScheme = qBound(0, m_store.value(QStringLiteral("colorScheme"), 0).toInt(), 2);
    updatePlaylistItems();

    m_levelTimer.setInterval(50);
    connect(&m_levelTimer, &QTimer::timeout, this, &Klangfont::updateLevels);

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
    m_abortPrepare = true;
    m_abortWarmUp = true;
    m_warmUp.waitForFinished();
    m_loadWatcher.waitForFinished();
    if (m_loading) // onLoaded() did not run any more
        m_synth = m_loadWatcher.result().synth;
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

void Klangfont::setShuffle(bool shuffle)
{
    if (shuffle == m_shuffle)
        return;
    m_shuffle = shuffle;
    m_store.setValue(QStringLiteral("shuffle"), shuffle);
    emit shuffleChanged();
}

double Klangfont::playlistDuration() const
{
    double total = 0;
    for (const QVariant &item : m_playlistItems)
        total += item.toMap().value(QStringLiteral("duration")).toDouble();
    return total;
}

void Klangfont::setVisualize(bool visualize)
{
    if (visualize == m_visualize)
        return;
    m_visualize = visualize;
    emit visualizeChanged();
    updateVisualizeTimer();
}

// ------------------------------------------------------------ file browsing

QString Klangfont::lastFolder() const
{
    const QString folder = m_store.value(QStringLiteral("lastFolder")).toString();
    if (!folder.isEmpty() && QFileInfo(folder).isDir())
        return folder;
    const QString music = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    return QFileInfo(music).isDir() ? music : QDir::homePath();
}

void Klangfont::setLastFolder(const QString &folder)
{
    if (folder == m_store.value(QStringLiteral("lastFolder")).toString())
        return;
    m_store.setValue(QStringLiteral("lastFolder"), folder);
    emit lastFolderChanged();
}

QVariantList Klangfont::listDirectory(const QString &path, bool soundfonts) const
{
    QVariantList result;
    QDir dir(path);
    QFileInfoList dirs = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable);
    QFileInfoList files = dir.entryInfoList(soundfonts ? soundfontFilters : midiFilters,
                                            QDir::Files | QDir::Readable);
    naturalSort(dirs);
    naturalSort(files);
    for (const QFileInfo &fi : dirs) {
        result.append(QVariantMap{
            {QStringLiteral("name"), fi.fileName()},
            {QStringLiteral("path"), fi.absoluteFilePath()},
            {QStringLiteral("dir"), true},
            {QStringLiteral("size"), 0.0},
        });
    }
    for (const QFileInfo &fi : files) {
        result.append(QVariantMap{
            {QStringLiteral("name"), fi.fileName()},
            {QStringLiteral("path"), fi.absoluteFilePath()},
            {QStringLiteral("dir"), false},
            {QStringLiteral("size"), double(fi.size())},
        });
    }
    return result;
}

QStringList Klangfont::midiFiles(const QString &path, bool recursive) const
{
    QFileInfoList files;
    if (recursive) {
        QDirIterator it(path, midiFilters, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            files.append(it.fileInfo());
        }
        // natural order by full path, so folders stay together
        QCollator collator;
        collator.setNumericMode(true);
        collator.setCaseSensitivity(Qt::CaseInsensitive);
        std::sort(files.begin(), files.end(), [&collator](const QFileInfo &a, const QFileInfo &b) {
            return collator.compare(a.absoluteFilePath(), b.absoluteFilePath()) < 0;
        });
    } else {
        files = QDir(path).entryInfoList(midiFilters, QDir::Files | QDir::Readable);
        naturalSort(files);
    }
    QStringList paths;
    for (const QFileInfo &fi : files)
        paths << fi.absoluteFilePath();
    return paths;
}

QVariantList Klangfont::places() const
{
    QVariantList result;
    auto add = [&result](const QString &name, const QString &path, const QString &icon) {
        if (QFileInfo(path).isDir())
            result.append(QVariantMap{{QStringLiteral("name"), name},
                                      {QStringLiteral("path"), path},
                                      {QStringLiteral("icon"), icon}});
    };
    add(tr("Musik"), QStandardPaths::writableLocation(QStandardPaths::MusicLocation),
        QStringLiteral("image://theme/icon-m-music"));
    add(tr("Downloads"), QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
        QStringLiteral("image://theme/icon-m-downloads"));
    add(tr("Persönliche Dateien"), QDir::homePath(), QStringLiteral("image://theme/icon-m-home"));
    for (const QStorageInfo &storage : QStorageInfo::mountedVolumes()) {
        const QString root = storage.rootPath();
        if (root.startsWith(QLatin1String("/run/media/")) && storage.isReady()) {
            const QString label = storage.name().isEmpty() ? tr("Speicherkarte")
                                                           : tr("Speicherkarte (%1)").arg(storage.name());
            add(label, root, QStringLiteral("image://theme/icon-m-sd-card"));
        }
    }
    return result;
}

QString Klangfont::parentFolder(const QString &path) const
{
    QDir dir(path);
    if (!dir.cdUp())
        return QString();
    const QString parent = dir.absolutePath();
    // do not leave the places the sandbox lets us read
    if (parent == QLatin1String("/") || parent == QLatin1String("/run/media")
            || parent == QLatin1String("/run/media/defaultuser")
            || parent == QLatin1String("/home"))
        return QString();
    return parent;
}

void Klangfont::playFile(const QString &path)
{
    const int existing = m_playlist.indexOf(path);
    if (existing >= 0) {
        playIndex(existing);
        return;
    }
    addFiles({path}, true);
}

void Klangfont::playFolder(const QString &folder, const QString &startFile)
{
    const QStringList files = midiFiles(folder, false);
    playFiles(files, files.indexOf(startFile));
}

void Klangfont::playFiles(const QStringList &files, int start)
{
    if (files.isEmpty())
        return;
    stop();
    m_playlist = files;
    m_current = -1;
    savePlaylist();
    updatePlaylistItems();
    emit playlistChanged();
    playIndex(qMax(0, start));
}

// FluidSynth's own defaults
QVariantMap Klangfont::defaultEffects() const
{
    return QVariantMap{
        {QStringLiteral("reverbOn"), true},
        {QStringLiteral("reverbRoom"), 0.2},
        {QStringLiteral("reverbDamp"), 0.0},
        {QStringLiteral("reverbWidth"), 0.5},
        {QStringLiteral("reverbLevel"), 0.9},
        {QStringLiteral("chorusOn"), true},
        {QStringLiteral("chorusVoices"), 3},
        {QStringLiteral("chorusLevel"), 2.0},
        {QStringLiteral("chorusSpeed"), 0.3},
        {QStringLiteral("chorusDepth"), 8.0},
        {QStringLiteral("chorusDrums"), false},
        {QStringLiteral("interpolation"), 4},
        {QStringLiteral("polyphony"), 256},
    };
}

void Klangfont::setEffect(const QString &key, const QVariant &value)
{
    setEffects(QVariantMap{{key, value}});
}

void Klangfont::setEffects(const QVariantMap &values)
{
    bool changed = false;
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        if (!m_effects.contains(it.key()) || m_effects.value(it.key()) == it.value())
            continue;
        m_effects.insert(it.key(), it.value());
        changed = true;
    }
    if (!changed)
        return;
    m_store.setValue(QStringLiteral("effects"), m_effects);
    applyEffects();
    emit effectsChanged();
}

void Klangfont::resetEffects()
{
    m_effects = defaultEffects();
    m_store.remove(QStringLiteral("effects"));
    applyEffects();
    emit effectsChanged();
}

void Klangfont::applyEffects()
{
    if (!m_synth)
        return;
    const QVariantMap &e = m_effects;
    auto num = [&e](const char *key) { return e.value(QLatin1String(key)).toDouble(); };
    m_api.reverb_on(m_synth, -1, e.value(QStringLiteral("reverbOn")).toBool());
    m_api.set_reverb_roomsize(m_synth, -1, qBound(0.0, num("reverbRoom"), 1.0));
    m_api.set_reverb_damp(m_synth, -1, qBound(0.0, num("reverbDamp"), 1.0));
    m_api.set_reverb_width(m_synth, -1, qBound(0.0, num("reverbWidth"), 100.0));
    m_api.set_reverb_level(m_synth, -1, qBound(0.0, num("reverbLevel"), 1.0));
    m_api.chorus_on(m_synth, -1, e.value(QStringLiteral("chorusOn")).toBool());
    m_api.set_chorus_nr(m_synth, -1, qBound(0, int(num("chorusVoices")), 99));
    m_api.set_chorus_level(m_synth, -1, qBound(0.0, num("chorusLevel"), 10.0));
    m_api.set_chorus_speed(m_synth, -1, qBound(0.1, num("chorusSpeed"), 5.0));
    m_api.set_chorus_depth(m_synth, -1, qBound(0.0, num("chorusDepth"), 256.0));
    m_api.set_interp_method(m_synth, -1, int(num("interpolation")));
    m_api.set_polyphony(m_synth, qBound(16, int(num("polyphony")), 4096));

    m_drumChorusOff = !e.value(QStringLiteral("chorusDrums")).toBool();
    for (int chan = 0; chan < 16; ++chan) {
        void *preset = m_api.synth_get_channel_preset(m_synth, chan);
        const quint32 bit = 1u << chan;
        if (m_drumChorusOff && isPercussion(m_api, preset)) {
            m_api.set_gen(m_synth, chan, GEN_CHORUSSEND_, -1000.0f);
            m_drumGenMask.fetch_or(bit);
        } else if (m_drumGenMask.load() & bit) {
            m_api.set_gen(m_synth, chan, GEN_CHORUSSEND_, 0.0f);
            m_drumGenMask.fetch_and(~bit);
        }
    }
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
    if (m_loading) {
        m_abortPrepare = true;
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
    m_pauseWarmUp = true;
    m_preparingPath.clear();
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

// Loads the instruments of a MIDI file in the background, then onLoaded()
// starts it. Otherwise the audio thread would read them during playback.
void Klangfont::prepare(const QString &path)
{
    deletePlayer();
    deleteDriver();

    // m_synth is not set while the instruments are read, so that nothing here
    // waits for the synth's lock
    void *synth = m_synth;
    m_synth = nullptr;
    m_loading = true;
    m_pauseWarmUp = true;
    m_abortPrepare = false;
    m_preparingPath = path;
    emit loadingChanged();

    const FluidApi *api = &m_api;
    const std::atomic<bool> *abort = &m_abortPrepare;
    const QVector<PresetLoader::Preset> pinned = m_pinned;
    m_loadWatcher.setFuture(QtConcurrent::run([api, synth, path, pinned, abort]() {
        LoadResult result;
        result.synth = synth;
        result.pinned = pinned;
        MidiInfo midi;
        midi.load(path);
        if (PresetLoader::load(*api, synth, midi.setup(), result.pinned, *abort))
            result.prepared = path;
        return result;
    }));
}

void Klangfont::warmUpSoundfonts()
{
    if (m_warmFonts == m_soundfonts)
        return;
    m_abortWarmUp = true;
    m_warmUp.waitForFinished();
    m_abortWarmUp = false;
    m_warmFonts = m_soundfonts;
    const QStringList fonts = m_soundfonts;
    const std::atomic<bool> *pause = &m_pauseWarmUp;
    const std::atomic<bool> *abort = &m_abortWarmUp;
    m_warmUp = QtConcurrent::run([fonts, pause, abort]() { FileCache::warmUp(fonts, *pause, *abort); });
}

void Klangfont::onLoaded()
{
    const LoadResult result = m_loadWatcher.result();
    m_synth = result.synth;
    m_pinned = result.pinned;
    m_preparedPath = result.prepared;
    m_loading = false;
    m_pauseWarmUp = false;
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
    if (m_synth) {
        m_api.set_gain(m_synth, float(m_gain));
        applyEffects();
    }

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
        // have the current file ready before it is started
        if (m_synth && m_state == Stopped && m_current >= 0 && m_current < m_playlist.size()
                && m_preparedPath != m_playlist.at(m_current))
            prepare(m_playlist.at(m_current));
    }
    if (m_synth && !m_loading)
        warmUpSoundfonts();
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
    updatePlaylistItems();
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
    updatePlaylistItems();
    emit playlistChanged();
}

void Klangfont::fileGone(const QString &path, const QString &target)
{
    bool changed = false;
    for (int i = m_playlist.size() - 1; i >= 0; --i) {
        if (m_playlist.at(i) != path)
            continue;
        if (target.isEmpty()) {
            removeFile(i);
        } else {
            m_playlist[i] = target;
            changed = true;
        }
    }
    if (changed) {
        savePlaylist();
        updatePlaylistItems();
        emit playlistChanged();
    }

    const int rank = m_soundfonts.indexOf(path);
    if (rank >= 0) {
        if (target.isEmpty()) {
            m_soundfonts.removeAt(rank);
        } else {
            m_soundfonts[rank] = target;
            addFolder(QFileInfo(target).absolutePath());
        }
        saveSoundfonts(); // refreshes the library too
    } else {
        refreshLibrary();
    }
}

void Klangfont::clearPlaylist()
{
    stop();
    m_playlist.clear();
    setCurrent(-1);
    savePlaylist();
    updatePlaylistItems();
    emit playlistChanged();
}

void Klangfont::updatePlaylistItems()
{
    QVariantList items;
    MidiInfo info;
    for (const QString &path : m_playlist) {
        const QFileInfo fi(path);
        QVariantMap item;
        item.insert(QStringLiteral("path"), path);
        item.insert(QStringLiteral("title"), fi.completeBaseName());
        item.insert(QStringLiteral("folder"), fi.absoluteDir().dirName());
        item.insert(QStringLiteral("duration"), info.load(path) ? info.duration() : 0.0);
        items.append(item);
    }
    m_playlistItems = items;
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
        if (m_preparingPath != path)
            m_abortPrepare = true;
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

    if (m_preparedPath != path) {
        m_resumeTick = startTick;
        m_resumePlaying = play;
        setState(play ? Playing : Paused);
        prepare(path);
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

    m_api.player_set_playback_callback(m_player, &Klangfont::playbackEvent, this);
    resetChannels();

    m_pendingSeek = startTick > 0 ? startTick : -1;
    if (play) {
        m_driverIdleTimer.stop();
        ensureDriver();
        m_trackTimer.start();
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
    if (m_shuffle && m_playlist.size() > 1) {
        static std::mt19937 rng{std::random_device{}()};
        int index = std::uniform_int_distribution<int>(0, m_playlist.size() - 2)(rng);
        if (index >= m_current)
            ++index;
        startTrack(index, 0, m_state != Paused);
    } else if (m_current + 1 < m_playlist.size())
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
        // A missing or unreadable file is "done" at once. When none of the
        // playlist can be played, do not go round in circles with "repeat".
        const bool failed = !m_midi.isValid() && m_trackTimer.isValid() && m_trackTimer.elapsed() < 2000;
        m_failedTracks = failed ? m_failedTracks + 1 : 0;
        if (m_failedTracks > 0 && m_failedTracks >= m_playlist.size()) {
            m_failedTracks = 0;
            stop();
            setError(tr("Keine Datei der Wiedergabeliste lässt sich abspielen."));
            return;
        }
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
    // The audio thread runs the player's callbacks: it has to be gone before
    // the player is deleted. ensureDriver() opens the output again.
    deleteDriver();
    m_api.player_stop(m_player);
    m_api.delete_player(m_player);
    m_player = nullptr;
    if (m_synth)
        m_api.all_sounds_off(m_synth, -1);
}

void Klangfont::ensureDriver()
{
    if (!m_driver && m_synth) {
        m_driver = m_api.new_driver2(m_settings, &Klangfont::audioCallback, this);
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
    updateVisualizeTimer();
}

// ---------------------------------------------------------------- live view

// Called by the FluidSynth player for every MIDI event, in the audio thread.
int Klangfont::playbackEvent(void *data, void *event)
{
    Klangfont *self = static_cast<Klangfont *>(data);
    const FluidApi &api = self->m_api;
    const int type = api.event_get_type(event);
    const int chan = api.event_get_channel(event);
    if (chan >= 0 && chan < 16) {
        if (type == 0x90) {
            const int velocity = api.event_get_velocity(event);
            if (velocity > 0) {
                // Percussion: cancel the chorus send before the voice starts.
                // Re-applied on every note, as resets clear channel offsets.
                void *preset = api.synth_get_channel_preset(self->m_synth, chan);
                const bool drums = isPercussion(api, preset);
                const quint32 drumBit = 1u << chan;
                if (drums && self->m_drumChorusOff) {
                    api.set_gen(self->m_synth, chan, GEN_CHORUSSEND_, -1000.0f);
                    self->m_drumGenMask.fetch_or(drumBit);
                } else if (self->m_drumGenMask.load(std::memory_order_relaxed) & drumBit) {
                    api.set_gen(self->m_synth, chan, GEN_CHORUSSEND_, 0.0f);
                    self->m_drumGenMask.fetch_and(~drumBit);
                }
                if (velocity > self->m_peak[chan].load(std::memory_order_relaxed))
                    self->m_peak[chan].store(velocity, std::memory_order_relaxed);
                const quint32 bit = 1u << chan;
                if (!(self->m_usedChannels.fetch_or(bit) & bit))
                    self->m_channelsDirty = true;
            }
        } else if (type == 0xc0) {
            self->m_channelsDirty = true;
        } else if (type == 0xb0) {
            const int control = api.event_get_control(event);
            if (control == 0 || control == 32)
                self->m_channelsDirty = true;
        }
    }
    return api.synth_handle_midi_event(self->m_synth, event);
}

// Renders audio for the PulseAudio driver (audio thread) and keeps a mono
// copy for the spectrum and oscilloscope views.
int Klangfont::audioCallback(void *data, int len, int, float *[], int nout, float *out[])
{
    Klangfont *self = static_cast<Klangfont *>(data);
    if (nout < 2)
        return FLUID_FAILED_;
    for (int i = 0; i < nout; ++i)
        std::memset(out[i], 0, sizeof(float) * len);
    // mix reverb and chorus into the same output buffers
    float *fx[4] = {out[0], out[1], out[0], out[1]};
    const int result = self->m_api.synth_process(self->m_synth, len, 4, fx, 2, out);

    quint32 pos = self->m_ringPos.load(std::memory_order_relaxed);
    for (int i = 0; i < len; ++i, ++pos)
        self->m_ring[pos & (RingSize - 1)] = 0.5f * (out[0][i] + out[1][i]);
    self->m_ringPos.store(pos, std::memory_order_release);
    return result;
}

void Klangfont::setVisualStyle(int style)
{
    style = ((style % 3) + 3) % 3;
    if (style == m_visualStyle)
        return;
    m_visualStyle = style;
    m_store.setValue(QStringLiteral("visualStyle"), style);
    emit visualStyleChanged();
    updateVisualizeTimer();
}

void Klangfont::setColorScheme(int scheme)
{
    scheme = qBound(0, scheme, 2);
    if (scheme == m_colorScheme)
        return;
    m_colorScheme = scheme;
    m_store.setValue(QStringLiteral("colorScheme"), scheme);
    emit colorSchemeChanged();
}

bool Klangfont::updateSpectrum(bool fresh)
{
    static const double sampleRate = 48000.0;
    static std::vector<std::complex<float>> twiddle;
    static std::vector<float> window;
    if (twiddle.empty()) {
        for (int i = 0; i < FftSize / 2; ++i)
            twiddle.push_back(std::polar(1.0f, float(-2 * M_PI * i / FftSize)));
        for (int i = 0; i < FftSize; ++i)
            window.push_back(float(0.5 - 0.5 * std::cos(2 * M_PI * i / (FftSize - 1))));
    }

    double target[Bands] = {};
    if (fresh) {
        std::vector<std::complex<float>> x(FftSize);
        const quint32 end = m_lastRingPos;
        // bit-reversed load
        for (int i = 0, j = 0; i < FftSize; ++i) {
            x[j] = m_ring[(end - FftSize + i) & (RingSize - 1)] * window[i];
            int bit = FftSize >> 1;
            for (; j & bit; bit >>= 1)
                j ^= bit;
            j |= bit;
        }
        for (int size = 2; size <= FftSize; size <<= 1) {
            const int half = size / 2, step = FftSize / size;
            for (int start = 0; start < FftSize; start += size) {
                for (int k = 0; k < half; ++k) {
                    const std::complex<float> t = twiddle[k * step] * x[start + k + half];
                    x[start + k + half] = x[start + k] - t;
                    x[start + k] += t;
                }
            }
        }
        // logarithmic bands from 40 Hz to 16 kHz
        const double binHz = sampleRate / FftSize;
        for (int b = 0; b < Bands; ++b) {
            const double lo = 40.0 * std::pow(400.0, double(b) / Bands);
            const double hi = 40.0 * std::pow(400.0, double(b + 1) / Bands);
            const int k0 = qBound(1, int(lo / binHz), FftSize / 2 - 1);
            const int k1 = qBound(k0, int(hi / binHz), FftSize / 2 - 1);
            float mag = 0;
            for (int k = k0; k <= k1; ++k)
                mag = std::max(mag, std::abs(x[k]));
            // Hann window: amplitude = 4 |X| / N
            const double db = 20.0 * std::log10(4.0 * mag / FftSize + 1e-9);
            target[b] = qBound(0.0, (db + 72.0) / 66.0, 1.0);
        }
    }

    bool any = false;
    for (int b = 0; b < Bands; ++b) {
        double v = m_band[b];
        v = target[b] > v ? 0.35 * v + 0.65 * target[b] : std::max(target[b], v * 0.86);
        if (v < 0.01)
            v = 0;
        m_band[b] = v;
        m_bandPeak[b] = v >= m_bandPeak[b] ? v : std::max(0.0, m_bandPeak[b] - 0.015);
        any = any || v > 0 || m_bandPeak[b] > 0;
        m_spectrumList[b] = v;
        m_peakList[b] = m_bandPeak[b];
    }
    return any;
}

bool Klangfont::updateWaveform(bool fresh)
{
    bool any = false;
    if (fresh) {
        const quint32 end = m_lastRingPos;
        const int span = WavePoints * 2;
        const int window = 2048;
        auto sample = [this, end, window](int i) {
            return m_ring[(end - window + i) & (RingSize - 1)];
        };
        // trigger on a rising zero crossing for a steady picture
        int start = 0;
        for (int i = 0; i < window - span - 1; ++i) {
            if (sample(i) <= 0 && sample(i + 1) > 0) {
                start = i;
                break;
            }
        }
        float peak = 0;
        for (int i = 0; i < span; ++i)
            peak = std::max(peak, std::fabs(sample(start + i)));
        // automatic gain, so quiet passages stay visible
        const double gain = 0.85 / std::max(0.02f, peak);
        m_waveGain = gain < m_waveGain ? gain : 0.97 * m_waveGain + 0.03 * gain;
        for (int i = 0; i < WavePoints; ++i) {
            const double v = 0.5 * (sample(start + 2 * i) + sample(start + 2 * i + 1)) * m_waveGain;
            m_waveList[i] = qBound(-1.0, v, 1.0);
            any = any || std::fabs(v) > 0.01;
        }
    } else {
        for (int i = 0; i < WavePoints; ++i) {
            const double v = m_waveList[i].toDouble() * 0.7;
            m_waveList[i] = std::fabs(v) < 0.01 ? 0.0 : v;
            any = any || v != 0;
        }
    }
    return any;
}

void Klangfont::updateVisualizeTimer()
{
    if (m_visualize && m_state == Playing) {
        if (!m_levelTimer.isActive())
            m_levelTimer.start();
    }
    // otherwise updateLevels() stops the timer once the bars have fallen
}

void Klangfont::updateLevels()
{
    bool any = false;
    for (int i = 0; i < 16; ++i) {
        const int peak = m_peak[i].exchange(0, std::memory_order_relaxed);
        double level = std::max(m_level[i] * 0.84, peak / 127.0);
        if (level < 0.02)
            level = 0;
        any = any || level > 0;
        m_level[i] = level;
        m_levelList[i] = level;
    }
    const quint32 pos = m_ringPos.load(std::memory_order_acquire);
    const bool fresh = pos != m_lastRingPos;
    m_lastRingPos = pos;
    if (m_visualStyle == 1)
        any = updateSpectrum(fresh) || any;
    else if (m_visualStyle == 2)
        any = updateWaveform(fresh) || any;
    m_voices = m_synth ? m_api.synth_get_active_voice_count(m_synth) : 0;
    emit levelsChanged();
    if (m_channelsDirty.exchange(false))
        updateChannels();
    if (!any && (m_state != Playing || !m_visualize))
        m_levelTimer.stop();
}

void Klangfont::resetChannels()
{
    m_usedChannels = 0;
    for (int i = 0; i < 16; ++i)
        m_peak[i] = 0;
    updateChannels();
    m_channelsDirty = true;
}

void Klangfont::updateChannels()
{
    QVariantList channels;
    const quint32 used = m_usedChannels.load();
    for (int chan = 0; chan < 16; ++chan) {
        QVariantMap entry;
        entry.insert(QStringLiteral("channel"), chan + 1);
        entry.insert(QStringLiteral("used"), bool(used & (1u << chan)));
        entry.insert(QStringLiteral("drums"), chan == 9);
        void *preset = m_synth ? m_api.synth_get_channel_preset(m_synth, chan) : nullptr;
        if (preset) {
            entry.insert(QStringLiteral("name"), QString::fromUtf8(m_api.preset_get_name(preset)).trimmed());
            entry.insert(QStringLiteral("bank"), m_api.preset_get_banknum(preset));
            entry.insert(QStringLiteral("program"), m_api.preset_get_num(preset));
            void *sfont = m_api.preset_get_sfont(preset);
            const char *sfname = sfont ? m_api.sfont_get_name(sfont) : nullptr;
            entry.insert(QStringLiteral("soundfont"),
                         sfname ? QFileInfo(QFile::decodeName(sfname)).completeBaseName() : QString());
        } else {
            entry.insert(QStringLiteral("name"), QString());
            entry.insert(QStringLiteral("bank"), -1);
            entry.insert(QStringLiteral("program"), -1);
            entry.insert(QStringLiteral("soundfont"), QString());
        }
        channels.append(entry);
    }
    m_channels = channels;
    emit channelsChanged();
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
