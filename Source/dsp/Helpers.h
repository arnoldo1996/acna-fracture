#pragma once

#include <JuceHeader.h>
#include <array>
#include <cstdint>

namespace fracture
{
    inline float fastSaturate (float value) noexcept
    {
        return value / (1.0f + std::abs (value));
    }

    inline float decibelsToGain (float db) noexcept
    {
        return juce::Decibels::decibelsToGain (db);
    }

    inline uint32_t nextHash (uint32_t value) noexcept
    {
        value ^= value >> 16;
        value *= 0x7feb352du;
        value ^= value >> 15;
        value *= 0x846ca68bu;
        value ^= value >> 16;
        return value;
    }

    inline int quantizeScale (int note, int root, int scale) noexcept
    {
        constexpr std::array<uint16_t, 8> masks {
            0x0fff, // Chromatic
            0x0ab5, // Major
            0x05ad, // Natural minor
            0x06ad, // Dorian
            0x06b5, // Mixolydian
            0x0295, // Major pentatonic
            0x04a9, // Minor pentatonic
            0x04e9  // Blues
        };

        const auto mask = masks[static_cast<size_t> (juce::jlimit (0, static_cast<int> (masks.size()) - 1, scale))];
        auto best = juce::jlimit (0, 127, note);
        auto bestDistance = 128;

        for (int candidate = juce::jmax (0, note - 12); candidate <= juce::jmin (127, note + 12); ++candidate)
        {
            const auto pitchClass = (candidate - root + 12) % 12;

            if ((mask & (1u << pitchClass)) == 0)
                continue;

            const auto distance = std::abs (candidate - note);

            if (distance < bestDistance)
            {
                best = candidate;
                bestDistance = distance;
            }
        }

        return best;
    }
}
