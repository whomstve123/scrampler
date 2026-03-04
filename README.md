# scrampler

A sample slicer and scrambler plugin for macOS. Drop in an audio file, slice it up by beat, transient, or at random, then hit SCRAMBLE to rearrange the pieces. Route slices to four parallel FX buses and sequence the playback order with a built-in step sequencer. The more you twist it the weirder it gets.

**Formats:** VST3 · AU · Standalone  
**Platform:** macOS 10.13+ (Apple Silicon + Intel universal)

## Features

- **Beat / Transient / Random / Clear** slice modes
- Per-slice controls: level, pitch, reverse, A/B/C/D send routing
- **FX tab** — Reverb, Delay, Chorus, and Distortion, four knobs each
- **SEQ tab** — step sequencer tied to slice count, carries scramble order
- SCRAMBLE button with glitch animation
- Scrollable channel strips and FX grid
- Custom UI drawn over a baked-in background image

## Installing (from source)

1. Clone this repo
2. Install [JUCE 8](https://juce.com) to `~/Downloads/JUCE/`
3. Open `NewProject.jucer` in Projucer and resave if needed
4. Open `Builds/MacOSX/NewProject.xcodeproj` in Xcode
5. Build the **Release** targets for VST3, AU, and/or Standalone Plugin
6. Run `./install.sh` to copy the plugins to your DAW plugin folders

## Requirements

- macOS 10.13 or later
- Xcode 15+ for building from source
- JUCE 8 framework (not included)
