# ACNA FRACTURE

**ACNA Audio - generative drum instrument and polymetric step sequencer.**

FRACTURE is a JUCE/C++ drum workstation delivered as a Windows x64 VST3 plug-in and
standalone application. Eight procedural drum lanes run independent 1-256 step cycles, so
polymeter and polyrhythm are first-class rather than a bolt-on. A seeded, drum-role-aware
generator supplies musical starting points; the synthesis page, master effects and MIDI
output handle the rest.

![status](https://img.shields.io/badge/status-v0.7-c8ff3d) ![format](https://img.shields.io/badge/format-VST3%20%2B%20Standalone-3fe0d0)

| | |
| --- | --- |
| Product | FRACTURE |
| Developer | ACNA Audio |
| Current version | **0.7.0** |
| Plugin format | VST3 + Standalone |
| Framework | JUCE 8.0.6 (pinned; local checkout supported) |
| Language | C++17 |
| Build | CMake 3.22+ / Visual Studio 2022 |
| Platform | Windows 10/11 x64 |
| Default VST3 install | `C:\Program Files\Common Files\VST3\FRACTURE.vst3` (selectable in the installer) |
| Default app install | `C:\Program Files\ACNA Audio\FRACTURE` |

---

## Screens

| SEQUENCER | SYNTH ENGINE + AMP ENVELOPE |
| --- | --- |
| ![FRACTURE sequencer](docs/fracture_sequencer.png) | ![FRACTURE synth engine](docs/fracture_synth.png) |
| **MASTER FX** | **MIDI / GENERATION** |
| ![FRACTURE master FX](docs/fracture_fx.png) | ![FRACTURE MIDI and generation](docs/fracture_midi.png) |

---

## What is implemented

| Area | Status | Notes |
| --- | --- | --- |
| **VOICES** | Working | Eight lanes with 16 synthesis engines: kick, snare, hats, clap, tom, rim, texture, 909/606 kicks, 909 snare, 808 clap, cowbell, FM kick/snare and digital FM |
| **SEQUENCER** | Working | Per-lane 1-256 step cycles, five rate multipliers, velocity, pan, probability, ratchets, microtiming, gate, pitch offset, MIDI CC and loop conditions; direct paint modes, event inspector, playhead and copy/paste |
| **GENERATOR** | Working | Seeded EDM / Trap / Breaks / IDM generation with kick-snare anchors, Euclidean mode and variation-aware mutation |
| **SYNTH ENGINE** | Working | Per-voice oscillator A/B, FM depth and ratio, noise, resonant LP/BP/HP filter, pitch, decay, punch, transient shaping, and a gate-aware amp ADSR with a draggable visual editor |
| **FX** | Working | Drive, compressor, bit/sample-rate crusher, reverb, tempo-synced stereo delay and a linked master limiter |
| **MIDI** | Working | MIDI note input, configurable MIDI output, transposition, scale quantisation and per-step CC values |
| **RENDER** | Working | Offline 24-bit stereo WAV rendering of the current pattern |
| **UI** | Working | Suite-style flat header, per-lane colour coding, resizable 40-200% vector editor, five palettes, separate SEQUENCER / SYNTH / FX / MIDI-GEN pages |
| **STATE** | Working | Full APVTS state plus the sequencer event grid round-trips through the host |
| **INSTALLER** | Working | Inno Setup installer with a selectable VST3 folder and Start Menu / desktop shortcuts |
| **TESTS** | Working | Headless smoke test covers parameters, generation, DSP stability, state recall and WAV rendering |

Additional working details:

- The internal clock and host transport are separate: **Tempo Sync** follows the host BPM,
  **DAW Sync** follows host play state and bar position, and **RUN** starts the internal clock.
- Pattern generation is deterministic for a given seed. **MUTATE** keeps the existing groove
  and varies it.
- The audio path uses interpolated oscillator wavetables, per-hit precomputed coefficients,
  block-cached effect settings and rational saturation. Delay storage is allocated in
  `prepareToPlay`; the steady-state audio callback performs no allocations.
- **PANIC** stops the internal clock and silences active voices. While DAW Sync is running,
  the panic mute remains until the transport stops or RUN is pressed.
- The master limiter is always active. Its ceiling and release are independent of master gain.

---

## Signal flow

```
SEQUENCER (8 lanes x 1-256 steps)
  |
  v
DRUM VOICES (16 engines, per-voice filter / envelopes)
  |
  v
DRIVE -> COMPRESSOR -> BIT / SR CRUSHER
  |
  v
REVERB -> TEMPO-SYNCED STEREO DELAY
  |
  v
MASTER GAIN -> SAFETY LIMITER -> OUTPUT
```

The sequencer schedules events at sample-accurate PPQ positions. Ratchets subdivide the
current step; probability and loop conditions are evaluated from a deterministic event hash,
so a seed produces the same performance on every run.

---

## Install

Run `FRACTURE-Setup-<version>.exe` and follow the installer.

- The standalone application and documentation go to
  `C:\Program Files\ACNA Audio\FRACTURE`.
- The installer shows a **VST3 Folder** page. It defaults to
  `C:\Program Files\Common Files\VST3` and creates `FRACTURE.vst3` inside the folder you
  choose, so per-user or custom VST3 folders work without editing the script.
- Start Menu shortcuts and an uninstaller are registered. Uninstall removes the VST3 bundle
  from the folder recorded during installation.

After installation, rescan VST3 plug-ins in your DAW. The installer needs administrator
access to write to Program Files and the shared VST3 folder.

A portable ZIP containing the VST3 bundle and standalone is produced by
`scripts\package.ps1` for machines that cannot run installers.

---

## Build

### Requirements

- Windows 10/11 x64
- Visual Studio 2022 with **Desktop development with C++** (MSVC)
- CMake 3.22 or newer
- Git (only when CMake fetches JUCE)
- Internet access on the first configure unless a local JUCE checkout is supplied

### One-command build

```powershell
.\scripts\build.ps1
```

This configures the project, builds the VST3 and standalone, then runs the headless smoke
test. Useful switches:

```powershell
.\scripts\build.ps1 -SkipTests                 # plugin binaries only
.\scripts\build.ps1 -Clean                     # wipe build\ first
.\scripts\build.ps1 -JuceDir C:\SDK\JUCE-8.0.6 # use a local JUCE checkout
```

### Manual CMake

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target FRACTURE_VST3 FRACTURE_Standalone
```

Using a local JUCE checkout (faster and offline):

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DJUCE_DIR="C:/SDK/JUCE"
```

Artefacts:

```
build/FRACTURE_artefacts/Release/VST3/FRACTURE.vst3
build/FRACTURE_artefacts/Release/Standalone/FRACTURE.exe
```

`COPY_PLUGIN_AFTER_BUILD` is off by default so the build never needs admin rights. Copy the
bundle into a VST3 folder manually, or use the explicit target:

```powershell
cmake --build build --config Release --target install_vst3
```

On Windows that target writes to `C:\Program Files\Common Files\VST3\FRACTURE.vst3`.

### Tests

```powershell
.\scripts\build.ps1
build\FRACTURE_SmokeTest_artefacts\Release\FRACTURE_SmokeTest.exe
```

Expected output ends with `PASS (0 failures)`. The test exercises parameter registration,
seeded generation, step editing, per-event pan, playhead tracking, host-independent audio
rendering, state save/restore and offline WAV export.

Render the editor at its 1500 x 900 design size for visual QA:

```powershell
build\FRACTURE_EDITOR_PREVIEW_artefacts\Release\FRACTURE_EDITOR_PREVIEW.exe 0 docs\fracture_sequencer.png
build\FRACTURE_EDITOR_PREVIEW_artefacts\Release\FRACTURE_EDITOR_PREVIEW.exe 1 docs\fracture_synth.png
build\FRACTURE_EDITOR_PREVIEW_artefacts\Release\FRACTURE_EDITOR_PREVIEW.exe 2 docs\fracture_fx.png
build\FRACTURE_EDITOR_PREVIEW_artefacts\Release\FRACTURE_EDITOR_PREVIEW.exe 3 docs\fracture_midi.png
```

### Windows installer and portable package

Build the setup executable (Inno Setup 6 required):

```powershell
.\scripts\package.ps1                  # build Release, then dist\FRACTURE-Setup-0.7.0.exe
.\scripts\package.ps1 -SkipBuild       # package the existing Release build
.\scripts\package.ps1 -InstallInnoSetup  # install Inno Setup via winget if needed
.\scripts\package.ps1 -ZipOnly         # portable zip only
```

Outputs:

```
dist\FRACTURE-Setup-0.7.0.exe
dist\FRACTURE-0.7.0-portable.zip
```

### Quick local VST3 copy (elevated shell)

```powershell
.\scripts\install-vst3.ps1
.\scripts\install-vst3.ps1 -Vst3Root "D:\VST3"
```

---

## Interface

- **HEADER** - wordmark, RUN, TEMPO SYNC, DAW SYNC, GENERATE, MUTATE, RENDER WAV, PANIC,
  palette selector, size menu and page tabs.
- **SEQUENCER** - 8 compact lane rows with engine, cycle length, rate and mute, plus a
  scrollable 16-step window over each lane's 1-256 step cycle. Per-voice synthesis
  controls live on the SYNTH page so sequencing stays focused.
- **STEP EDITOR** - nine paint modes (`TRIG`, `VEL`, `PAN`, `PITCH`, `GATE`, `CHANCE`,
  `TIME`, `HITS`, `CC`) with a dedicated event inspector, per-lane colours and a live
  playhead.
- **SYNTH ENGINE** - per-voice oscillator A/B waveforms and levels, oscillator B tune,
  FM depth/ratio, noise, tone, filter type/resonance, plus a large **AMP ENVELOPE** panel
  with draggable attack, decay, sustain and release handles.
- **ENVELOPE VOICE** - selects which voice the envelope panel edits. It stays in sync with
  the sequencer lane selection.
- **FX** - drive character and mix, punch compressor, bit and sample-rate crusher, master
  limiter, reverb and tempo-synced delay panels.
- **MIDI / GEN** - generator style, seed, pattern mode, scale root, scale, transpose,
  humanise, MIDI output and step CC number.
- **SIZE** - scales the complete editor from 40% to 200%; the bottom-right corner also
  provides a drag handle.

### Sequencer editing

![FRACTURE event inspector](docs/fracture_event_editor.png)

1. Pick a paint mode with the buttons above the grid or the `1`-`9` keys
   (`T` returns to trigger paint).
2. In `TRIG`, click or drag across steps to turn hits on and off.
3. In any other mode, click or drag across steps to paint that value. Empty steps are
   created automatically. Dragging vertically sets the value; dragging horizontally paints
   neighbouring steps with the same gesture.
4. Hold **Shift** for fine adjustment, use the mouse wheel for small changes, and
   **double-click** a step to reset its overrides.
5. The **EVENT** inspector shows the selected step's velocity, pan, pitch, gate, chance,
   timing, ratchets and CC. Use **RESET**, **CLEAR**, **COPY** and **PASTE** for fast
   editing.
6. Right-click any step for the full event menu, including loop conditions and pan
   positions. Per-event pan is also sent as MIDI CC 10 when MIDI output is enabled.
7. The playhead highlights each lane's current step while the internal clock or DAW
   transport is running.

### Amp envelope editing

![FRACTURE amp envelope editor](docs/fracture_envelope.png)

The SYNTH page has a graphical amp envelope for the selected voice:

- Drag the **A** handle horizontally for attack time.
- Drag **D** horizontally for the decay time constant.
- Drag **S** vertically for the sustain level.
- Drag **R** horizontally for the release time.
- Hold **Shift** while dragging for fine control. Double-click a handle to reset that stage.
- The envelope is gate-aware: sustain holds until the sequencer step gate ends, then the
  release stage fades the voice out. With sustain at 0% the detector follows the original
  percussive decay, so existing patterns keep their character.

Keyboard: the editor accepts keyboard focus for host shortcuts. Five palettes
(`LAB LIME`, `VIOLET`, `SIGNAL AMBER`, `ICE BLUE`, `CRIMSON`) are selectable from the header.

---

## Project layout

```
CMakeLists.txt              plugin, smoke test, system install target
README.md                   this file
Source/
  PluginProcessor.*         APVTS, transport, sequencer scheduling, mixing, state
  PluginEditor.*            editor shell, layout, step grid, pages, WAV render UI
  Parameters.*              stable parameter IDs + parameter layout
  dsp/
    DrumVoice.*             16-engine procedural drum voice
    PatternModel.*          event grid, deterministic generator, Euclidean mode
    Helpers.h               shared DSP helpers
  ui/
    Theme.h                 palette struct + shared font helper
    LookAndFeel.*           custom drawing and palette application
    EnvelopeEditor.*        draggable amp ADSR editor for the synth page
Tests/
  SmokeTest.cpp             headless DSP / state / render gate
  EditorPreview.cpp         renders the editor to a PNG for visual QA
docs/
  ARCHITECTURE.md           thread model, DSP design, extension points
  RELEASE_NOTES_0.7.0.md    suite-standardisation notes
  fracture_sequencer.png    sequencer page screenshot
  fracture_synth.png        synth engine screenshot
  fracture_fx.png           master FX screenshot
  fracture_midi.png         MIDI / generation screenshot
  fracture_envelope.png     amp envelope close-up
  fracture_event_editor.png event inspector close-up
scripts/
  build.ps1                 one-command configure + build + test
  package.ps1               Inno Setup installer + portable zip
  install-vst3.ps1          copy the built bundle into a VST3 folder
installer/
  FRACTURE.iss              Inno Setup script (selectable VST3 folder)
prototype/
  fracture.html             original browser prototype, kept for reference
dist/
  legacy/                   previous 0.7.0 delivery binaries
```

The browser prototype is intentionally not part of the build. It documents the interaction
model but is not a shipping artefact.

---

## Validation

- `FRACTURE_SmokeTest`: **PASS (0 failures)**. Covers parameter registration (including amp
  sustain/release), generation, step editing, per-event pan, DSP stability, state recall and
  offline WAV rendering.
- The VST3 bundle was validated with JUCE's `juce_vst3_helper -validate` against the
  generated `moduleinfo.json`: **success**, version `0.7.0`, vendor `ACNA Audio`,
  sub-categories `Instrument` / `Synth`.
- The VST3 and standalone targets compile cleanly with MSVC 19.44 / Visual Studio 2022
  against JUCE 8.0.6.
- The VST3 has not yet been scanned in a third-party DAW and the binaries are not signed
  with a code-signing certificate.

---

## Known limitations

- **Windows only** in this milestone. The code is portable, but only the Windows VST3,
  standalone and installer are produced.
- The plug-in accepts and produces MIDI. It does not include a sample library; all sounds are
  synthesised.
- The VST3 has not been signed with a code-signing certificate.
- Pattern state is stored in the plug-in state, not as separate `.fracture` preset files.
- The sequencer is host-synced, but **PANIC** mutes the internal clock rather than sending
  an all-notes-off to the host.
- The browser prototype's sampler and project JSON workflow are not part of the native build.

---

## Credits

FRACTURE is developed by **ACNA Audio**. Built with [JUCE](https://juce.com).
