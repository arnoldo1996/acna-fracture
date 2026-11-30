# FRACTURE prototype

A self-contained, browser-playable proof of concept for the FRACTURE percussion workstation specification.

## Open it

Open `fracture.html` in a current Chrome or Edge browser. There is no build step, external library, network access, or account requirement. Press **Play** once to enable browser audio.

## Implemented vertical slice

- Eight editable voices across kick, snare, metallic percussion, sampler, and a tuned 808/sub engine, with punch and transient shaping.
- A 1–16 bar, 16-step sequencer with independent 1–256 step cycles per voice for polymeter and polyrhythms; includes velocity, probability, ratchets, microtiming, swing, and per-event pitch overrides.
- Seeded pattern generation and mutation, with protected tracks.
- Seeded, drum-role-aware generation with kick/snare anchors, Euclidean percussion, syncopation, and swing-aware mutation.
- Per-voice synthesis controls, mixer levels/pan/mute/solo, four glitch controls, and five switchable colour palettes.
- Optional audio-file import for the sampler (held in browser memory for the session).
- Project JSON save/load and undo/redo.
- Local offline WAV rendering for a hit, selected voice stem, or full mix; 16-bit, 24-bit, or 32-bit float at 44.1 or 48 kHz, with optional peak normalisation.

## Scope

This is a playable browser prototype of the end-to-end workflow, not a compiled VST3 or standalone JUCE application. The sample loaded into the sampler is session-only. The next engineering phase for a shipping plugin is to port the event model and DSP to a JUCE C++ core, then add host transport/automation and a native project/sample format.
