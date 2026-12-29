#ifndef FLUIDAPI_H
#define FLUIDAPI_H

// The few libfluidsynth (ABI .so.3) functions Klangfont uses, resolved at
// runtime with dlopen. This keeps the build independent of fluidsynth-devel,
// which is only available from SailfishOS:Chum.

#include <dlfcn.h>

enum {
    FLUID_OK_ = 0,
    FLUID_FAILED_ = -1,
    FLUID_PLAYER_READY_ = 0,
    FLUID_PLAYER_PLAYING_ = 1,
    FLUID_PLAYER_STOPPING_ = 2,
    FLUID_PLAYER_DONE_ = 3,
    FLUID_ERR_ = 1,
    FLUID_WARN_ = 2,
    FLUID_INFO_ = 3,
    FLUID_DBG_ = 4,
    GEN_CHORUSSEND_ = 15,   // SoundFont generator, in 0.1 % units
    DRUM_BANK_ = 128
};

typedef void (*FluidLogFn)(int level, const char *message, void *data);
typedef int (*FluidEventFn)(void *data, void *event);
typedef int (*FluidAudioFn)(void *data, int len, int nfx, float *fx[], int nout, float *out[]);

struct FluidApi
{
    void *handle = nullptr;

    void *(*new_settings)() = nullptr;
    void (*delete_settings)(void *) = nullptr;
    int (*settings_setint)(void *, const char *, int) = nullptr;
    int (*settings_setnum)(void *, const char *, double) = nullptr;
    int (*settings_setstr)(void *, const char *, const char *) = nullptr;

    void *(*new_synth)(void *settings) = nullptr;
    void (*delete_synth)(void *) = nullptr;
    int (*sfload)(void *synth, const char *file, int resetPresets) = nullptr;
    void (*set_gain)(void *synth, float gain) = nullptr;
    int (*all_sounds_off)(void *synth, int chan) = nullptr;
    int (*system_reset)(void *synth) = nullptr;

    void *(*new_driver)(void *settings, void *synth) = nullptr;
    void (*delete_driver)(void *) = nullptr;
    void *(*new_driver2)(void *settings, FluidAudioFn fn, void *data) = nullptr;
    int (*synth_process)(void *synth, int len, int nfx, float *fx[], int nout, float *out[]) = nullptr;

    void *(*new_player)(void *synth) = nullptr;
    void (*delete_player)(void *) = nullptr;
    int (*player_add)(void *, const char *) = nullptr;
    int (*player_play)(void *) = nullptr;
    int (*player_stop)(void *) = nullptr;
    int (*player_get_status)(void *) = nullptr;
    int (*player_seek)(void *, int ticks) = nullptr;
    int (*player_get_current_tick)(void *) = nullptr;
    int (*player_get_total_ticks)(void *) = nullptr;

    FluidLogFn (*set_log_function)(int level, FluidLogFn fn, void *data) = nullptr;

    int (*player_set_playback_callback)(void *player, FluidEventFn fn, void *data) = nullptr;
    int (*synth_handle_midi_event)(void *synth, void *event) = nullptr;
    int (*event_get_type)(const void *event) = nullptr;
    int (*event_get_channel)(const void *event) = nullptr;
    int (*event_get_velocity)(const void *event) = nullptr;
    int (*event_get_control)(const void *event) = nullptr;
    void *(*synth_get_channel_preset)(void *synth, int chan) = nullptr;
    const char *(*preset_get_name)(void *preset) = nullptr;
    int (*preset_get_banknum)(void *preset) = nullptr;
    int (*preset_get_num)(void *preset) = nullptr;
    void *(*preset_get_sfont)(void *preset) = nullptr;
    const char *(*sfont_get_name)(void *sfont) = nullptr;
    int (*synth_get_active_voice_count)(void *synth) = nullptr;

    int (*reverb_on)(void *synth, int fxGroup, int on) = nullptr;
    int (*set_reverb_roomsize)(void *synth, int fxGroup, double value) = nullptr;
    int (*set_reverb_damp)(void *synth, int fxGroup, double value) = nullptr;
    int (*set_reverb_width)(void *synth, int fxGroup, double value) = nullptr;
    int (*set_reverb_level)(void *synth, int fxGroup, double value) = nullptr;
    int (*chorus_on)(void *synth, int fxGroup, int on) = nullptr;
    int (*set_chorus_nr)(void *synth, int fxGroup, int nr) = nullptr;
    int (*set_chorus_level)(void *synth, int fxGroup, double value) = nullptr;
    int (*set_chorus_speed)(void *synth, int fxGroup, double value) = nullptr;
    int (*set_chorus_depth)(void *synth, int fxGroup, double value) = nullptr;
    int (*set_interp_method)(void *synth, int chan, int method) = nullptr;
    int (*set_polyphony)(void *synth, int polyphony) = nullptr;
    int (*set_gen)(void *synth, int chan, int param, float value) = nullptr;

    int (*sfont_get_id)(void *sfont) = nullptr;
    int (*pin_preset)(void *synth, int sfontId, int bank, int program) = nullptr;
    int (*unpin_preset)(void *synth, int sfontId, int bank, int program) = nullptr;
    int (*synth_cc)(void *synth, int chan, int control, int value) = nullptr;
    int (*program_change)(void *synth, int chan, int program) = nullptr;
    int (*synth_sysex)(void *synth, const char *data, int len, char *response, int *responseLen,
                       int *handled, int dryrun) = nullptr;

    bool load()
    {
        handle = dlopen("libfluidsynth.so.3", RTLD_NOW | RTLD_LOCAL);
        if (!handle)
            return false;
        bool ok = true;
#define KF_RESOLVE(member, symbol) \
        ok = ok && (*reinterpret_cast<void **>(&member) = dlsym(handle, symbol)) != nullptr
        KF_RESOLVE(new_settings, "new_fluid_settings");
        KF_RESOLVE(delete_settings, "delete_fluid_settings");
        KF_RESOLVE(settings_setint, "fluid_settings_setint");
        KF_RESOLVE(settings_setnum, "fluid_settings_setnum");
        KF_RESOLVE(settings_setstr, "fluid_settings_setstr");
        KF_RESOLVE(new_synth, "new_fluid_synth");
        KF_RESOLVE(delete_synth, "delete_fluid_synth");
        KF_RESOLVE(sfload, "fluid_synth_sfload");
        KF_RESOLVE(set_gain, "fluid_synth_set_gain");
        KF_RESOLVE(all_sounds_off, "fluid_synth_all_sounds_off");
        KF_RESOLVE(system_reset, "fluid_synth_system_reset");
        KF_RESOLVE(new_driver, "new_fluid_audio_driver");
        KF_RESOLVE(delete_driver, "delete_fluid_audio_driver");
        KF_RESOLVE(new_driver2, "new_fluid_audio_driver2");
        KF_RESOLVE(synth_process, "fluid_synth_process");
        KF_RESOLVE(new_player, "new_fluid_player");
        KF_RESOLVE(delete_player, "delete_fluid_player");
        KF_RESOLVE(player_add, "fluid_player_add");
        KF_RESOLVE(player_play, "fluid_player_play");
        KF_RESOLVE(player_stop, "fluid_player_stop");
        KF_RESOLVE(player_get_status, "fluid_player_get_status");
        KF_RESOLVE(player_seek, "fluid_player_seek");
        KF_RESOLVE(player_get_current_tick, "fluid_player_get_current_tick");
        KF_RESOLVE(player_get_total_ticks, "fluid_player_get_total_ticks");
        KF_RESOLVE(set_log_function, "fluid_set_log_function");
        KF_RESOLVE(player_set_playback_callback, "fluid_player_set_playback_callback");
        KF_RESOLVE(synth_handle_midi_event, "fluid_synth_handle_midi_event");
        KF_RESOLVE(event_get_type, "fluid_midi_event_get_type");
        KF_RESOLVE(event_get_channel, "fluid_midi_event_get_channel");
        KF_RESOLVE(event_get_velocity, "fluid_midi_event_get_velocity");
        KF_RESOLVE(event_get_control, "fluid_midi_event_get_control");
        KF_RESOLVE(synth_get_channel_preset, "fluid_synth_get_channel_preset");
        KF_RESOLVE(preset_get_name, "fluid_preset_get_name");
        KF_RESOLVE(preset_get_banknum, "fluid_preset_get_banknum");
        KF_RESOLVE(preset_get_num, "fluid_preset_get_num");
        KF_RESOLVE(preset_get_sfont, "fluid_preset_get_sfont");
        KF_RESOLVE(sfont_get_name, "fluid_sfont_get_name");
        KF_RESOLVE(synth_get_active_voice_count, "fluid_synth_get_active_voice_count");
        KF_RESOLVE(reverb_on, "fluid_synth_reverb_on");
        KF_RESOLVE(set_reverb_roomsize, "fluid_synth_set_reverb_group_roomsize");
        KF_RESOLVE(set_reverb_damp, "fluid_synth_set_reverb_group_damp");
        KF_RESOLVE(set_reverb_width, "fluid_synth_set_reverb_group_width");
        KF_RESOLVE(set_reverb_level, "fluid_synth_set_reverb_group_level");
        KF_RESOLVE(chorus_on, "fluid_synth_chorus_on");
        KF_RESOLVE(set_chorus_nr, "fluid_synth_set_chorus_group_nr");
        KF_RESOLVE(set_chorus_level, "fluid_synth_set_chorus_group_level");
        KF_RESOLVE(set_chorus_speed, "fluid_synth_set_chorus_group_speed");
        KF_RESOLVE(set_chorus_depth, "fluid_synth_set_chorus_group_depth");
        KF_RESOLVE(set_interp_method, "fluid_synth_set_interp_method");
        KF_RESOLVE(set_polyphony, "fluid_synth_set_polyphony");
        KF_RESOLVE(set_gen, "fluid_synth_set_gen");
        KF_RESOLVE(sfont_get_id, "fluid_sfont_get_id");
        KF_RESOLVE(pin_preset, "fluid_synth_pin_preset");
        KF_RESOLVE(unpin_preset, "fluid_synth_unpin_preset");
        KF_RESOLVE(synth_cc, "fluid_synth_cc");
        KF_RESOLVE(program_change, "fluid_synth_program_change");
        KF_RESOLVE(synth_sysex, "fluid_synth_sysex");
#undef KF_RESOLVE
        if (!ok) {
            dlclose(handle);
            handle = nullptr;
        }
        return ok;
    }
};

#endif // FLUIDAPI_H
