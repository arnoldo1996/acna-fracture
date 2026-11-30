#include "DrumVoice.h"
#include "Helpers.h"

namespace
{
    using fracture::fastSaturate;
    using fracture::decibelsToGain;

    constexpr size_t sineTableLength = 2048;
    constexpr double inverseTwoPi = 1.0 / juce::MathConstants<double>::twoPi;

    const std::array<std::array<float, sineTableLength + 1>, 5> oscillatorTables = []
    {
        std::array<std::array<float, sineTableLength + 1>, 5> tables {};
        for (size_t i = 0; i <= sineTableLength; ++i)
        {
            const auto phase = static_cast<double> (i) / static_cast<double> (sineTableLength);
            const auto sine = std::sin (juce::MathConstants<double>::twoPi * phase);
            tables[0][i] = static_cast<float> (sine);
            tables[1][i] = static_cast<float> (2.0 / juce::MathConstants<double>::pi * std::asin (sine));
            tables[2][i] = static_cast<float> (2.0 * phase - 1.0);
            tables[3][i] = phase < 0.5 ? 1.0f : -1.0f;
            tables[4][i] = phase < 0.25 ? 1.0f : -1.0f;
        }
        return tables;
    }();

    float lookupOscillator (double phase, int waveform) noexcept
    {
        while (phase < 0.0)
            phase += juce::MathConstants<double>::twoPi;
        while (phase >= juce::MathConstants<double>::twoPi)
            phase -= juce::MathConstants<double>::twoPi;
        const auto tablePosition = phase * (static_cast<double> (sineTableLength) * inverseTwoPi);
        const auto index = static_cast<size_t> (tablePosition);
        const auto table = static_cast<size_t> (juce::jlimit (0, 4, waveform));
        if (index >= sineTableLength)
            return oscillatorTables[table][0];
        const auto fraction = static_cast<float> (tablePosition - static_cast<double> (index));
        const auto& values = oscillatorTables[table];
        return values[index] + (values[index + 1] - values[index]) * fraction;
    }

    float decayMultiplier (double rate, double sampleRate) noexcept
    {
        return static_cast<float> (std::exp (-rate / sampleRate));
    }
}

void fracture::DrumVoice::trigger (int engineType, int waveformType, float fmIn, float noiseIn, float toneIn,
                                                  int oscillator2Type, float oscillator1LevelIn, float oscillator2LevelIn,
                                                  float oscillator2TuneIn, float fmRatioIn, float filterResonanceIn,
                                                  int filterTypeIn, float attackIn, float velocityIn, float pitchIn, float decayIn,
                                                  float punchIn, float sustainIn, float releaseIn, float gateIn,
                                                  double sampleRate, uint32_t seed) noexcept
{
    engine = juce::jlimit (0, 15, engineType);
    waveform = juce::jlimit (0, 4, waveformType);
    velocity = juce::jlimit (0.0f, 1.5f, velocityIn);
    pitch = juce::jlimit (0.0f, 1.0f, pitchIn);
    decay = juce::jlimit (0.04f, 1.8f, decayIn);
    punch = juce::jlimit (0.0f, 1.0f, punchIn);
    sustainLevel = juce::jlimit (0.0f, 1.0f, sustainIn);
    releaseSeconds = juce::jlimit (0.01f, 2.0f, releaseIn);
    gateSeconds = juce::jmax (0.0f, gateIn);
    decayEnvelope = 1.0f;
    releaseGain = 1.0f;
    releasing = false;
    releaseMultiplier = decayMultiplier (1.0 / static_cast<double> (releaseSeconds), sampleRate);
    fmAmount = juce::jlimit (0.0f, 1.0f, fmIn);
    noiseAmount = juce::jlimit (0.0f, 1.0f, noiseIn);
    oscillator2Waveform = juce::jlimit (0, 4, oscillator2Type);
    oscillator1Level = juce::jlimit (0.0f, 1.0f, oscillator1LevelIn);
    oscillator2Level = juce::jlimit (0.0f, 1.0f, oscillator2LevelIn);
    oscillator2Tune = juce::jlimit (-24.0f, 24.0f, oscillator2TuneIn);
    fmRatio = juce::jlimit (0.5f, 8.0f, fmRatioIn);
    filterResonance = juce::jlimit (0.0f, 0.95f, filterResonanceIn);
    filterType = juce::jlimit (0, 2, filterTypeIn);
    const auto cutoff = 120.0 + 17880.0 * std::pow (static_cast<double> (juce::jlimit (0.0f, 1.0f, toneIn)), 2.0);
    sampleRate = juce::jmax (1.0, sampleRate);
    const auto safeCutoff = juce::jlimit (20.0, sampleRate * 0.45, cutoff);
    const auto attackSeconds = static_cast<double> (juce::jlimit (0.0f, 200.0f, attackIn)) * 0.001;
    ageSeconds = 0.0;
    sampleDuration = 1.0 / sampleRate;
    phaseScale = juce::MathConstants<double>::twoPi / sampleRate;
    phase = phase2 = phase3 = oscillatorBPhase = fmPhase = 0.0;
    const auto oscillatorBaseFrequency = 36.0 * std::exp2 (static_cast<double> (pitch) * 5.1);
    oscillatorBIncrement = oscillatorBaseFrequency * std::exp2 (static_cast<double> (oscillator2Tune) / 12.0) * phaseScale;
    fmIncrement = oscillatorBaseFrequency * static_cast<double> (fmRatio) * phaseScale;
    filterCoefficient = static_cast<float> (std::tan (juce::MathConstants<double>::pi * safeCutoff / sampleRate));
    filterState = filterBandState = 0.0f;
    attackCoefficient = attackSeconds > 0.00001 ? static_cast<float> (std::exp (-1.0 / (attackSeconds * sampleRate))) : 0.0f;
    attackEnvelope = attackCoefficient > 0.0f ? 0.0f : 1.0f;
    envelope = sweepEnvelope = transientEnvelope = noiseEnvelope = auxiliaryEnvelope = thirdEnvelope = 1.0f;
    envelopeMultiplier = decayMultiplier (1.0 / static_cast<double> (decay), sampleRate);
    sweepMultiplier = decayMultiplier (23.0, sampleRate);
    transientMultiplier = decayMultiplier (36.0, sampleRate);
    noiseMultiplier = decayMultiplier (620.0, sampleRate);
    thirdMultiplier = decayMultiplier (100.0, sampleRate);
    auxiliaryMultiplier = decayMultiplier (160.0, sampleRate);
    auxiliaryFallMultiplier = decayMultiplier (180.0, sampleRate);
    thirdRisingMultiplier = decayMultiplier (-160.0, sampleRate);
    thirdFallMultiplier = decayMultiplier (160.0, sampleRate);
    auxiliaryRising = false;
    thirdRising = false;

    if (engine == 0 || engine == 8 || engine == 9 || engine == 13)
        sweepMultiplier = decayMultiplier (1.0 / (engine == 9 ? 0.032 : 0.043), sampleRate);
    else if (engine == 1 || engine == 10 || engine == 14)
    {
        transientMultiplier = decayMultiplier (engine == 10 ? 48.0 : 35.0, sampleRate);
        thirdMultiplier = decayMultiplier (17.0, sampleRate);
    }
    else if (engine == 2 || engine == 4)
    {
        sweepMultiplier = decayMultiplier (16.0 + (1.0f - decay / 1.8f) * 22.0f, sampleRate);
    }
    else if (engine == 3 || engine == 11)
    {
        transientMultiplier = decayMultiplier (170.0, sampleRate);
        auxiliaryEnvelope = static_cast<float> (std::exp (-0.012 * 180.0));
        auxiliaryMultiplier = decayMultiplier (-180.0, sampleRate);
        auxiliaryRising = true;
        thirdEnvelope = static_cast<float> (std::exp (-0.024 * 160.0));
        thirdRisingMultiplier = decayMultiplier (-160.0, sampleRate);
        thirdRising = true;
        thirdMultiplier = decayMultiplier (160.0, sampleRate);
        noiseMultiplier = decayMultiplier (28.0, sampleRate);
    }
    else if (engine == 5)
    {
        sweepMultiplier = decayMultiplier (1.0 / 0.055, sampleRate);
        transientMultiplier = decayMultiplier (35.0, sampleRate);
        noiseMultiplier = decayMultiplier (95.0, sampleRate);
    }
    else if (engine == 6)
    {
        transientMultiplier = decayMultiplier (28.0 + 1.0 / decay, sampleRate);
        noiseMultiplier = decayMultiplier (280.0, sampleRate);
    }
    else if (engine == 7 || engine == 15)
        sweepMultiplier = decayMultiplier (4.8, sampleRate);
    else if (engine == 12)
    {
        envelopeMultiplier = decayMultiplier (32.0, sampleRate);
        transientMultiplier = decayMultiplier (45.0, sampleRate);
    }
    if (engine == 8 || engine == 9)
    {
        noiseMultiplier = decayMultiplier (engine == 8 ? 520.0 : 740.0, sampleRate);
        transientMultiplier = decayMultiplier (engine == 8 ? 42.0 : 58.0, sampleRate);
    }

    if (engine == 13 || engine == 14 || engine == 15)
        transientMultiplier = decayMultiplier (engine == 13 ? 30.0 : 24.0, sampleRate);
    previousNoise = 0.0f;
    noiseState = seed != 0 ? seed : 0x9e3779b9u;
    active = true;
}

float fracture::DrumVoice::nextNoise() noexcept
{
    noiseState ^= noiseState << 13;
    noiseState ^= noiseState >> 17;
    noiseState ^= noiseState << 5;
    return static_cast<float> (noiseState & 0x00ffffffu) / 8388607.5f - 1.0f;
}

float fracture::DrumVoice::nextOscillator (double frequency, double& sinePhase) noexcept
{
    sinePhase += frequency * phaseScale;
    if (sinePhase >= juce::MathConstants<double>::twoPi)
        sinePhase -= juce::MathConstants<double>::twoPi;
    return lookupOscillator (sinePhase, waveform);
}

float fracture::DrumVoice::render() noexcept
{
    if (! active)
        return 0.0f;

    const auto noise = nextNoise() * noiseAmount;
    float sample = 0.0f;

    switch (engine)
    {
        case 0: // Tuned, pitch-swept 808 / EDM kick with a transient click.
        {
            const auto base = 34.0 + pitch * 48.0;
            const auto start = base * (2.0 + pitch * 2.2);
            const auto frequency = base + (start - base) * sweepEnvelope;
            const auto body = nextOscillator (frequency, phase);
            const auto click = (noise - previousNoise * 0.55f) * noiseEnvelope * 0.38f;
            previousNoise = noise;
            const auto transient = 1.0f + punch * 1.15f * transientEnvelope;
            sample = (body * 0.92f + click) * envelope * transient;
            break;
        }
        case 1: // Noise snap with a pitched, resonant snare body.
        {
            const auto highNoise = noise - previousNoise * 0.82f;
            previousNoise = noise;
            const auto body = nextOscillator (145.0 + pitch * 110.0, phase);
            const auto snap = highNoise * (0.76f + punch * 0.34f) * transientEnvelope;
            sample = (snap + body * thirdEnvelope * 0.23f) * envelope;
            break;
        }
        case 2: // Tight, bright metallic closed hat.
        {
            const auto highNoise = noise - previousNoise * 0.91f;
            previousNoise = noise;
            const auto metal = nextOscillator (4300.0 + pitch * 1700.0, phase)
                             + 0.65f * nextOscillator (6120.0 + pitch * 2400.0, phase2)
                             + 0.45f * nextOscillator (8100.0 + pitch * 1900.0, phase3);
            sample = (highNoise * 0.74f + metal * 0.18f) * sweepEnvelope;
            break;
        }
        case 3: // Three transient clap bursts with a short noise tail.
        {
            const auto burst = transientEnvelope + 0.78f * auxiliaryEnvelope + 0.56f * thirdEnvelope;
            const auto body = nextOscillator (920.0 + pitch * 800.0, phase) * noiseEnvelope;
            sample = (noise * burst * 0.68f + noise * envelope * 0.22f + body * 0.08f) * (1.0f + punch * 0.22f);
            break;
        }
        case 4: // Open metallic hat, with a longer noise wash.
        {
            const auto highNoise = noise - previousNoise * 0.89f;
            previousNoise = noise;
            const auto metal = nextOscillator (3900.0 + pitch * 1500.0, phase)
                             + 0.70f * nextOscillator (5700.0 + pitch * 1700.0, phase2)
                             + 0.50f * nextOscillator (7600.0 + pitch * 1200.0, phase3);
            sample = (highNoise * 0.77f + metal * 0.20f) * envelope;
            break;
        }
        case 5: // Tuned tom with a quick downward pitch contour.
        {
            const auto base = 78.0 + pitch * 190.0;
            const auto frequency = base * (1.0 + 0.75 * sweepEnvelope);
            sample = nextOscillator (frequency, phase) * envelope * (1.0f + punch * 0.35f * transientEnvelope);
            sample += noise * noiseEnvelope * 0.08f;
            break;
        }
        case 6: // Rimshot / synthetic woodblock.
        {
            const auto body = nextOscillator (570.0 + pitch * 900.0, phase);
            const auto overtone = nextOscillator (1560.0 + pitch * 1800.0, phase2);
            sample = (body * 0.60f + overtone * 0.30f + noise * noiseEnvelope * 0.45f) * transientEnvelope;
            break;
        }
        case 7: // Noisy, descending metallic texture.
        {
            const auto frequency = (900.0 + pitch * 2500.0) * sweepEnvelope;
            const auto modulator = nextOscillator (frequency * 1.618, phase2);
            const auto fm = lookupOscillator (phase + modulator * (0.15 + fmAmount * 2.2), waveform);
            phase += frequency * phaseScale;
            if (phase >= juce::MathConstants<double>::twoPi)
                phase -= juce::MathConstants<double>::twoPi;
            const auto highNoise = noise - previousNoise * 0.84f;
            previousNoise = noise;
            sample = (fm * 0.42f + highNoise * 0.50f) * envelope;
            break;
        }
        case 8: // 909-style low fundamental with a sharper, saturated transient.
        {
            const auto base = 31.0 + pitch * 54.0;
            const auto body = nextOscillator (base + base * 3.3 * sweepEnvelope, phase);
            const auto click = (noise - previousNoise * 0.5f) * noiseEnvelope;
            previousNoise = noise;
            sample = (body * 0.90f + click * 0.22f) * envelope * (1.0f + punch * 0.8f * transientEnvelope);
            break;
        }
        case 9: // 606-style compact, bright kick.
        {
            const auto base = 48.0 + pitch * 55.0;
            const auto body = nextOscillator (base + base * 2.6 * sweepEnvelope, phase);
            const auto click = (noise - previousNoise * 0.68f) * noiseEnvelope;
            previousNoise = noise;
            sample = (body * 0.72f + click * 0.42f) * envelope;
            break;
        }
        case 10: // 909-style bright snare with a stronger tuned body.
        {
            const auto highNoise = noise - previousNoise * 0.88f;
            previousNoise = noise;
            const auto body = nextOscillator (178.0 + pitch * 130.0, phase)
                            + 0.35f * nextOscillator (330.0 + pitch * 210.0, phase2);
            sample = (highNoise * 0.82f * transientEnvelope + body * thirdEnvelope * 0.34f) * envelope;
            break;
        }
        case 11: // Wider, layered 808-style clap.
        {
            const auto highNoise = noise - previousNoise * 0.72f;
            previousNoise = noise;
            const auto burst = transientEnvelope + 0.92f * auxiliaryEnvelope + 0.72f * thirdEnvelope;
            sample = (highNoise * burst * 0.74f + noise * envelope * 0.24f) * (1.0f + punch * 0.25f);
            break;
        }
        case 12: // Classic two-tone cowbell with a short, clipped decay.
        {
            const auto low = nextOscillator (545.0 + pitch * 110.0, phase);
            const auto high = nextOscillator (812.0 + pitch * 160.0, phase2);
            const auto metallic = low + 0.82f * high;
            sample = fastSaturate (metallic * 1.8f) * envelope * (0.82f + 0.18f * transientEnvelope);
            break;
        }
        case 13: // Modern FM kick, with a decaying modulator for a focused attack.
        {
            const auto base = 38.0 + pitch * 60.0;
            const auto modulator = nextOscillator (base * 2.0, phase2);
            const auto carrier = lookupOscillator (phase + modulator * (0.05 + fmAmount * 2.4 * sweepEnvelope), waveform);
            phase += (base + base * 2.0 * sweepEnvelope) * phaseScale;
            if (phase >= juce::MathConstants<double>::twoPi) phase -= juce::MathConstants<double>::twoPi;
            sample = carrier * envelope * (1.0f + punch * 0.75f * transientEnvelope);
            break;
        }
        case 14: // Metallic FM snare over a filtered noise snap.
        {
            const auto highNoise = noise - previousNoise * 0.86f;
            previousNoise = noise;
            const auto modulator = nextOscillator (620.0 + pitch * 500.0, phase2);
            const auto body = lookupOscillator (phase + modulator * (0.08 + fmAmount * 1.5 * transientEnvelope), waveform);
            phase += (190.0 + pitch * 130.0) * phaseScale;
            if (phase >= juce::MathConstants<double>::twoPi) phase -= juce::MathConstants<double>::twoPi;
            sample = (highNoise * 0.72f * transientEnvelope + body * thirdEnvelope * 0.48f) * envelope;
            break;
        }
        default: // Digital additive/FM oscillator with a sharp, evolving metallic spectrum.
        {
            const auto frequency = (720.0 + pitch * 3200.0) * sweepEnvelope;
            const auto modulator = nextOscillator (frequency * (1.5 + pitch), phase2);
            const auto carrier = lookupOscillator (phase + modulator * (0.08 + fmAmount * (0.9 + punch * 1.5)), waveform);
            const auto edge = nextOscillator (frequency * 3.0, phase3);
            phase += frequency * phaseScale;
            if (phase >= juce::MathConstants<double>::twoPi) phase -= juce::MathConstants<double>::twoPi;
            const auto highNoise = noise - previousNoise * 0.84f;
            previousNoise = noise;
            sample = (carrier * 0.58f + edge * 0.20f + highNoise * 0.22f) * envelope;
            break;
        }
    }

    sample = sample * oscillator1Level;
    if (oscillator2Level > 0.0001f)
    {
        const auto modulator = lookupOscillator (fmPhase, waveform);
        fmPhase += fmIncrement;
        if (fmPhase >= juce::MathConstants<double>::twoPi) fmPhase -= juce::MathConstants<double>::twoPi;
        const auto oscillatorB = lookupOscillator (oscillatorBPhase + modulator * static_cast<double> (fmAmount) * 0.8,
                                                    oscillator2Waveform);
        oscillatorBPhase += oscillatorBIncrement;
        if (oscillatorBPhase >= juce::MathConstants<double>::twoPi) oscillatorBPhase -= juce::MathConstants<double>::twoPi;
        sample += oscillatorB * envelope * oscillator2Level;
    }
    sample += noise * noiseEnvelope * 0.12f;

    const auto damping = 2.0f - filterResonance * 1.9f;
    const auto high = sample - filterBandState;
    const auto bandInput = (filterState + filterCoefficient * high) /
                           (1.0f + filterCoefficient * (filterCoefficient + damping));
    const auto low = filterBandState + filterCoefficient * bandInput;
    const auto highOutput = high - damping * bandInput;
    filterState = 2.0f * bandInput - filterState;
    filterBandState = 2.0f * low - filterBandState;
    sample = filterType == 1 ? bandInput : (filterType == 2 ? highOutput : low);

    if (attackCoefficient > 0.0f)
        attackEnvelope += (1.0f - attackEnvelope) * (1.0f - attackCoefficient);

    if (gateSeconds > 0.0f && ! releasing && ageSeconds >= static_cast<double> (gateSeconds))
        releasing = true;

    if (releasing)
        releaseGain *= releaseMultiplier;

    sample *= attackEnvelope * releaseGain;

    ageSeconds += sampleDuration;
    decayEnvelope *= envelopeMultiplier;
    envelope = sustainLevel + (1.0f - sustainLevel) * decayEnvelope;
    sweepEnvelope *= sweepMultiplier;
    transientEnvelope *= transientMultiplier;
    noiseEnvelope *= noiseMultiplier;
    if (auxiliaryRising && ageSeconds >= 0.012)
    {
        auxiliaryRising = false;
        auxiliaryMultiplier = auxiliaryFallMultiplier;
    }
    if (thirdRising && ageSeconds >= 0.024)
    {
        thirdRising = false;
        thirdMultiplier = thirdFallMultiplier;
    }
    auxiliaryEnvelope *= auxiliaryMultiplier;
    thirdEnvelope *= thirdRising ? thirdRisingMultiplier : thirdMultiplier;

    if (releasing)
    {
        if (releaseGain < 1.0e-4f)
            active = false;
    }
    else if (sustainLevel < 0.001f && ageSeconds > static_cast<double> (decay) * 7.0)
        active = false;
    else if (gateSeconds <= 0.0f && ageSeconds > static_cast<double> (decay) * 7.0)
        active = false;

    if (std::abs (sample) < 1.0e-7f && ageSeconds > 0.01)
        active = false;

    return sample * velocity;
}
