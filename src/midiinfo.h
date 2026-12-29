#ifndef MIDIINFO_H
#define MIDIINFO_H

#include <QByteArray>
#include <QString>
#include <QVector>

// Tempo map of a Standard MIDI File, for converting player ticks to seconds,
// and the events that select its instruments.
class MidiInfo
{
public:
    // bank select, program change or SysEx (without F0 and F7)
    struct Setup {
        qint64 tick;
        uchar status;
        uchar data1;
        uchar data2;
        QByteArray sysex;
    };

    bool load(const QString &path);

    bool isValid() const { return m_valid; }
    qint64 totalTicks() const { return m_totalTicks; }
    double duration() const { return tickToSeconds(m_totalTicks); }
    double tickToSeconds(qint64 tick) const;
    qint64 secondsToTick(double seconds) const;

    const QVector<Setup> &setup() const { return m_setup; } // in playing order

private:
    struct Tempo { qint64 tick; double usPerQuarter; };
    QVector<Tempo> m_tempo;
    QVector<Setup> m_setup;
    int m_division = 480;
    double m_smpteTicksPerSecond = 0; // > 0 for SMPTE time division
    qint64 m_totalTicks = 0;
    bool m_valid = false;
};

#endif // MIDIINFO_H
