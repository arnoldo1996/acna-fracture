#pragma once

#include <JuceHeader.h>

#include "Parameters.h"
#include "dsp/DrumVoice.h"
#include "dsp/PatternModel.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <limits>

class FractureAudioProcessor final : public juce::AudioProcessor
{
public:
    static constexpr int trackCount = 8;
    static constexpr int maxSteps = 256;

    FractureAudioProcessor();
    ~FractureAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destination) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState parameters;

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
    void generatePattern (bool mutate = false);
    void panic() noexcept;
    void clearPanic() noexcept;
    double getEffectiveTempo() const noexcept { return effectiveTempo.load(); }
    bool isHostTempoActive() const noexcept { return hostTempoActive.load(); }
    bool isHostTransportActive() const noexcept { return hostTransportActive.load(); }
    int getPlayheadStep (int track) const noexcept;
    bool renderPatternToWav (const juce::File& destination, int bars, double sampleRate,
                             const juce::MemoryBlock& stateSnapshot, double tempoSnapshot,
                             juce::String& errorMessage);

private:
    struct TrackRuntime
    {
        int64_t lastOrdinal = std::numeric_limits<int64_t>::min();
        int64_t lastLoop = std::numeric_limits<int64_t>::min();
        double pendingTime = 0.0;
        double ratchetInterval = 0.0;
        float pendingVelocity = 0.0f;
        float pendingGate = 0.8f;
        float pendingPan = 0.0f;
        float eventPan = 0.0f;
        float pendingGateSeconds = 0.0f;
        int pendingPitch = 0;
        int pendingCcValue = -1;
        int pendingChannel = 1;
        int pendingNote = 36;
        int ratchetsRemaining = 0;
        bool pending = false;
    };

    struct MidiNoteOff
    {
        double ppq = 0.0;
        int note = 0;
        int channel = 1;
        bool pending = false;
    };

    static uint32_t hashEvent (uint32_t seed, int track, int64_t loop, int64_t ordinal) noexcept;
    void resetSequencerRuntime() noexcept;
    void triggerTrack (int track, float velocity, double sampleRate, float panOffset, float gateSeconds) noexcept;
    static float rateFromChoice (int choice) noexcept;

    fracture::PatternModel pattern;
    std::array<fracture::DrumVoice, trackCount> voices;
    std::array<std::atomic<int>, trackCount> playheadSteps {};
    std::array<TrackRuntime, trackCount> runtime;
    std::array<MidiNoteOff, trackCount> pendingMidiNoteOffs;
    std::array<std::atomic<float>*, trackCount> engineParameters {};
    std::array<std::atomic<float>*, trackCount> lengthParameters {};
    std::array<std::atomic<float>*, trackCount> rateParameters {};
    std::array<std::atomic<float>*, trackCount> levelParameters {};
    std::array<std::atomic<float>*, trackCount> panParameters {};
    std::array<std::atomic<float>*, trackCount> pitchParameters {};
    std::array<std::atomic<float>*, trackCount> decayParameters {};
    std::array<std::atomic<float>*, trackCount> waveformParameters {};
    std::array<std::atomic<float>*, trackCount> fmParameters {};
    std::array<std::atomic<float>*, trackCount> noiseParameters {};
    std::array<std::atomic<float>*, trackCount> toneParameters {};
    std::array<std::atomic<float>*, trackCount> oscillator2WaveformParameters {};
    std::array<std::atomic<float>*, trackCount> oscillator1LevelParameters {};
    std::array<std::atomic<float>*, trackCount> oscillator2LevelParameters {};
    std::array<std::atomic<float>*, trackCount> oscillator2TuneParameters {};
    std::array<std::atomic<float>*, trackCount> fmRatioParameters {};
    std::array<std::atomic<float>*, trackCount> filterResonanceParameters {};
    std::array<std::atomic<float>*, trackCount> filterTypeParameters {};
    std::array<std::atomic<float>*, trackCount> attackParameters {};
    std::array<std::atomic<float>*, trackCount> sustainParameters {};
    std::array<std::atomic<float>*, trackCount> releaseParameters {};
    std::array<std::atomic<float>*, trackCount> muteParameters {};
    std::array<std::atomic<float>*, trackCount> midiNoteParameters {};
    std::array<std::atomic<float>*, trackCount> midiChannelParameters {};
    std::array<std::atomic<float>*, trackCount> euclideanHitsParameters {};
    std::array<std::atomic<float>*, trackCount> euclideanRotationParameters {};

    std::atomic<float>* tempoParameter = nullptr;
    std::atomic<float>* tempoSyncParameter = nullptr;
    std::atomic<float>* dawSyncParameter = nullptr;
    std::atomic<float>* swingParameter = nullptr;
    std::atomic<float>* densityParameter = nullptr;
    std::atomic<float>* variationParameter = nullptr;
    std::atomic<float>* seedParameter = nullptr;
    std::atomic<float>* styleParameter = nullptr;
    std::atomic<float>* playParameter = nullptr;
    std::atomic<float>* midiOutParameter = nullptr;
    std::atomic<float>* patternModeParameter = nullptr;
    std::atomic<float>* midiTransposeParameter = nullptr;
    std::atomic<float>* midiRootParameter = nullptr;
    std::atomic<float>* midiScaleParameter = nullptr;
    std::atomic<float>* humaniseParameter = nullptr;
    std::atomic<float>* midiCcNumberParameter = nullptr;
    std::atomic<float>* driveParameter = nullptr;
    std::atomic<float>* driveMixParameter = nullptr;
    std::atomic<float>* driveToneParameter = nullptr;
    std::atomic<float>* driveModeParameter = nullptr;
    std::atomic<float>* punchParameter = nullptr;
    std::atomic<float>* punchThresholdParameter = nullptr;
    std::atomic<float>* punchAttackParameter = nullptr;
    std::atomic<float>* punchReleaseParameter = nullptr;
    std::atomic<float>* crushParameter = nullptr;
    std::atomic<float>* crushBitsParameter = nullptr;
    std::atomic<float>* crushRateParameter = nullptr;
    std::atomic<float>* masterParameter = nullptr;
    std::atomic<float>* limiterCeilingParameter = nullptr;
    std::atomic<float>* limiterReleaseParameter = nullptr;
    std::atomic<float>* reverbParameter = nullptr;
    std::atomic<float>* reverbSizeParameter = nullptr;
    std::atomic<float>* reverbDampingParameter = nullptr;
    std::atomic<float>* reverbWidthParameter = nullptr;
    std::atomic<float>* delayParameter = nullptr;
    std::atomic<float>* delayFeedbackParameter = nullptr;
    std::atomic<float>* delayToneParameter = nullptr;
    std::atomic<float>* delayWidthParameter = nullptr;
    std::atomic<float>* delayDivisionParameter = nullptr;

    std::atomic<double> effectiveTempo { 142.0 };
    std::atomic<bool> hostTempoActive { false };
    std::atomic<bool> hostTransportActive { false };
    using StereoDelay = juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear>;
    StereoDelay delayLine { 44100 };
    juce::Reverb masterReverb;
    double internalPpq = 0.0;
    double compressorEnvelope = 0.0;
    float limiterGain = 1.0f;
    float crushHeldLeft = 0.0f;
    float crushHeldRight = 0.0f;
    int crushCounter = 0;
    float driveFilterLeft = 0.0f;
    float driveFilterRight = 0.0f;
    float delayFilterLeft = 0.0f;
    float delayFilterRight = 0.0f;
    bool internalWasPlaying = false;
    bool hostWasPlaying = false;
    bool delayWasActive = false;
    bool reverbWasActive = false;
    std::atomic<bool> panicRequested { false };
    std::atomic<bool> panicMuted { false };
    std::atomic<bool> panicResumeRequested { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractureAudioProcessor)
};
