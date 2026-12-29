// Runs the player without its UI, silently: playertest <folder with MIDI files> <font.sf2>...
// Set XDG_CONFIG_HOME to an empty folder, or it changes the app's settings.
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QTimer>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <functional>
#include "../../src/klangfont.h"

static void wait(int ms) { QEventLoop l; QTimer::singleShot(ms, &l, SLOT(quit())); l.exec(); }
static double until(const std::function<bool()> &ok, int ms)
{
    QElapsedTimer t; t.start();
    while (!ok() && t.elapsed() < ms) wait(20);
    return ok() ? t.elapsed() / 1000.0 : -1;
}
static void check(const char *name, bool ok, double value = 0)
{ printf("%s %s (%.2f)\n", ok ? "ok  " : "FAIL", name, value); fflush(stdout); }

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (argc < 3 || qgetenv("XDG_CONFIG_HOME").isEmpty()) return 1;
    { // the settings of an earlier start
        Klangfont k;
        k.setGain(0);
        for (int i = 2; i < argc; ++i) k.addSoundfont(QFile::decodeName(argv[i]));
    }
    for (int i = 2; i < argc; ++i) {
        const int fd = open(argv[i], O_RDONLY);
        posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED); close(fd);
    }
    QElapsedTimer total; total.start();
    {
        Klangfont k;
        const QStringList files = k.midiFiles(QFile::decodeName(argv[1]), false);
        // moving on = the player reports a growing position
        auto plays = [&](int index) { return k.state() == Klangfont::Playing && !k.loading()
                                      && k.currentIndex() == index && k.position() > 0.3; };
        k.playFiles(files, 2);
        double s = until([&]() { return plays(2); }, 25000);
        check("first song starts, cold, s", s >= 0, s);
        double p = k.position(); QElapsedTimer t; t.start(); wait(5000);
        const double drift = t.elapsed() / 1000.0 - (k.position() - p);
        check("5 s play without falling behind, s late", qAbs(drift) < 0.35, drift);
        k.next(); s = until([&]() { return plays(3); }, 25000);
        check("next song, s", s >= 0, s);
        k.next(); wait(30); k.next(); wait(30); k.next(); wait(30); k.previous();
        s = until([&]() { return plays(5); }, 25000);
        check("skipping quickly ends at the right song, s", s >= 0, s);
        k.seek(20); wait(700); check("seek", k.position() > 19.5 && k.position() < 23, k.position());
        k.playIndex(7); wait(20); k.stop();
        s = until([&]() { return !k.loading(); }, 25000); wait(300);
        check("stop while loading stays stopped", s >= 0 && k.state() == Klangfont::Stopped, s);
        k.playIndex(8); wait(20); k.playPause();
        s = until([&]() { return !k.loading(); }, 25000); wait(300);
        check("pause while loading stays paused", s >= 0 && k.state() == Klangfont::Paused, s);
        k.playPause(); s = until([&]() { return plays(8); }, 9000); check("resume", s >= 0, s);
        k.moveSoundfont(1, -1); wait(600);
        s = until([&]() { return plays(8); }, 25000); check("other SoundFont order, goes on, s", s >= 0, s);
        check("no error", k.errorString().isEmpty());
        if (!k.errorString().isEmpty()) puts(qPrintable(k.errorString()));
        k.playIndex(4); wait(10); // quit while loading
        total.restart();
    }
    check("quit while loading, s", true, total.elapsed() / 1000.0);
    return 0;
}
