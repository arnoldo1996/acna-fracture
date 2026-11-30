#include "Parameters.h"

namespace
{
    constexpr int trackCount = 8;
    constexpr int maxSteps = 256;

    const juce::StringArray engineNames { "Kick", "Snare", "Closed Hat", "Clap", "Open Hat", "Tom", "Rim", "Texture",
                                         "909 Kick", "606 Kick", "909 Snare", "808 Clap", "Cowbell", "FM Kick", "FM Snare", "Digital FM" };
    const juce::StringArray waveformNames { "Sine", "Triangle", "Saw", "Square", "Pulse" };
    const juce::StringArray rateNames { "1/2x", "3/4x", "1x", "3/2x", "2x" };
    const juce::StringArray styleNames { "EDM", "Trap", "Breaks", "IDM" };
    const juce::StringArray patternModeNames { "STYLE GENERATOR", "EUCLIDEAN" };
    const juce::StringArray midiRootNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const juce::StringArray midiScaleNames { "Chromatic", "Major", "Natural Minor", "Dorian", "Mixolydian", "Major Pentatonic", "Minor Pentatonic", "Blues" };
    const juce::StringArray midiNoteNames = []
    {
        constexpr std::array<const char*, 12> pitchNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        juce::StringArray notes;
        for (int note = 0; note < 128; ++note)
            notes.add (juce::String (pitchNames[static_cast<size_t> (note % 12)]) + juce::String (note / 12 - 1));
        return notes;
    }();
    const juce::StringArray midiChannelNames { "Channel 1", "Channel 2", "Channel 3", "Channel 4", "Channel 5", "Channel 6", "Channel 7", "Channel 8",
                                               "Channel 9", "Channel 10", "Channel 11", "Channel 12", "Channel 13", "Channel 14", "Channel 15", "Channel 16" };
    const juce::StringArray paletteNames { "LAB LIME", "VIOLET", "SIGNAL AMBER", "ICE BLUE", "CRIMSON" };
    const juce::StringArray delayDivisionNames { "1/8", "1/4", "DOTTED 1/8", "1/2", "1 BAR" };
    const juce::StringArray driveModeNames { "SOFT", "TAPE", "HARD" };
    const juce::StringArray filterModeNames { "LOW PASS", "BAND PASS", "HIGH PASS" };
}

juce::String fracture::trackParamId (int track, const juce::String& suffix)
{
    return "track" + juce::String (track + 1) + "_" + suffix;
}

juce::AudioProcessorValueTreeState::ParameterLayout fracture::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    const auto id = [] (const char* name) { return ParameterID { name, 1 }; };
    const auto floatParameter = [&] (const char* name, const char* label, float minimum, float maximum,
                                     float value, float step = 0.01f)
    {
        layout.add (std::make_unique<AudioParameterFloat> (id (name), name,
            NormalisableRange<float> { minimum, maximum, step }, value, AudioParameterFloatAttributes().withLabel (label)));
    };

    floatParameter ("tempo", "BPM", 60.0f, 200.0f, 142.0f, 0.1f);
    layout.add (std::make_unique<AudioParameterBool> (id ("tempoSync"), "Tempo Sync", true));
    layout.add (std::make_unique<AudioParameterBool> (id ("dawSync"), "DAW Transport Sync", true));
    floatParameter ("swing", "%", 0.0f, 0.70f, 0.16f);
    floatParameter ("density", "%", 0.15f, 1.0f, 0.66f);
    floatParameter ("variation", "%", 0.0f, 1.0f, 0.38f);
    layout.add (std::make_unique<AudioParameterInt> (id ("seed"), "Seed", 1, 999999, 2137));
    layout.add (std::make_unique<AudioParameterChoice> (id ("style"), "Style", styleNames, 0));
    layout.add (std::make_unique<AudioParameterBool> (id ("play"), "Internal Play", false));
    layout.add (std::make_unique<AudioParameterBool> (id ("midiOut"), "MIDI Output", true));
    layout.add (std::make_unique<AudioParameterChoice> (id ("patternMode"), "Pattern Mode", patternModeNames, 0));
    layout.add (std::make_unique<AudioParameterInt> (id ("midiTranspose"), "MIDI Transpose", -24, 24, 0));
    layout.add (std::make_unique<AudioParameterChoice> (id ("midiRoot"), "Scale Root", midiRootNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (id ("midiScale"), "Scale", midiScaleNames, 0));
    floatParameter ("humanise", "%", 0.0f, 100.0f, 12.0f, 1.0f);
    layout.add (std::make_unique<AudioParameterInt> (id ("midiCcNumber"), "Step CC Number", 1, 127, 1));
    layout.add (std::make_unique<AudioParameterChoice> (id ("palette"), "Colour Palette", paletteNames, 0));
    floatParameter ("drive", "%", 0.0f, 100.0f, 20.0f);
    floatParameter ("driveMix", "%", 0.0f, 100.0f, 100.0f);
    floatParameter ("driveTone", "%", 0.0f, 100.0f, 72.0f);
    layout.add (std::make_unique<AudioParameterChoice> (id ("driveMode"), "Drive Character", driveModeNames, 0));
    floatParameter ("punch", "%", 0.0f, 100.0f, 56.0f);
    floatParameter ("punchThreshold", "dB", -30.0f, 0.0f, -8.0f, 0.1f);
    floatParameter ("punchAttack", "ms", 0.1f, 80.0f, 8.0f, 0.1f);
    floatParameter ("punchRelease", "ms", 10.0f, 500.0f, 110.0f, 1.0f);
    floatParameter ("crush", "%", 0.0f, 100.0f, 0.0f);
    floatParameter ("crushBits", "bit", 4.0f, 16.0f, 10.0f, 1.0f);
    floatParameter ("crushRate", "x", 1.0f, 16.0f, 1.0f, 1.0f);
    floatParameter ("master", "dB", -24.0f, 6.0f, -6.0f, 0.1f);
    floatParameter ("ceiling", "dBFS", -6.0f, -0.1f, -0.8f, 0.1f);
    floatParameter ("limiterRelease", "ms", 10.0f, 300.0f, 80.0f, 1.0f);
    floatParameter ("reverb", "%", 0.0f, 100.0f, 12.0f);
    floatParameter ("reverbSize", "%", 10.0f, 98.0f, 64.0f);
    floatParameter ("reverbDamping", "%", 0.0f, 100.0f, 46.0f);
    floatParameter ("reverbWidth", "%", 0.0f, 100.0f, 86.0f);
    floatParameter ("delay", "%", 0.0f, 100.0f, 0.0f);
    floatParameter ("delayFeedback", "%", 0.0f, 88.0f, 32.0f);
    floatParameter ("delayTone", "%", 0.0f, 100.0f, 70.0f);
    floatParameter ("delayWidth", "%", 0.0f, 100.0f, 75.0f);
    layout.add (std::make_unique<AudioParameterChoice> (id ("delayDivision"), "Delay Division", delayDivisionNames, 2));

    constexpr std::array<int, 8> defaultLengths { 16, 16, 16, 16, 12, 12, 24, 9 };
    constexpr std::array<int, 8> defaultRates { 2, 2, 2, 2, 0, 2, 3, 1 };
    constexpr std::array<float, 8> defaultDecay { 0.34f, 0.23f, 0.085f, 0.22f, 0.52f, 0.30f, 0.10f, 0.44f };
    constexpr std::array<int, 8> defaultMidiNotes { 36, 38, 42, 39, 46, 45, 37, 49 };
    constexpr std::array<int, 8> defaultEuclideanHits { 4, 4, 8, 2, 4, 2, 4, 3 };
    const auto percentAttributes = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float value, int) { return String (roundToInt (value * 100.0f)) + " %"; })
        .withValueFromStringFunction ([] (const String& text) { return text.getFloatValue() / 100.0f; });

    for (int track = 0; track < trackCount; ++track)
    {
        const auto engineId = trackParamId (track, "engine");
        const auto lengthId = trackParamId (track, "length");
        const auto rateId = trackParamId (track, "rate");
        const auto levelId = trackParamId (track, "level");
        const auto panId = trackParamId (track, "pan");
        const auto pitchId = trackParamId (track, "pitch");
        const auto decayId = trackParamId (track, "decay");
        const auto waveformId = trackParamId (track, "waveform");
        const auto fmId = trackParamId (track, "fm");
        const auto noiseId = trackParamId (track, "noise");
        const auto toneId = trackParamId (track, "tone");
        const auto oscillator2Id = trackParamId (track, "osc2Waveform");
        const auto oscillator1LevelId = trackParamId (track, "osc1Level");
        const auto oscillator2LevelId = trackParamId (track, "osc2Level");
        const auto oscillator2TuneId = trackParamId (track, "osc2Tune");
        const auto fmRatioId = trackParamId (track, "fmRatio");
        const auto filterResonanceId = trackParamId (track, "filterResonance");
        const auto filterTypeId = trackParamId (track, "filterType");
        const auto attackId = trackParamId (track, "attack");
        const auto sustainId = trackParamId (track, "sustain");
        const auto releaseId = trackParamId (track, "release");
        const auto muteId = trackParamId (track, "mute");
        const auto midiNoteId = trackParamId (track, "midiNote");
        const auto midiChannelId = trackParamId (track, "midiChannel");
        const auto euclideanHitsId = trackParamId (track, "euclidHits");
        const auto euclideanRotationId = trackParamId (track, "euclidRotation");

        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { engineId, 1 }, "Voice " + String (track + 1) + " Engine", engineNames, track));
        layout.add (std::make_unique<AudioParameterInt> (ParameterID { lengthId, 1 }, "Voice " + String (track + 1) + " Cycle Length", 1, maxSteps, defaultLengths[static_cast<size_t> (track)]));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { rateId, 1 }, "Voice " + String (track + 1) + " Rate", rateNames, defaultRates[static_cast<size_t> (track)]));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { levelId, 1 }, "Voice " + String (track + 1) + " Level", NormalisableRange<float> { -24.0f, 6.0f, 0.1f }, -3.0f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { panId, 1 }, "Voice " + String (track + 1) + " Pan", NormalisableRange<float> { -1.0f, 1.0f, 0.01f }, 0.0f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pitchId, 1 }, "Voice " + String (track + 1) + " Pitch", NormalisableRange<float> { 0.0f, 1.0f, 0.001f }, track == 0 ? 0.45f : 0.50f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { decayId, 1 }, "Voice " + String (track + 1) + " Decay", NormalisableRange<float> { 0.04f, 1.8f, 0.001f }, defaultDecay[static_cast<size_t> (track)]));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { waveformId, 1 }, "Voice " + String (track + 1) + " Oscillator", waveformNames, 0));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { fmId, 1 }, "Voice " + String (track + 1) + " FM Amount", NormalisableRange<float> { 0.0f, 1.0f, 0.01f }, 0.45f, percentAttributes));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { noiseId, 1 }, "Voice " + String (track + 1) + " Noise Amount", NormalisableRange<float> { 0.0f, 1.0f, 0.01f }, 0.70f, percentAttributes));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { toneId, 1 }, "Voice " + String (track + 1) + " Tone", NormalisableRange<float> { 0.0f, 1.0f, 0.01f }, 0.75f, percentAttributes));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { oscillator1LevelId, 1 }, "Voice " + String (track + 1) + " Oscillator A Level", NormalisableRange<float> { 0.0f, 1.0f, 0.01f }, 1.0f, percentAttributes));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { oscillator2Id, 1 }, "Voice " + String (track + 1) + " Oscillator B Waveform", waveformNames, 0));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { oscillator2TuneId, 1 }, "Voice " + String (track + 1) + " Oscillator B Tune", NormalisableRange<float> { -24.0f, 24.0f, 0.1f }, 0.0f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { oscillator2LevelId, 1 }, "Voice " + String (track + 1) + " Oscillator B Level", NormalisableRange<float> { 0.0f, 1.0f, 0.01f }, 0.0f, percentAttributes));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { fmRatioId, 1 }, "Voice " + String (track + 1) + " FM Ratio", NormalisableRange<float> { 0.5f, 8.0f, 0.01f }, 2.0f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { filterResonanceId, 1 }, "Voice " + String (track + 1) + " Filter Resonance", NormalisableRange<float> { 0.0f, 0.95f, 0.01f }, 0.15f, percentAttributes));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { filterTypeId, 1 }, "Voice " + String (track + 1) + " Filter Type", filterModeNames, 0));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { attackId, 1 }, "Voice " + String (track + 1) + " Amp Attack", NormalisableRange<float> { 0.0f, 200.0f, 0.1f }, 0.5f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { sustainId, 1 }, "Voice " + String (track + 1) + " Amp Sustain", NormalisableRange<float> { 0.0f, 1.0f, 0.01f }, 0.0f, percentAttributes));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { releaseId, 1 }, "Voice " + String (track + 1) + " Amp Release", NormalisableRange<float> { 0.01f, 2.0f, 0.001f }, 0.15f));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { muteId, 1 }, "Voice " + String (track + 1) + " Mute", false));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { midiNoteId, 1 }, "Voice " + String (track + 1) + " MIDI Note", midiNoteNames, defaultMidiNotes[static_cast<size_t> (track)]));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { midiChannelId, 1 }, "Voice " + String (track + 1) + " MIDI Channel", midiChannelNames, track));
        layout.add (std::make_unique<AudioParameterInt> (ParameterID { euclideanHitsId, 1 }, "Voice " + String (track + 1) + " Euclidean Hits", 0, maxSteps, defaultEuclideanHits[static_cast<size_t> (track)]));
        layout.add (std::make_unique<AudioParameterInt> (ParameterID { euclideanRotationId, 1 }, "Voice " + String (track + 1) + " Pattern Rotation", -maxSteps, maxSteps, 0));
    }
    return layout;
}
