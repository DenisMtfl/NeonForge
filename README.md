# NeonForge

NeonForge is a supersaw synthesizer and drum machine for Windows and macOS. It runs as a VST3 plug-in, as an Audio Unit on macOS, or as a standalone app without a DAW.

It is made for electronic music: wide trance and festival leads, techno and house basses, plucks, pads, arps, synthesized pianos and complete drum kits. Two oscillators with up to 9 unison voices each feed a ladder filter, an effects rack and a modulation matrix that can move almost every part of the sound. The arpeggiator, trance gate, LFOs and delay can follow the tempo of your song.

There are no samples or recordings. Every sound, including the piano and the drums, is calculated in real time. You can start from one of the 300 presets, let VARIATION suggest a new sound, or build your own from scratch and save it in the preset browser.

NeonForge was developed for the most part by Claude, mainly Claude Opus, Anthropic's AI model. It is written in C++ with [JUCE](https://juce.com).

**[Play NeonForge in your browser](https://denismtfl.github.io/NeonForge/)**: the complete synthesizer with all presets, compiled to WebAssembly. Nothing to install.

![NeonForge main page](docs/screenshots/main.jpg)

## Features

**Sound sources**
- Two oscillators with saw, square, triangle and sine waves, 12 wavetables and a synthesized piano
- Up to 9 unison voices per oscillator, with detune and stereo width
- Sub oscillator, noise, FM, ring modulation, pulse width and pitch envelope
- 24-voice polyphony, with Poly, Mono and Legato modes and glide
- Voices run at 2x oversampling, distortion at 4x

**Filter and modulation**
- Ladder filter (low-pass, high-pass, band-pass, 12 or 24 dB) with drive, envelope and key tracking
- Modulation matrix with 8 slots, 12 sources and 19 targets
- Two LFOs, free-running or synced to the song tempo, plus a modulation envelope and 4 macros
- Responds to velocity, mod wheel and aftertouch, including polyphonic aftertouch
- Second filter with low-pass, high-pass, band-pass, notch, comb and vowel modes. It can follow the volume or wobble in time with the song
- Adjustable analog drift

**Rhythm**
- Tempo-synced arpeggiator with 9 modes, a step pattern, swing, latch and chords. It starts with the key or locks to the song grid
- Trance gate with 16 clickable steps
- Drum machine with 8 kits and 24 synthesized sounds
- Every drum has its own filter with envelope, drive, crush, echo, reverb, tune, decay, punch, pan and volume, and can come from a different kit

**Groove**
- Beat sequencer with 8 drum tracks, accents, rolls, swing, humanized velocity and 16 ready-made beats. It plays alongside the synth and keeps running while you switch presets
- Bass line sequencer with 16 steps, accents, slides and 10 ready-made lines. It follows the key you hold or runs by itself
- Four patterns A to D that play one by one or as a chain, with automatic drum fills
- Chords: the line can play chords in key, with 11 ready-made progressions for house pianos and stabs
- Pump: ducks the synth in time or with every kick of the beat, like a sidechain compressor. The beat is not affected
- RANDOM creates a new beat or line
- MIDI: drag the beat or the line into your DAW, or click to save it as a file

**Live**
- DJ filter for the synth and the beat together
- Build-up with rising noise over 2, 4 or 8 bars, always ending with the drop on the first beat of a bar
- Beat repeat from 1/4 to 1/32, tape stop and a mute button for every drum

**Effects**
- Distortion, bitcrusher, chorus, phaser, 3-band EQ, compressor, tempo-synced ping-pong delay, plate and hall reverb, output limiter
- Grit that leaves the bass clean, flanger, auto pan, air and mono bass
- Tape: age, wobble and noise for worn-out pianos and keys
- Hammer, ring, body and metal controls for the synthesized piano

**Presets**
- 300 factory presets, including Techno, House, Melodic House, Tech House, Soft House, Glitch Hop, Future Bass, Lo-Fi, Piano and Drums
- Browser with search, categories, favorites and your own presets
- Optional preview that plays a few notes when you select a preset
- VARIATION randomizes the current sound
- UNDO and REDO cover every knob, menu, switch and step

**Window**
- Scales from 50 to 250 %: drag the bottom right corner or click the percentage next to the logo. NeonForge remembers the size

## Screenshots

### Preset browser
Click the preset name to open it.

![Preset browser](docs/screenshots/browser.jpg)

### Drum machine
The pads start at C2. You can also pick a single drum sound and play it at different pitches across the keyboard. The synth is silent while a kit is selected.

![Drum machine](docs/screenshots/drums.jpg)

### Modulation matrix

![Modulation matrix](docs/screenshots/matrix.jpg)

### Groove
GROOVE in the header opens the beat, the line and the pump. In a DAW both sequencers follow the song: the beat runs while the song plays. In the standalone app and the browser, PLAY starts them right away.

Click a step to turn it on, click again to accent it, a third time for a roll and once more to clear it. Click the name of a drum to open its own filter and effects. In the line, drag a note up or down to change its pitch and click it to remove it.

### Live
LIVE holds everything you grab while playing. The pads work while you hold them; HOLD keeps them on. DROP switches filter, build-up, repeat and tape stop off at once.

### Sound
SOUND shows the filter and effects of every instrument. At the top you pick one of the 24 drums and shape it on its own. The settings apply to the beat and to the drum kits and stay when you switch presets; RESET puts a drum back to normal. Below are the second filter, the additional effects and the piano controls. They belong to the preset.

### More controls
MORE + opens oscillator modulation, the equalizer and additional effect settings.

![More controls](docs/screenshots/more-controls.jpg)

## Download

Get the latest version from the [Releases page](../../releases/latest):

- **Windows:** `NeonForge-x.y.z-Windows.zip` with the VST3 plug-in and the standalone app
- **macOS:** `NeonForge-x.y.z-macOS.zip` with the VST3 plug-in, the Audio Unit and the standalone app, for Apple silicon and Intel

These builds are not notarized by Apple. If macOS blocks them, allow them in **System Settings > Privacy & Security**.

### Publish a new release

1. Raise the version in `CMakeLists.txt`: `project(NeonForge VERSION x.y.z)`.
2. Commit and push the change.
3. Open **Actions > Release > Run workflow**, or push a matching tag such as `v1.3.0`.

GitHub then builds both versions and publishes the release.

## Build from source

You need Git, CMake 3.22 or newer and a C++17 compiler: Visual Studio 2022 with the "Desktop development with C++" workload on Windows, or Xcode on macOS. Run these commands in the project folder.

### Windows

```
git clone --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git JUCE
cmake -B build
cmake --build build --config Release --target NeonForge_VST3 NeonForge_Standalone
```

### macOS

```bash
git clone --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git JUCE
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target NeonForge_VST3 NeonForge_AU NeonForge_Standalone
```

The results are in `build/NeonForge_artefacts/Release`.

### Run the tests

```
cmake -B build -DNEONFORGE_TESTS=ON
cmake --build build --config Release --target NeonForge_VST3 NeonForgeExtraTest NeonForgeBehaviourTest
```

`NeonForgeExtraTest <folder>` plays every preset and checks the controls. `NeonForgeBehaviourTest <folder> <path to NeonForge.vst3>` checks stop, undo, window size and old projects, and loads the finished plug-in the way a DAW does.

### Install the plug-in

| Format | Copy to |
| --- | --- |
| VST3 on Windows | `C:\Program Files\Common Files\VST3\` |
| VST3 on macOS | `~/Library/Audio/Plug-Ins/VST3/` |
| Audio Unit on macOS | `~/Library/Audio/Plug-Ins/Components/` |

Then rescan plug-ins in your DAW. In FL Studio, choose **Options > Manage plugins > Find plugins**. NeonForge appears under Generators.

## Standalone app

- MIDI keyboards and controllers connect automatically, even if you plug them in later. Don't also enable them under **Options > Audio/MIDI Settings**, or every note plays twice.
- Without a MIDI device, play the on-screen keyboard with the mouse or use the computer keys `A W S E D F T G Y H U J K`. `Z` and `X` shift the octave.
- Choose your audio device under **Options > Audio/MIDI Settings**.

## License

JUCE is available under the AGPLv3 or a commercial license. Selling NeonForge as closed-source software requires a commercial JUCE license.
