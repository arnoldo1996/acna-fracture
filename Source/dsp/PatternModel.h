#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>

namespace fracture
{
    struct PatternEvent
    {
        std::atomic<float> velocity { 0.0f };
        std::atomic<float> probability { 1.0f };
        std::atomic<float> pan { 0.0f };
        std::atomic<float> gate { 0.8f };
        std::atomic<int> ratchets { 1 };
        std::atomic<int> microtiming { 0 };
        std::atomic<int> pitchOffset { 0 };
        std::atomic<int> ccValue { -1 };
        std::atomic<int> conditionEvery { 1 };
    };

    struct PatternGeneratorSettings
    {
        int seed = 2137;
        int style = 0;
        float density = 0.66f;
        float variation = 0.38f;
        bool mutate = false;
        bool euclidean = false;
        std::array<int, 8> lengths { 16, 16, 16, 16, 12, 12, 24, 9 };
        std::array<int, 8> euclideanHits { 4, 4, 8, 2, 4, 2, 4, 3 };
        std::array<int, 8> euclideanRotations {};
    };

    class PatternModel
    {
    public:
        static constexpr int trackCount = 8;
        static constexpr int maxSteps = 256;

        bool getStepEnabled (int track, int step) const noexcept;
        float getStepVelocity (int track, int step) const noexcept;
        float getStepProbability (int track, int step) const noexcept;
        float getStepPan (int track, int step) const noexcept;
        int getStepRatchets (int track, int step) const noexcept;
        int getStepMicrotiming (int track, int step) const noexcept;
        int getStepPitchOffset (int track, int step) const noexcept;
        float getStepGate (int track, int step) const noexcept;
        int getStepCcValue (int track, int step) const noexcept;
        int getStepCondition (int track, int step) const noexcept;

        void setStepEnabled (int track, int step, bool enabled) noexcept;
        void setStepVelocity (int track, int step, float value) noexcept;
        void setStepProbability (int track, int step, float value) noexcept;
        void setStepPan (int track, int step, float value) noexcept;
        void setStepRatchets (int track, int step, int count) noexcept;
        void setStepMicrotiming (int track, int step, int percent) noexcept;
        void setStepPitchOffset (int track, int step, int semitones) noexcept;
        void setStepGate (int track, int step, float fraction) noexcept;
        void setStepCcValue (int track, int step, int value) noexcept;
        void setStepCondition (int track, int step, int everyLoops) noexcept;

        void clear() noexcept;
        void generate (const PatternGeneratorSettings& settings);

    private:
        std::array<std::array<PatternEvent, maxSteps>, trackCount> events;
    };
}
