# PulseForge – melody + kick generator for FL Studio

**Format:** VST3 instrument (plus a Standalone app for testing) · **Framework:** JUCE 8 / C++17 / CMake

Why this stack: FL Studio (Windows/macOS) hosts VST3 plugins natively, JUCE is the industry-standard framework for
VST3 UIs and audio, and CMake lets you build it with Visual Studio, Xcode or Ninja. FL Studio has no API for a plugin to
write notes into its piano roll directly, so PulseForge uses the workflow FL *does* support: **drag-and-drop of `.mid`
and `.wav` files** with an **Export** button fallback.

## Layout
```
Source/Engine/     Pure C++ (no JUCE): MelodyEngine.h, KickEngine.h, FileWriters.h (MIDI + 24-bit WAV)
Source/UI/         Theme, Widgets (Knob, Choice, DragZone...), PianoRoll, Panels (Melody / Kick / Settings)
Source/Plugin*.    JUCE processor (audio preview, state, undo/redo, presets, export) and editor shell
Tests/engine_test.cpp   Engine test; builds with plain g++ (no JUCE needed)
```

## Build
Requirements: CMake 3.22+, a C++17 compiler (Visual Studio 2022 / Xcode / GCC 11+), git, internet on first configure (JUCE is fetched).
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target PulseForge_VST3
```
Output: `build/PulseForge_artefacts/Release/VST3/PulseForge.vst3` (and `.../Standalone/PulseForge`).
Quick engine test without JUCE: `g++ -std=c++17 -O2 Tests/engine_test.cpp -o engine_test && ./engine_test`

### No local toolchain? Build in the cloud
Push the project to a GitHub repository. The workflow in `.github/workflows/build.yml` builds on Windows and macOS, runs the engine test,
and uploads the plugin as a downloadable artifact (Actions tab > latest run > *PulseForge-Windows* / *PulseForge-macOS*).
Note: this project has not been compiled yet by its author; the first CI run is the first real build, so expect to fix a few compile errors.

## Load in FL Studio
1. Copy `PulseForge.vst3` to `C:\Program Files\Common Files\VST3\` (Windows, needs admin) or `/Library/Audio/Plug-Ins/VST3/` (macOS).
2. FL Studio: **Options > Manage plugins > Find installed plugins** (verify scan on).
3. Add it: **Channel rack > + > PulseForge** (it appears under Instrument/Synth).
4. Melody Maker: **Generate**, edit notes, then drag **Drag MIDI** onto another instrument's Piano roll / Channel rack, or **Export MIDI** and use *Piano roll > File > Import MIDI file*.
5. Kick Builder: **Generate** (6 variations), audition, tweak knobs, then drag **Drag WAV** into the Channel rack / Playlist, or **Export WAV**.
6. PulseForge itself plays the selected kick when it receives MIDI notes, so you can sequence it from FL's piano roll.

## Using it
Few-click path: *Generate > Play > Drag/Export.*

**Melody Maker** - pick a *genre* (Hardstyle, Hardcore, Techno, Trance, House, Drum & Bass, **Uptempo Hardcore, Frenchcore, Terror**, or All of the above),
*mood*, key, scale, length and tempo (Slow / Mid / Uptempo / any BPM, up to 260). Shape it with sliders: octave, range, density, complexity,
**note length, leaps, repetition, syncopation, velocity** (centre = the genre/mood default). With *Live sliders* on (Settings, default on) the melody
re-forms instantly as you move a slider, keeping the same random seed so it morphs instead of jumping to a new tune. Regenerate/Generate roll a new seed.
Live regeneration replaces hand-edited notes (Undo brings them back); turn it off in Settings to protect them.
Piano roll: click = add, drag = move, drag right edge = resize, right-click or double-click = delete.

**Kick Builder** - pick a *style*: Hardstyle, Hardcore, Rawstyle, Reverse Bass, Punchy, Distorted, Uptempo Hardcore, Gabber, Terror, Frenchcore, Industrial, **PVC Kick, Piep, Zaag, Piepzaag, Microwave, Colorkick, Stoomboot**, or Custom.
Choosing a style loads its sound onto the sliders immediately and auditions it; then fine-tune with *pitch* (root, pitch envelope, envelope time, tail tune, pitch curve)
*sound* (punch, click, decay, drive, distortion, tone, volume) and *timbre* (**Saw, FM, Harmonics, Horn, Hollow, Beep, Beep pitch**). The timbre sliders are what define the Dutch-hardcore families, and you can mix them freely:
  - *PVC* = Hollow (pipe resonance) - *Piep* = Beep (clean sine tone on the tail, un-distorted) - *Zaag* = Saw (buzzing saw kick) - *Piepzaag* = Saw + Beep - *Microwave* = FM (metallic beep) - *Colorkick* = Harmonics (tuned, coloured tail; set its pitch with Root note / Tail tune) - *Stoomboot* = Horn (ship-horn root + fifth chord).
nudge your current sliders without resetting your tweaks; if a slider is already at its limit, pushing a character slider further and back is lossy.
**Generate** makes 6 variations of the current style and character settings (this re-applies the style preset, so hand tweaks are replaced; Undo restores them).

Undo/redo covers melody, notes and kick settings. Presets are `.pfpreset` XML files. Plugin state is also saved in the FL project.

## Known limits
- Preview of the melody uses a simple built-in saw synth; it is for auditioning only. Use the exported MIDI with your own FL instruments.
- Parameters are not exposed as host-automatable parameters (they are plain state saved with the project/preset).
- Uptempo kicks/melodies and the PVC / piep / zaag / piepzaag / microwave / colorkick / stoomboot kicks are synthesized approximations, not sample-based; the tests only prove they are valid, clean and distinct from each other, so tune them by ear. The saw is a simple (not band-limited) saw, so very high Tail tune values can alias.
- Drag-out to FL relies on the OS file-drag mechanism; if your setup rejects it, use Export (always works).
- "Reverse bass" is a synthesized swell/pitch-rise approximation, not a sample-based reverse.
- AAX/AU/CLAP are not configured (VST3 + Standalone only).
