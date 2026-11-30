#pragma once

#include <JuceHeader.h>
#include <cstdint>

namespace fracture
{
    struct DrumVoice
    {
        void trigger (int engineType, int waveformType, float fmAmount, float noiseAmount, float tone,
                      int oscillator2Type, float oscillator1Level, float oscillator2Level, float oscillator2Tune,
                      float fmRatio, float filterResonance, int filterType, float attack,
                      float velocity, float pitch, float decay,
                      float punch, float sustain, float release, float gateSeconds,
                      double sampleRate, uint32_t noiseSeed) noexcept;
        float render() noexcept;
        float nextNoise() noexcept;
        float nextOscillator (double frequency, double& phase) noexcept;

        int engine = 0;
        int waveform = 0;
        float velocity = 0.0f;
        float pitch = 0.48f;
        float decay = 0.3f;
        float punch = 0.5f;
        float sustainLevel = 0.0f;
        float releaseSeconds = 0.15f;
        float gateSeconds = 0.0f;
        float decayEnvelope = 1.0f;
        float releaseGain = 1.0f;
        float releaseMultiplier = 1.0f;
        float fmAmount = 0.45f;
        float noiseAmount = 0.20f;
        int oscillator2Waveform = 0;
        float oscillator1Level = 1.0f;
        float oscillator2Level = 0.15f;
        float oscillator2Tune = 0.0f;
        float fmRatio = 2.0f;
        float filterResonance = 0.15f;
        int filterType = 0;
        float attackCoefficient = 1.0f;
        float attackEnvelope = 1.0f;
        float filterCoefficient = 1.0f;
        float filterState = 0.0f;
        float filterBandState = 0.0f;
        double ageSeconds = 0.0;
        double sampleDuration = 1.0 / 44100.0;
        double phaseScale = 0.0;
        double phase = 0.0;
        double phase2 = 0.0;
        double phase3 = 0.0;
        double oscillatorBPhase = 0.0;
        double fmPhase = 0.0;
        double oscillatorBIncrement = 0.0;
        double fmIncrement = 0.0;
        float envelope = 1.0f;
        float envelopeMultiplier = 1.0f;
        float sweepEnvelope = 1.0f;
        float sweepMultiplier = 1.0f;
        float transientEnvelope = 1.0f;
        float transientMultiplier = 1.0f;
        float noiseEnvelope = 1.0f;
        float noiseMultiplier = 1.0f;
        float auxiliaryEnvelope = 1.0f;
        float thirdEnvelope = 1.0f;
        float thirdMultiplier = 1.0f;
        float auxiliaryMultiplier = 1.0f;
        float auxiliaryFallMultiplier = 1.0f;
        float thirdRisingMultiplier = 1.0f;
        float thirdFallMultiplier = 1.0f;
        bool auxiliaryRising = false;
        bool thirdRising = false;
        bool releasing = false;
        float previousNoise = 0.0f;
        uint32_t noiseState = 0x9e3779b9u;
        bool active = false;
    };
}
