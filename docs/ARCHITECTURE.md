# FRACTURE - Architecture

## Overview

FRACTURE is a JUCE audio plug-in with two targets: a VST3 plug-in and a standalone
application. The product is a drum synthesizer and polymetric sequencer, not a sampler.

```
PluginProcessor
  AudioProcessorValueTreeState (APVTS)   host-automatable parameters
  PatternModel                           event grid + deterministic generation
  Transport / sequencer scheduler        host PPQ or internal clock
  DrumVoice x 8                          procedural synthesis
  Master effects                         drive, compressor, crusher, reverb, delay, limiter
  State serialisation                    APVTS tree + SEQUENCER child tree

PluginEditor
  StepButton x 128 visible cells         step grid + vertical editing gestures
  Synth / FX / MIDI pages                parameter attachments
  FractureLookAndFeel                    palette-driven drawing
```

The DSP layer has no dependency on the editor. `Tests/SmokeTest.cpp` instantiates the real
processor and verifies the audio path without a DAW or a window.

---

## Thread model

| Thread | Responsibility |
| --- | --- |
| Audio thread | `processBlock`: transport, sequencer scheduling, voice rendering, effects, MIDI output |
| Message thread | editor construction, parameter attachments, file chooser, WAV render job dispatch |
| Render thread | offline WAV rendering through a dedicated `ThreadPool` job and a private processor instance |

Rules:

- No heap allocation, file I/O, GUI access or blocking locks in steady-state `processBlock`.
- Delay-line storage is sized in `prepareToPlay`.
- Effect settings are read from atomics and cached once per block.
- The offline renderer constructs a private `FractureAudioProcessor`, restores a state
  snapshot, and processes without touching the live instance.
- Seeded generation and step edits are message-thread operations. The event grid uses
  `std::atomic` cells so the audio thread can read without locks.

---

## Parameters

`Source/Parameters.*` owns the stable parameter IDs and the APVTS layout.

Global groups:

- Transport: `tempo`, `tempoSync`, `dawSync`, `swing`, `play`
- Generation: `density`, `variation`, `seed`, `style`, `patternMode`
- MIDI: `midiOut`, `midiTranspose`, `midiRoot`, `midiScale`, `humanise`, `midiCcNumber`
- Drive: `drive`, `driveMix`, `driveTone`, `driveMode`
- Compressor: `punch`, `punchThreshold`, `punchAttack`, `punchRelease`
- Crusher: `crush`, `crushBits`, `crushRate`
- Master: `master`, `ceiling`, `limiterRelease`
- Reverb: `reverb`, `reverbSize`, `reverbDamping`, `reverbWidth`
- Delay: `delay`, `delayFeedback`, `delayTone`, `delayWidth`, `delayDivision`
- UI: `palette`

Per lane (`track1_...` to `track8_...`):

`engine`, `length`, `rate`, `level`, `pan`, `pitch`, `decay`, `waveform`,
`fm`, `noise`, `tone`, `osc1Level`, `osc2Waveform`, `osc2Level`, `osc2Tune`,
`fmRatio`, `filterResonance`, `filterType`, `attack`, `sustain`, `release`,
`mute`, `midiNote`, `midiChannel`, `euclidHits`, `euclidRotation`.

All parameters are exposed through APVTS, so host automation, undo/redo and state recall
work without extra wiring. The editor uses `SliderAttachment`, `ButtonAttachment` and
`ComboBoxAttachment` rather than push/pull code.

---

## Sequencer

Each lane has:

- an independent cycle length in steps (1-256);
- a rate multiplier (1/2, 3/4, 1, 3/2, 2 times the host beat);
- a step row of `PatternEvent` cells.

`PatternEvent` stores velocity, probability, pan, gate, ratchets, microtiming, pitch offset,
MIDI CC value and loop condition. A zero velocity means the step is off. The per-event pan
is combined with the lane pan at block start, and it is emitted as MIDI CC 10 when MIDI
output is enabled.

Scheduling in `processBlock`:

1. Read host BPM, PPQ and play state, or advance the internal PPQ.
2. For each lane, compute the integer ordinal from PPQ and the lane subdivision.
3. When the ordinal changes, evaluate the cell:
   - skip if velocity is zero;
   - compare a deterministic hash to the probability;
   - check the loop condition (`cycleIndex % conditionEvery == 0`);
   - apply swing and microtiming to the pending time;
   - subdivide ratchets across the step interval.
4. Trigger the voice and emit MIDI when enabled.

`hashEvent(seed, track, loop, ordinal)` makes probability, humanisation and ratchets
reproducible. The same seed and pattern always produce the same performance.

Each lane publishes its current step to `playheadSteps` while the transport is running. The
editor polls that atomic array and highlights the active cell, so the grid follows the
internal clock or the host transport without adding work to the audio thread.

Pattern generation (`Source/dsp/PatternModel.cpp`) has two modes:

- **Style generator** - builds kick/snare anchors, then varies hats, clap, toms, rim and
  texture according to the selected style and density.
- **Euclidean** - distributes `euclidHits` pulses across the lane length with rotation.

`mutate` keeps the existing groove and changes velocities, adds ghost hits and rolls within
the variation amount.

---

## Voice synthesis

`fracture::DrumVoice` is a self-contained procedural voice. It supports 16 engine models:

| Family | Engines |
| --- | --- |
| Core | Kick, Snare, Closed Hat, Clap, Open Hat, Tom, Rim, Texture |
| Inspired | 909 Kick, 606 Kick, 909 Snare, 808 Clap, Cowbell, FM Kick, FM Snare, Digital FM |

Each voice renders:

- oscillator A with a selectable wavetable (sine, triangle, saw, square, pulse);
- oscillator B with independent waveform, level and tune;
- FM modulation with a depth and ratio;
- seeded noise;
- a resonant low-pass / band-pass / high-pass filter;
- a gate-aware amp ADSR: attack, exponential decay toward sustain, sustain hold until the
  step gate ends, then release;
- punch and transient envelopes;
- pitch and velocity scaling.

The amp envelope defaults to `sustain = 0%`, which keeps the original percussive exponential
decay. Raising sustain holds the voice at that level until the sequencer gate ends, then the
release stage fades it out. MIDI input uses the natural decay path (no gate release).

Oscillator wavetables are generated once at start-up and read with linear interpolation.
Per-hit coefficients are computed in `trigger()` so the render loop stays branch-light.

---

## Master effects

Order in `processBlock`:

1. Per-voice level and pan.
2. Drive (soft / tape / hard) with mix and tone.
3. Punch compressor.
4. Bit-depth and sample-rate crusher.
5. Reverb.
6. Tempo-synced stereo delay.
7. Master gain.
8. Linked safety limiter.

The delay division is one of 1/8, 1/4, dotted 1/8, 1/2 or 1 bar. The limiter ceiling and
release are independent of master gain. `PANIC` requests a mute at the next block boundary;
the mute is cleared by RUN or by the host transport stopping.

---

## State format

`getStateInformation` writes the APVTS tree with a `SEQUENCER` child:

```
FRACTURE_STATE              APVTS parameters
  SEQUENCER
    TRACK                   one per lane
      STEP index velocity probability pan ratchets
           micro gate pitch cc every
```

Only active steps are stored. `setStateInformation` clears the pattern, restores the events,
replaces the APVTS state and resets the sequencer runtime. This keeps state small and
version-tolerant: missing event properties fall back to the cell defaults.

---

## Editor

- The design canvas is scaled from 40% to 200%. `FractureLookAndFeel::setUiScale` drives
  font sizes and stroke widths; the editor computes a single layout scale and applies it in
  `resized()`.
- Five palettes are defined in `Source/ui/LookAndFeel.cpp` and applied through
  `LookAndFeel_V4` colour IDs. Each lane derives a stable colour from the palette accent.
- The header uses the suite layout: flat panel, wordmark, ACNA AUDIO eyebrow, accent rule,
  page tabs, tempo/sync readout and palette selector.
- The step grid shows 16 columns at a time with a scroll window over the lane's cycle length.
- Nine paint modes (`TRIG`, `VEL`, `PAN`, `PITCH`, `GATE`, `CHANCE`, `TIME`, `HITS`, `CC`)
  drive the same `StepButton` gesture: click/drag to paint, Shift for fine, wheel for nudges,
  right-click for the full event menu, double-click to reset.
- The bottom event inspector binds eight rotary controls to the selected event and exposes
  reset, clear, copy and paste actions.
- The SYNTH page has a draggable amp envelope editor. The A, D, S and R handles write the
  per-voice `attack`, `decay`, `sustain` and `release` parameters through host automation
  gestures. The `ENVELOPE VOICE` chooser selects the lane being edited.
- The playhead is polled from the processor and drawn on the active step of each lane.
- Page tabs swap visibility between SEQUENCER, SYNTH, FX and MIDI / GEN.
- The WAV render menu starts a background job and restores the live state afterwards.

The editor never mutates DSP objects directly. It writes parameters or calls processor
methods that update atomic event cells.

---

## Build and packaging

- CMake fetches JUCE 8.0.6 unless `-DJUCE_DIR` points at a local checkout.
- `COPY_PLUGIN_AFTER_BUILD` is off by default. The explicit `install_vst3` target copies the
  bundle to the system VST3 folder.
- `scripts/build.ps1` configures, builds and runs the smoke test.
- `scripts/package.ps1` builds the Inno Setup installer and a portable ZIP.
- The installer defaults the application to `C:\Program Files\ACNA Audio\FRACTURE` and adds
  a VST3 folder page defaulting to `C:\Program Files\Common Files\VST3`. The chosen VST3
  folder is recorded in the registry so uninstall can remove the bundle.

---

## Extension points

- **New voice engine** - add a branch in `DrumVoice::trigger/render`, extend `engineNames`,
  and expose any new parameter in `Parameters.cpp`.
- **New generator style** - extend `styleNames` and the `switch (track)` rules in
  `PatternModel::generate`.
- **New effect** - add a parameter group, cache its values per block, and insert the stage in
  `processBlock` before the limiter.
- **Shared ACNA module** - the DSP model is plain C++ and has no editor dependency, so it can
  move into a shared ACNA DSP library without changing the plug-in wrapper.

---

## Validation

`FRACTURE_SmokeTest` is the release gate. It checks:

1. parameter registration and count, including amp sustain/release;
2. seeded generation produces events;
3. step editing round-trips;
4. sustained block processing stays finite;
5. the internal clock produces bounded audio;
6. state serialises and restores sequencer events and per-event pan;
7. offline WAV rendering succeeds and writes a valid file.

Run it after every build:

```powershell
build\FRACTURE_SmokeTest_artefacts\Release\FRACTURE_SmokeTest.exe
```
