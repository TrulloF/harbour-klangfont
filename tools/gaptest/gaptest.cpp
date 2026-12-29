// Measures whether FluidSynth renders a MIDI file fast enough, without audio
// output: gaptest <old|new> <seconds> <file.mid> <font.sf2>... (top one first)
// "new" loads the instruments first, as Klangfont does. The page cache of the
// SoundFonts is dropped, so that they are really read from the memory card
// (not with KEEP_CACHE=1).
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include "../../src/presetloader.h"

static void dropCache(const QByteArray &file)
{
    const int fd = open(file.constData(), O_RDONLY);
    if (fd < 0) return;
    posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
    close(fd);
}

int main(int argc, char **argv)
{
    if (argc < 5) return 1;
    FluidApi api;
    if (!api.load()) { puts("no fluidsynth"); return 1; }
    for (int l = 1; l <= 4; ++l) api.set_log_function(l, nullptr, nullptr);
    void *settings = api.new_settings();
    api.settings_setnum(settings, "synth.sample-rate", 48000.0);
    api.settings_setint(settings, "synth.dynamic-sample-loading", 1);
    void *synth = api.new_synth(settings);
    api.set_polyphony(synth, 512);
    for (int i = argc - 1; i >= 4; --i)
        if (api.sfload(synth, argv[i], 1) == FLUID_FAILED_) { printf("cannot load %s\n", argv[i]); return 1; }
    if (!getenv("KEEP_CACHE"))
        for (int i = 4; i < argc; ++i) dropCache(argv[i]);

    QElapsedTimer t;
    MidiInfo midi;
    midi.load(QFile::decodeName(argv[3]));
    QVector<PresetLoader::Preset> pinned;
    std::atomic<bool> abort{false};
    t.start();
    if (!strcmp(argv[1], "new"))
        PresetLoader::load(api, synth, midi.setup(), pinned, abort);
    const double pre = t.nsecsElapsed() / 1e6;

    api.system_reset(synth);
    void *player = api.new_player(synth);
    api.player_add(player, argv[3]);
    api.player_play(player);
    const int len = 1024;
    const double period = len * 1000.0 / 48000, buffer = 8 * period;
    float l[len], r[len], *out[2] = {l, r}, *fx[4] = {l, r, l, r};
    double ahead = buffer, gap = 0, worst = 0, sum = 0, lastGap = 0;
    int gaps = 0, slow = 0;
    const int blocks = atoi(argv[2]) * 1000 / period;
    int n = 0;
    for (; n < blocks && api.player_get_status(player) != FLUID_PLAYER_DONE_; ++n) {
        memset(l, 0, sizeof l); memset(r, 0, sizeof r);
        t.start();
        api.synth_process(synth, len, 4, fx, 2, out);
        const double ms = t.nsecsElapsed() / 1e6;
        sum += ms; worst = qMax(worst, ms); slow += ms > period;
        ahead += period - ms;
        if (ahead < 0) { ++gaps; gap -= ahead; ahead = 0; lastGap = n * period / 1000; }
        if (ahead > buffer) ahead = buffer;
    }
    long rss = 0; { QFile f("/proc/self/statm"); f.open(QIODevice::ReadOnly); rss = f.readAll().split(' ').value(1).toLong() * sysconf(_SC_PAGESIZE) >> 20; }
    printf("%s preload %5.0f ms, %2d presets | %2d gaps, %5.0f ms silent, last at %4.1f s | worst block %6.1f ms, %d too slow, load %3.0f %% | %ld MB\n",
           argv[1], pre, pinned.size(), gaps, gap, lastGap, worst, slow, 100 * sum / (n * period), rss);
    api.delete_player(player);
    return 0;
}
