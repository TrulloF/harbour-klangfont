#ifndef MIDIINFO_H
#define MIDIINFO_H

#include <QString>
#include <QVector>

// Tempo map of a Standard MIDI File, for converting player ticks to seconds.
class MidiInfo
{
public:
    bool load(const QString &path);

    bool isValid() const { return m_valid; }
    qint64 totalTicks() const { return m_totalTicks; }
    double duration() const { return tickToSeconds(m_totalTicks); }
    double tickToSeconds(qint64 tick) const;
    qint64 secondsToTick(double seconds) const;

private:
    struct Tempo { qint64 tick; double usPerQuarter; };
    QVector<Tempo> m_tempo;
    int m_division = 480;
    double m_smpteTicksPerSecond = 0; // > 0 for SMPTE time division
    qint64 m_totalTicks = 0;
    bool m_valid = false;
};

#endif // MIDIINFO_H
