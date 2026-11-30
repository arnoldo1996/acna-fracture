#pragma once

#include "PluginProcessor.h"
#include "Theme.h"

class EnvelopeEditor final : public juce::Component,
                             public juce::SettableTooltipClient,
                             private juce::Timer
{
public:
    explicit EnvelopeEditor (FractureAudioProcessor&);
    ~EnvelopeEditor() override = default;

    void setTrack (int trackIndex);
    int getTrack() const noexcept { return track; }
    void setPalette (const FracturePalette& newPalette);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    enum class Handle { none, attack, decay, sustain, release };

    struct Values
    {
        float attackMs = 0.5f;
        float decaySeconds = 0.34f;
        float sustain = 0.0f;
        float releaseSeconds = 0.15f;
    };

    Values readValues() const;
    juce::RangedAudioParameter* getParameter (Handle) const;
    float getDefaultValue (Handle) const;
    void setParameterValue (Handle, float value);
    void timerCallback() override;

    juce::Rectangle<float> getPlotArea() const;
    Handle hitTest (juce::Point<float> position) const;
    juce::Point<float> getHandlePosition (Handle, const Values&, juce::Rectangle<float> plot) const;
    float getHandleValue (Handle, const Values&) const;
    juce::String getValueText (Handle, const Values&) const;
    juce::String getTrackName() const;

    FractureAudioProcessor& processor;
    int track = 0;
    FracturePalette palette;
    Handle activeHandle = Handle::none;
    float dragStartX = 0.0f;
    float dragStartY = 0.0f;
    float dragStartValue = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnvelopeEditor)
};
