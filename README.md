# Klangfont

A MIDI player for Sailfish OS (`harbour-klangfont`) with SoundFont support (.sf2, .sf3), based on [FluidSynth](https://www.fluidsynth.org).

- Playlist, folder browser with multiple selection, copy, move and delete.
- Several SoundFonts can be stacked: instruments missing in the upper ones are taken from the ones below.
- Sound settings (reverb, chorus, gain …) and a view of the 16 channels.
- Media controls on the lock screen and headset (MPRIS), cover controls.

The user interface is German and English.

## Install

Klangfont needs the `fluidsynth` package from the [Sailfish OS Chum](https://github.com/sailfishos-chum) repository; install Chum first. SoundFonts are not included: put your own `.sf2`/`.sf3` files on the phone or memory card.

## Build

Sailfish SDK, target `SailfishOS-5.1.0.11-aarch64`. FluidSynth is not needed at build time: the app opens `libfluidsynth` at run time (`src/fluidapi.h`).

```
sfdk build
```

## License

GPLv3 (see `LICENSE`). Uses FluidSynth (LGPL-2.1-or-later), which is installed as a separate package.
