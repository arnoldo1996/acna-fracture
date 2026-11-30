#include "PluginProcessor.h"

#include <cmath>
#include <iostream>

namespace
{
    int failures = 0;

    void check (bool condition, const char* message)
    {
        if (condition)
        {
            std::cout << "  PASS  " << message << '\n';
            return;
        }

        std::cout << "  FAIL  " << message << '\n';
        ++failures;
    }

    void setParameter (FractureAudioProcessor& processor, const char* id, float value)
    {
        if (auto* parameter = processor.parameters.getParameter (id))
            parameter->setValueNotifyingHost (value);
    }

    bool isFinite (const juce::AudioBuffer<float>& buffer)
    {
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                if (! std::isfinite (buffer.getSample (channel, sample)))
                    return false;

        return true;
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;

    std::cout << "FRACTURE smoke test\n";

    FractureAudioProcessor processor;
    check (processor.parameters.getParameter ("track1_engine") != nullptr, "track parameters are registered");
    check (processor.parameters.getParameter ("track1_sustain") != nullptr, "amp sustain parameter is registered");
    check (processor.parameters.getParameter ("track1_release") != nullptr, "amp release parameter is registered");
    check (processor.parameters.getParameter ("master") != nullptr, "master parameters are registered");
    check (processor.getParameters().size() > 200, "parameter surface is complete");

    processor.prepareToPlay (48000.0, 512);

    setParameter (processor, "play", 1.0f);
    setParameter (processor, "dawSync", 0.0f);
    setParameter (processor, "tempo", 128.0f / 200.0f);

    processor.generatePattern (false);

    bool hasHit = false;
    for (int track = 0; track < FractureAudioProcessor::trackCount && ! hasHit; ++track)
        for (int step = 0; step < 64 && ! hasHit; ++step)
            hasHit = processor.getStepEnabled (track, step);

    check (hasHit, "pattern generator produces events");

    processor.setStepEnabled (0, 0, true);
    processor.setStepVelocity (0, 0, 0.9f);
    processor.setStepPan (0, 0, -0.5f);
    check (processor.getStepEnabled (0, 0), "step editing round-trips");
    check (std::abs (processor.getStepPan (0, 0) + 0.5f) < 0.001f, "per-event pan round-trips");

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    float peak = 0.0f;

    for (int block = 0; block < 96; ++block)
    {
        buffer.clear();
        processor.processBlock (buffer, midi);

        if (! isFinite (buffer))
            break;

        peak = juce::jmax (peak, buffer.getMagnitude (0, buffer.getNumSamples()));
    }

    check (isFinite (buffer), "audio output stays finite");
    check (peak > 0.0001f, "internal clock produces audio");
    check (peak <= 1.0001f, "master limiter bounds the output");

    bool playheadActive = false;
    for (int track = 0; track < FractureAudioProcessor::trackCount; ++track)
        playheadActive = playheadActive || processor.getPlayheadStep (track) >= 0;

    check (playheadActive, "playhead follows the internal clock");

    fracture::DrumVoice envelopeVoice;
    envelopeVoice.trigger (0, 0, 0.45f, 0.2f, 0.75f, 0, 1.0f, 0.0f, 0.0f, 2.0f, 0.15f, 0,
                           0.5f, 1.0f, 0.5f, 0.34f, 0.5f, 1.0f, 0.2f, 1.0f, 48000.0, 12345u);

    float sustainPeak = 0.0f;
    for (int i = 0; i < 24000; ++i)
        sustainPeak = juce::jmax (sustainPeak, std::abs (envelopeVoice.render()));

    check (sustainPeak > 0.01f, "amp sustain holds the voice until the gate ends");

    float releaseTail = 0.0f;
    for (int i = 0; i < 96000; ++i)
    {
        const auto value = std::abs (envelopeVoice.render());

        if (i > 72000)
            releaseTail = juce::jmax (releaseTail, value);
    }

    check (releaseTail < 0.01f, "amp release fades the voice after the gate");

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    check (state.getSize() > 0, "state serialises");

    processor.setStepEnabled (0, 0, false);
    processor.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    check (processor.getStepEnabled (0, 0), "state restores sequencer events");
    check (std::abs (processor.getStepPan (0, 0) + 0.5f) < 0.001f, "state restores per-event pan");

    const auto renderFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("fracture-smoke-render.wav");
    renderFile.deleteFile();

    juce::String renderError;
    const auto rendered = processor.renderPatternToWav (renderFile, 1, 48000.0, state, 128.0, renderError);
    check (rendered, "offline WAV render succeeds");
    check (renderFile.existsAsFile() && renderFile.getSize() > 44, "offline WAV file is written");
    renderFile.deleteFile();

    processor.releaseResources();

    if (failures == 0)
    {
        std::cout << "PASS (0 failures)\n";
        return 0;
    }

    std::cout << "FAIL (" << failures << " failures)\n";
    return 1;
}
