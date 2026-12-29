#include "presetloader.h"

bool PresetLoader::load(const FluidApi &api, void *synth, const QVector<MidiInfo::Setup> &setup,
                        QVector<Preset> &pinned, const std::atomic<bool> &abort)
{
    QVector<Preset> used;
    auto pinChannel = [&](int chan) {
        void *preset = api.synth_get_channel_preset(synth, chan);
        void *sfont = preset ? api.preset_get_sfont(preset) : nullptr;
        if (!sfont)
            return;
        const Preset p{api.sfont_get_id(sfont), api.preset_get_banknum(preset), api.preset_get_num(preset)};
        if (!used.contains(p))
            used.append(p);
        if (!pinned.contains(p) && api.pin_preset(synth, p.sfont, p.bank, p.program) == FLUID_OK_)
            pinned.append(p);
    };
    auto pinAll = [&]() {
        for (int chan = 0; chan < 16; ++chan)
            pinChannel(chan);
    };

    // The synth itself runs through the instrument changes, so the presets are
    // chosen from the SoundFont stack exactly as they are during playback.
    api.system_reset(synth);
    pinAll();
    for (const MidiInfo::Setup &e : setup) {
        if (abort)
            return false;
        const int chan = e.status & 0x0f;
        switch (e.status & 0xf0) {
        case 0xb0:
            api.synth_cc(synth, chan, e.data1, e.data2);
            break;
        case 0xc0:
            api.program_change(synth, chan, e.data1);
            pinChannel(chan);
            break;
        case 0xf0: // may reset the synth or turn a channel into a drum channel
            api.synth_sysex(synth, e.sysex.constData(), e.sysex.size(), nullptr, nullptr, nullptr, 0);
            pinAll();
            break;
        }
    }
    api.system_reset(synth);

    // free what only the previous file needed
    for (int i = pinned.size() - 1; i >= 0; --i) {
        const Preset p = pinned.at(i);
        if (!used.contains(p)) {
            api.unpin_preset(synth, p.sfont, p.bank, p.program);
            pinned.removeAt(i);
        }
    }
    return true;
}
