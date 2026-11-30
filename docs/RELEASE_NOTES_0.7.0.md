# FRACTURE 0.7.0 - suite standardisation

This release keeps the 0.7.0 sound and sequencing feature set and rebuilds the project
around the shared ACNA Audio engineering standard.

## Packaging and layout

- Project moved to the repository root and laid out like the rest of the ACNA suite:
  `Source/`, `Source/dsp/`, `Source/ui/`, `Tests/`, `docs/`, `scripts/`, `installer/`,
  `dist/`.
- Replaced the one-off MinGW/w64devkit/NSIS pipeline with CMake + MSVC 2022 and a pinned
  JUCE 8.0.6 dependency managed by FetchContent.
- Replaced the NSIS installer with Inno Setup. The installer now has a dedicated VST3
  folder page, defaulting to `C:\Program Files\Common Files\VST3`, and records the chosen
  folder for clean uninstall.
- Added `scripts/build.ps1`, `scripts/package.ps1` and `scripts/install-vst3.ps1`.
- Added a portable ZIP package and release checksums.
- Removed the 4 GB local toolchain/build tree. Dependencies are fetched at configure time
  or supplied with `-DJUCE_DIR`.

## Code structure

- `Parameters.*` now owns the stable parameter IDs and APVTS layout.
- `Source/dsp/DrumVoice.*` owns the 16-engine procedural voice.
- `Source/dsp/PatternModel.*` owns the event grid, deterministic generator and Euclidean
  mode.
- `Source/dsp/Helpers.h` owns shared DSP helpers.
- `Source/ui/Theme.h` and `Source/ui/LookAndFeel.*` own the palette and custom drawing.
- `PluginProcessor` and `PluginEditor` keep the transport, effects, layout and page logic.

## Sequencer and interface

- Added nine paint modes above the grid: `TRIG`, `VEL`, `PAN`, `PITCH`, `GATE`,
  `CHANCE`, `TIME`, `HITS`, `CC`.
- Click or drag across steps to paint the selected value; Shift gives fine control, the
  mouse wheel nudges, right-click opens the full event menu, and double-click resets.
- Added a bottom **EVENT** inspector with rotary controls for velocity, pan, pitch, gate,
  chance, timing, ratchets and CC, plus RESET / CLEAR / COPY / PASTE.
- Added per-event pan. It combines with the lane pan and is emitted as MIDI CC 10 when MIDI
  output is enabled.
- Added a live playhead highlight for each lane, driven by the processor's atomic playhead
  array.
- Added per-lane colour coding derived from the active palette.
- Moved per-voice synthesis controls to the SYNTH page so the SEQUENCER page stays focused
  on rhythm editing.
- Restyled the editor around the suite header: flat panel, wordmark, ACNA AUDIO eyebrow,
  accent rule, numbered page tabs, tempo/sync readout and palette selector.
- Added a draggable **AMP ENVELOPE** editor to the SYNTH page with attack, decay, sustain
  and release handles. Added per-voice `sustain` and `release` parameters and a gate-aware
  ADSR path that preserves the original percussive decay at sustain 0%.
- Added an `ENVELOPE VOICE` selector that stays in sync with the sequencer lane.
- Reworked text placement across all pages: section headers on every page, lane column
  headers on the sequencer, correctly positioned delay sync control, wider MIDI routing
  controls, compact filter-mode labels and clearer envelope value readouts.
- Added `FRACTURE_EDITOR_PREVIEW`, a headless renderer for visual QA snapshots on any page.

## Validation

- Added `FRACTURE_SmokeTest`, a headless gate covering parameters, generation, editing,
  per-event pan, playhead tracking, DSP stability, state recall and offline WAV rendering.
- The VST3 and standalone targets build with the Visual Studio 2022 toolchain.
- The installer is built by Inno Setup 6 and the portable ZIP is produced by the packaging
  script.

## Compatibility

- Plug-in state produced by the 0.7.0 APVTS layout remains readable; the `SEQUENCER` event
  tree format is unchanged.
- The installed VST3 identity is unchanged (`Acna` / `Frct`), so DAWs replace the previous
  bundle in place.
