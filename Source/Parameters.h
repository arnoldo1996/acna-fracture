#pragma once

#include <JuceHeader.h>

namespace fracture
{
    juce::String trackParamId (int track, const juce::String& suffix);
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
}
