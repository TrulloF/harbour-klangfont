#include "midiinfo.h"

#include <QFile>
#include <algorithm>
#include <cstring>

namespace {

quint32 readBE(const uchar *p, int bytes)
{
    quint32 v = 0;
    for (int i = 0; i < bytes; ++i)
        v = (v << 8) | p[i];
    return v;
}

quint32 readVar(const uchar *&p, const uchar *end)
{
    quint32 v = 0;
    for (int i = 0; i < 4 && p < end; ++i) {
        const uchar c = *p++;
        v = (v << 7) | (c & 0x7f);
        if (!(c & 0x80))
            break;
    }
    return v;
}

} // namespace

bool MidiInfo::load(const QString &path)
{
    m_valid = false;
    m_tempo.clear();
    m_setup.clear();
    m_totalTicks = 0;
    m_smpteTicksPerSecond = 0;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 32 * 1024 * 1024)
        return false;
    const QByteArray data = file.readAll();

    // RIFF MIDI (.rmi) wraps a normal SMF
    const int start = data.indexOf("MThd");
    if (start < 0 || data.size() < start + 14)
        return false;
    const uchar *base = reinterpret_cast<const uchar *>(data.constData());
    const uchar *end = base + data.size();
    const uchar *p = base + start;
    // Chunk lengths come from the file: never go beyond its end
    auto advance = [&p, end](qint64 bytes) { p = bytes < end - p ? p + bytes : end; };

    const quint32 headerLen = readBE(p + 4, 4);
    const int trackCount = readBE(p + 10, 2);
    const quint16 division = readBE(p + 12, 2);
    if (division & 0x8000) {
        const int fps = -static_cast<qint8>(division >> 8);
        m_smpteTicksPerSecond = double(fps == 29 ? 29.97 : fps) * (division & 0xff);
        if (m_smpteTicksPerSecond <= 0)
            return false;
    } else {
        m_division = division ? division : 480;
    }
    advance(8 + qint64(headerLen));

    for (int t = 0; t < trackCount && end - p >= 8; ++t) {
        if (memcmp(p, "MTrk", 4) != 0) {
            // skip unknown chunk
            advance(8 + qint64(readBE(p + 4, 4)));
            --t;
            continue;
        }
        const quint32 len = readBE(p + 4, 4);
        p += 8;
        const uchar *trackEnd = len < end - p ? p + len : end;
        qint64 tick = 0;
        uchar running = 0;
        while (p < trackEnd) {
            tick += readVar(p, trackEnd);
            if (p >= trackEnd)
                break;
            uchar status = *p;
            if (status & 0x80)
                ++p;
            else
                status = running;
            if (status == 0xff) {
                if (p >= trackEnd)
                    break;
                const uchar type = *p++;
                const quint32 mlen = readVar(p, trackEnd);
                if (type == 0x51 && mlen == 3 && trackEnd - p >= 3 && readBE(p, 3) > 0)
                    m_tempo.append({tick, double(readBE(p, 3))});
                advance(mlen);
                if (type == 0x2f)
                    break;
            } else if (status == 0xf0 || status == 0xf7) {
                const quint32 length = readVar(p, trackEnd);
                if (status == 0xf0 && length > 1 && length <= trackEnd - p && p[length - 1] == 0xf7)
                    m_setup.append({tick, status, 0, 0,
                                    QByteArray(reinterpret_cast<const char *>(p), length - 1)});
                advance(length);
            } else if (status >= 0x80) {
                running = status;
                const uchar kind = status & 0xf0;
                if (kind == 0xc0 && trackEnd - p >= 1)
                    m_setup.append({tick, status, uchar(p[0] & 0x7f), 0, QByteArray()});
                else if (kind == 0xb0 && trackEnd - p >= 2 && (p[0] == 0 || p[0] == 32))
                    m_setup.append({tick, status, p[0], uchar(p[1] & 0x7f), QByteArray()});
                advance((kind == 0xc0 || kind == 0xd0) ? 1 : 2);
            } else {
                break; // corrupt: data byte without running status
            }
        }
        m_totalTicks = std::max(m_totalTicks, tick);
        p = trackEnd;
    }

    std::stable_sort(m_tempo.begin(), m_tempo.end(),
                     [](const Tempo &a, const Tempo &b) { return a.tick < b.tick; });
    std::stable_sort(m_setup.begin(), m_setup.end(),
                     [](const Setup &a, const Setup &b) { return a.tick < b.tick; });
    m_valid = m_totalTicks > 0;
    return m_valid;
}

double MidiInfo::tickToSeconds(qint64 tick) const
{
    if (m_smpteTicksPerSecond > 0)
        return tick / m_smpteTicksPerSecond;
    double seconds = 0;
    qint64 lastTick = 0;
    double usPerQuarter = 500000;
    for (const Tempo &t : m_tempo) {
        if (t.tick >= tick)
            break;
        seconds += (t.tick - lastTick) * usPerQuarter / m_division / 1e6;
        lastTick = t.tick;
        usPerQuarter = t.usPerQuarter;
    }
    return seconds + (tick - lastTick) * usPerQuarter / m_division / 1e6;
}

qint64 MidiInfo::secondsToTick(double seconds) const
{
    if (m_smpteTicksPerSecond > 0)
        return qint64(seconds * m_smpteTicksPerSecond);
    double elapsed = 0;
    qint64 lastTick = 0;
    double usPerQuarter = 500000;
    for (const Tempo &t : m_tempo) {
        const double segment = (t.tick - lastTick) * usPerQuarter / m_division / 1e6;
        if (elapsed + segment >= seconds)
            break;
        elapsed += segment;
        lastTick = t.tick;
        usPerQuarter = t.usPerQuarter;
    }
    return lastTick + qint64((seconds - elapsed) * 1e6 * m_division / usPerQuarter);
}
