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
    FLUID_DBG_ = 4
};

typedef void (*FluidLogFn)(int level, const char *message, void *data);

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
#undef KF_RESOLVE
        if (!ok) {
            dlclose(handle);
            handle = nullptr;
        }
        return ok;
    }
};

#endif // FLUIDAPI_H
