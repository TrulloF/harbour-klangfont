#ifndef PRESETLOADER_H
#define PRESETLOADER_H

#include <QVector>

#include <atomic>

#include "fluidapi.h"
#include "midiinfo.h"

// Loads the samples of all instruments a MIDI file selects before it is
// played. With synth.dynamic-sample-loading FluidSynth reads them from the
// SoundFont when an instrument is selected, which happens in the audio thread
// during playback and leaves gaps in the sound.
class PresetLoader
{
public:
    struct Preset {
        int sfont;
        int bank;
        int program;
        bool operator==(const Preset &o) const
        { return sfont == o.sfont && bank == o.bank && program == o.program; }
    };

    // Blocks while reading; no player or audio driver may use the synth.
    // pinned: the presets kept in memory so far, updated to those of this file.
    // Returns false when it was aborted; the presets loaded so far stay.
    static bool load(const FluidApi &api, void *synth, const QVector<MidiInfo::Setup> &setup,
                     QVector<Preset> &pinned, const std::atomic<bool> &abort);
};

#endif // PRESETLOADER_H
