# Shoals

**Shoals (Life Pass Filter)** is a granular instrument for Reaper and other VST3 hosts.
You give it one sample; nine streams read that sample at the same time, each from its own
small loop around a travelling playhead, as clouds of short grains. A motion system makes the
streams swell, breathe, pulse and take turns by themselves, so it works as a drone synth and as
a material maker. Output goes from stereo to 20 channels.

Original C++ (JUCE 8). Its controls are inspired by **GR-Motion 1.0**, a Max for Live device by
Andreas Tegnander (andreastegnander.com); it adds the multichannel system of the other Life Pass
Filter plugins (Facet, Sediments). No code, patch or factory sound was taken from the Max device;
the factory sounds here are new.

## What it does

- **One sample, nine streams.** Any wav / aif / flac / ogg / mp3, any sample rate (it always plays at its own pitch), up to 10 minutes. Drop it on the window or use LOAD SAMPLE.
- **Playhead**: Location, Speed (still near the top, real time half way, 80 x at the ends), Freeze, Freeze all.
- **Streams**: Streams (1-9), Jitter, Jump, Distance +/-, Density and Grain Hz overrides, Scan +/-, Shape (hann, gauss, triangle, trapezoid, perc), and per stream: pitch, octave, cents, own speed, density, jitter, jump, loop width, offset, tone, volume, shape, scan.
- **Per stream** bars (Tone, Volume, Density, Speed) with a **Wander** amount per row, and **mute / solo** for each stream (Alt-click a solo: that stream alone).
- **Locations**: Distance, Width, Amount, distribution (even, cluster, random), Seed, Shuffle, scan shape (ramp, triangle, random), edges (clamp, wrap, fold), and **Fit to sample** (on by default: when the streams reach further than the sample is long, places, loop widths and jumps shrink in proportion, so any sound works on a short sample).
- **Motion**: swell, breathe, pulse, wave; Amount, Drift, Rate, Rest, Couple (fill / thin, object / texture), Cpl voices, Wave width and direction, Floor, Size; Motion moves volume, scan, density, tone.
- **LFOs**: Pitch (per grain or continuous), Playhead (Speed or Pos), Bottom drift, Top drift; sine, pulse, saw, s/h; Smooth.
- **Space / Tone**: Spread, Width, Tone, Age (wow, flutter, scrape, drift, dropouts).
- **XY pad** with four corner sounds, Glide, Lock loc, Lock pitch, Back. X and Y are automatable.
- **MIDI**: C3 (note 60) = original pitch, last note wins, notes glide at the Glide time. Drone off: the instrument sounds only while a note is held and rests (almost no CPU) between notes.
- **Banks**: 30 factory sounds in 7 families; User banks (8 to start, up to 32 banks of 12 cells) in one library file shared by every instance; Save, Save new, Name, Copy, Paste, Delete, Reset, Undo, Keep, Export, Import; pad corners A-D.
- **The map**: the whole sample, then one lane per stream with its loop, reading point and grains. Drag a loop to move it, an edge to resize it, double-click to reset; Undo (60 steps) and Loops to macros.

## Multichannel (SPACE & OUT page)

Same formats, channel orders and panning as Facet and Sediments:

| Output | Channels |
|---|---|
| Stereo | 2 |
| Rings of 4, 5, 6, 7, 8, 10, 12, 16 speakers | 4 to 16 |
| Ambisonics 1st, 2nd, 3rd order (AmbiX: ACN / SN3D, full sphere) | 4, 9, 16 |
| 5.1, 7.1, 5.1.2, 5.1.4, 7.1.2, 7.1.4, 9.1.6 (SMPTE / Dolby order) | 6 to 16 |
| Mix + stream stems: the stereo mix on 1-2, stream 1 on 3-4 ... stream 9 on 19-20 | 20 |
| One stream per channel (mono) | 9 |

- **Place by**: Spread, Each stream (drag the numbered handles in the room view, or use Direction / Height on each stream tab), Loop position, Reading point, Pitch, Tone.
- **Height**: Flat, Dome, Sphere (above and below), Pitch, Motion level, Stream order.
- **Width**, **Scatter**, **Rotation** (deg/s), speaker 1 in front, centre speaker, LFE.
- Nine **stream faders** act in every format.

In Reaper, set the track's channel count to match (the Route button, or the note in the
room view). The plugin offers 20 outputs; it uses only what the format needs.

## Install (Windows)

Copy `Shoals.vst3` to `C:\Program Files\Common Files\VST3`, then rescan in Reaper
(Options > Preferences > Plug-ins > VST > Re-scan). It is listed as **Shoals (Life Pass Filter)**
under VST3i. If Windows blocks the file: right-click the downloaded zip > Properties > Unblock.

## Build

Requirements: CMake 3.22+, a C++17 compiler (Visual Studio 2022 on Windows, Xcode on macOS), Git.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DSHOALS_BUILD_TESTS=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

On Windows, `BUILD.bat` does all of this and copies the VST3 next to it.
JUCE 8.0.4 is downloaded by CMake (or point `JUCE_DIR` at a local copy).
GitHub Actions builds Windows and macOS on every push to `main` and publishes a release.

The render test plays every factory sound and every output format, checks MIDI gating and
resting, extreme settings and determinism, and prints a CPU figure.

## Your sounds

The User library is `Shoals user banks.json` (with `Shoals user banks previous.json`
beside it) in `%APPDATA%\LPF\Shoals` on Windows, `~/Library/Application Support/LPF/Shoals`
on macOS. Every Shoals in every project uses it. Back it up with your projects, and use
Export to share banks. The session keeps the sound that plays, the pad corners and the sample path.

## Accessibility

Themes (Dusk, Daylight, High contrast, Night), colour-blind palettes, Atkinson Hyperlegible or
OpenDyslexic, UI size 100-150 %, reduced motion, hints bar, full keyboard control (Tab, arrows,
Delete to reset, M for MIDI learn, `[` `]` to step sounds, F / Shift+F to freeze, Ctrl+1-7 for
pages), and screen-reader titles and descriptions for every control.

## License

© 2026 Antoine Boucherikha (Life Pass Filter). Shoals is free software: you can redistribute it and/or modify it
under the terms of the GNU Affero General Public License, version 3 (see `LICENSE`). It comes with no warranty.

It is built with JUCE (used under AGPLv3) and other open-source components listed in `THIRD_PARTY_NOTICES.md`.
Every release zip includes these files.
