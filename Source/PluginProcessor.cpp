#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "dsp/Helpers.h"

namespace
{
    using fracture::fastSaturate;
    using fracture::decibelsToGain;
    using fracture::nextHash;
    using fracture::quantizeScale;
    using fracture::trackParamId;
}


FractureAudioProcessor::FractureAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "FRACTURE_STATE", fracture::createParameterLayout())
{
    tempoParameter = parameters.getRawParameterValue ("tempo");
    tempoSyncParameter = parameters.getRawParameterValue ("tempoSync");
    dawSyncParameter = parameters.getRawParameterValue ("dawSync");
    swingParameter = parameters.getRawParameterValue ("swing");
    densityParameter = parameters.getRawParameterValue ("density");
    variationParameter = parameters.getRawParameterValue ("variation");
    seedParameter = parameters.getRawParameterValue ("seed");
    styleParameter = parameters.getRawParameterValue ("style");
    playParameter = parameters.getRawParameterValue ("play");
    midiOutParameter = parameters.getRawParameterValue ("midiOut");
    patternModeParameter = parameters.getRawParameterValue ("patternMode");
    midiTransposeParameter = parameters.getRawParameterValue ("midiTranspose");
    midiRootParameter = parameters.getRawParameterValue ("midiRoot");
    midiScaleParameter = parameters.getRawParameterValue ("midiScale");
    humaniseParameter = parameters.getRawParameterValue ("humanise");
    midiCcNumberParameter = parameters.getRawParameterValue ("midiCcNumber");
    driveParameter = parameters.getRawParameterValue ("drive");
    driveMixParameter = parameters.getRawParameterValue ("driveMix");
    driveToneParameter = parameters.getRawParameterValue ("driveTone");
    driveModeParameter = parameters.getRawParameterValue ("driveMode");
    punchParameter = parameters.getRawParameterValue ("punch");
    punchThresholdParameter = parameters.getRawParameterValue ("punchThreshold");
    punchAttackParameter = parameters.getRawParameterValue ("punchAttack");
    punchReleaseParameter = parameters.getRawParameterValue ("punchRelease");
    crushParameter = parameters.getRawParameterValue ("crush");
    crushBitsParameter = parameters.getRawParameterValue ("crushBits");
    crushRateParameter = parameters.getRawParameterValue ("crushRate");
    masterParameter = parameters.getRawParameterValue ("master");
    limiterCeilingParameter = parameters.getRawParameterValue ("ceiling");
    limiterReleaseParameter = parameters.getRawParameterValue ("limiterRelease");
    reverbParameter = parameters.getRawParameterValue ("reverb");
    reverbSizeParameter = parameters.getRawParameterValue ("reverbSize");
    reverbDampingParameter = parameters.getRawParameterValue ("reverbDamping");
    reverbWidthParameter = parameters.getRawParameterValue ("reverbWidth");
    delayParameter = parameters.getRawParameterValue ("delay");
    delayFeedbackParameter = parameters.getRawParameterValue ("delayFeedback");
    delayToneParameter = parameters.getRawParameterValue ("delayTone");
    delayWidthParameter = parameters.getRawParameterValue ("delayWidth");
    delayDivisionParameter = parameters.getRawParameterValue ("delayDivision");

    for (int track = 0; track < trackCount; ++track)
    {
        engineParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "engine"));
        lengthParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "length"));
        rateParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "rate"));
        levelParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "level"));
        panParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "pan"));
        pitchParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "pitch"));
        decayParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "decay"));
        waveformParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "waveform"));
        fmParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "fm"));
        noiseParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "noise"));
        toneParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "tone"));
        oscillator2WaveformParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "osc2Waveform"));
        oscillator1LevelParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "osc1Level"));
        oscillator2LevelParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "osc2Level"));
        oscillator2TuneParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "osc2Tune"));
        fmRatioParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "fmRatio"));
        filterResonanceParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "filterResonance"));
        filterTypeParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "filterType"));
        attackParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "attack"));
        sustainParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "sustain"));
        releaseParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "release"));
        muteParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "mute"));
        midiNoteParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "midiNote"));
        midiChannelParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "midiChannel"));
        euclideanHitsParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "euclidHits"));
        euclideanRotationParameters[static_cast<size_t> (track)] = parameters.getRawParameterValue (trackParamId (track, "euclidRotation"));
        playheadSteps[static_cast<size_t> (track)].store (-1);
    }
    generatePattern();
}

void FractureAudioProcessor::prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock)
{
    const auto safeSampleRate = juce::jmax (1.0, sampleRate);
    delayLine.setMaximumDelayInSamples (juce::roundToInt (safeSampleRate * 4.0));
    delayLine.prepare ({ safeSampleRate, static_cast<uint32_t> (juce::jmax (1, maximumExpectedSamplesPerBlock)), 2 });
    delayLine.reset();
    masterReverb.setSampleRate (safeSampleRate);
    masterReverb.reset();
    resetSequencerRuntime();
    internalPpq = 0.0;
    compressorEnvelope = 0.0;
    limiterGain = 1.0f;
    crushCounter = 0;
    driveFilterLeft = driveFilterRight = 0.0f;
    delayFilterLeft = delayFilterRight = 0.0f;
    hostWasPlaying = false;
    hostTempoActive.store (false);
    hostTransportActive.store (false);
    delayWasActive = false;
    reverbWasActive = false;
}

void FractureAudioProcessor::releaseResources() {}

bool FractureAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
}

float FractureAudioProcessor::rateFromChoice (int choice) noexcept
{
    constexpr std::array<float, 5> factors { 0.5f, 0.75f, 1.0f, 1.5f, 2.0f };
    return factors[static_cast<size_t> (juce::jlimit (0, 4, choice))];
}

uint32_t FractureAudioProcessor::hashEvent (uint32_t seed, int track, int64_t loop, int64_t ordinal) noexcept
{
    auto value = seed ^ (static_cast<uint32_t> (track + 1) * 0x9e3779b9u);
    value ^= static_cast<uint32_t> (loop) * 0x85ebca6bu;
    value ^= static_cast<uint32_t> (ordinal) * 0xc2b2ae35u;
    return nextHash (value);
}

void FractureAudioProcessor::resetSequencerRuntime() noexcept
{
    for (auto& state : runtime)
        state = TrackRuntime {};

    for (auto& step : playheadSteps)
        step.store (-1);
}

int FractureAudioProcessor::getPlayheadStep (int track) const noexcept
{
    if (track < 0 || track >= trackCount)
        return -1;
    return playheadSteps[static_cast<size_t> (track)].load();
}

void FractureAudioProcessor::panic() noexcept
{
    panicRequested.store (true);
}

void FractureAudioProcessor::clearPanic() noexcept
{
    panicResumeRequested.store (true);
}

void FractureAudioProcessor::triggerTrack (int track, float velocity, double sampleRate, float panOffset, float gateSeconds) noexcept
{
    const auto t = static_cast<size_t> (track);
    if (track < 0 || track >= trackCount || muteParameters[t]->load() >= 0.5f)
        return;

    runtime[t].eventPan = juce::jlimit (-1.0f, 1.0f, panOffset);

    const auto engine = juce::jlimit (0, 15, juce::roundToInt (engineParameters[t]->load()));
    const auto pitch = pitchParameters[t]->load();
    const auto decay = decayParameters[t]->load();
    const auto punch = punchParameter->load() / 100.0f;
    const auto gain = decibelsToGain (levelParameters[t]->load());
    const auto seed = hashEvent (static_cast<uint32_t> (seedParameter->load()), track,
                                 runtime[t].lastLoop, runtime[t].lastOrdinal);
    voices[t].trigger (engine, juce::roundToInt (waveformParameters[t]->load()), fmParameters[t]->load(),
                       noiseParameters[t]->load(), toneParameters[t]->load(),
                       juce::roundToInt (oscillator2WaveformParameters[t]->load()), oscillator1LevelParameters[t]->load(),
                       oscillator2LevelParameters[t]->load(), oscillator2TuneParameters[t]->load(), fmRatioParameters[t]->load(),
                       filterResonanceParameters[t]->load(), juce::roundToInt (filterTypeParameters[t]->load()),
                       attackParameters[t]->load(), velocity * gain,
                       pitch, decay, punch,
                       sustainParameters[t]->load(), releaseParameters[t]->load(), gateSeconds,
                       sampleRate, seed);
}

void FractureAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const auto sampleRate = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;
    const auto numSamples = buffer.getNumSamples();
    const auto channelCount = buffer.getNumChannels();
    if (channelCount <= 0)
        return;

    for (int channel = 0; channel < channelCount; ++channel)
        buffer.clear (channel, 0, numSamples);

    juce::MidiBuffer generatedMidi;
    const auto flushMidiNoteOffs = [this, &generatedMidi] (int samplePosition)
    {
        for (auto& noteOff : pendingMidiNoteOffs)
        {
            if (noteOff.pending)
            {
                generatedMidi.addEvent (juce::MidiMessage::noteOff (noteOff.channel, noteOff.note), samplePosition);
                noteOff.pending = false;
            }
        }
    };

    double bpm = juce::jlimit (60.0, 200.0, static_cast<double> (tempoParameter->load()));
    bool hostPlaying = false;
    bool hostTransportPlaying = false;
    bool hostTempoAvailable = false;
    double hostPpq = 0.0;
    double hostBpm = bpm;
    if (auto* hostPlayHead = getPlayHead())
    {
        if (const auto position = hostPlayHead->getPosition())
        {
            if (const auto positionBpm = position->getBpm())
            {
                hostBpm = juce::jlimit (20.0, 400.0, *positionBpm);
                hostTempoAvailable = true;
            }
            if (position->getIsPlaying())
            {
                if (const auto ppq = position->getPpqPosition())
                {
                    hostTransportPlaying = true;
                    hostPpq = *ppq;
                }
            }
        }
    }
    const auto tempoSync = tempoSyncParameter->load() >= 0.5f;
    const auto dawSync = dawSyncParameter->load() >= 0.5f;
    const auto useHostTempo = hostTempoAvailable && (tempoSync || (dawSync && hostTransportPlaying));
    if (useHostTempo)
        bpm = hostBpm;
    hostPlaying = dawSync && hostTransportPlaying;
    hostTempoActive.store (useHostTempo);
    hostTransportActive.store (hostPlaying);
    if (hostPlaying != hostWasPlaying)
    {
        flushMidiNoteOffs (0);
        resetSequencerRuntime();
        if (! hostPlaying)
            internalPpq = 0.0;
        hostWasPlaying = hostPlaying;
    }
    effectiveTempo.store (bpm);

    const bool internalPlaying = playParameter->load() >= 0.5f;
    if (panicRequested.exchange (false))
    {
        flushMidiNoteOffs (0);
        for (int channel = 1; channel <= 16; ++channel)
        {
            generatedMidi.addEvent (juce::MidiMessage::controllerEvent (channel, 120, 0), 0);
            generatedMidi.addEvent (juce::MidiMessage::controllerEvent (channel, 123, 0), 0);
        }
        panicMuted.store (true);
        for (auto& voice : voices)
            voice.active = false;
        resetSequencerRuntime();
        internalPpq = 0.0;
        delayLine.reset();
        masterReverb.reset();
        driveFilterLeft = driveFilterRight = 0.0f;
        delayFilterLeft = delayFilterRight = 0.0f;
    }
    if (panicResumeRequested.exchange (false))
    {
        panicMuted.store (false);
        resetSequencerRuntime();
        internalPpq = 0.0;
    }
    if (panicMuted.load() && ! hostPlaying && ! internalPlaying)
    {
        panicMuted.store (false);
        resetSequencerRuntime();
    }

    if (internalPlaying && ! internalWasPlaying && ! hostPlaying)
    {
        flushMidiNoteOffs (0);
        internalPpq = 0.0;
        resetSequencerRuntime();
    }
    if (! internalPlaying && internalWasPlaying && ! hostPlaying)
    {
        flushMidiNoteOffs (0);
        internalPpq = 0.0;
        resetSequencerRuntime();
    }
    internalWasPlaying = internalPlaying;

    const bool playing = ! panicMuted.load() && (hostPlaying || internalPlaying);

    if (! playing)
        for (auto& step : playheadSteps)
            step.store (-1);

    const auto ppqAtBlockStart = hostPlaying ? hostPpq : internalPpq;
    const auto ppqPerSample = bpm / (60.0 * sampleRate);
    const auto swing = swingParameter->load();
    const auto seed = static_cast<uint32_t> (seedParameter->load());
    const auto humanise = juce::jlimit (0.0f, 1.0f, humaniseParameter->load() / 100.0f);
    const auto midiOut = midiOutParameter->load() >= 0.5f;
    const auto midiTranspose = juce::roundToInt (midiTransposeParameter->load());
    const auto midiRoot = juce::jlimit (0, 11, juce::roundToInt (midiRootParameter->load()));
    const auto midiScale = juce::jlimit (0, 7, juce::roundToInt (midiScaleParameter->load()));
    const auto midiCcNumber = juce::jlimit (1, 127, juce::roundToInt (midiCcNumberParameter->load()));
    const auto punch = punchParameter->load() / 100.0f;
    const auto drive = driveParameter->load() / 100.0f;
    const auto driveMix = driveMixParameter->load() / 100.0f;
    const auto driveCutoff = 900.0f + 15100.0f * std::pow (driveToneParameter->load() / 100.0f, 2.0f);
    const auto driveFilterCoefficient = static_cast<float> (1.0 - std::exp (-juce::MathConstants<double>::twoPi * driveCutoff / sampleRate));
    const auto driveMode = juce::jlimit (0, 2, juce::roundToInt (driveModeParameter->load()));
    const auto driveAmount = 1.0f + drive * 7.0f;
    const auto driveNormaliser = fastSaturate (driveAmount);
    const auto punchThreshold = decibelsToGain (punchThresholdParameter->load());
    const auto punchAttackCoefficient = static_cast<float> (std::exp (-1.0 / (0.001 * punchAttackParameter->load() * sampleRate)));
    const auto punchReleaseCoefficient = static_cast<float> (std::exp (-1.0 / (0.001 * punchReleaseParameter->load() * sampleRate)));
    const auto crush = crushParameter->load() / 100.0f;
    const auto crushHoldEvery = juce::jlimit (1, 16, juce::roundToInt (crushRateParameter->load()));
    const auto crushLevels = std::exp2 (juce::jlimit (4.0f, 16.0f, crushBitsParameter->load()) - 1.0f) - 1.0f;
    const auto masterGain = decibelsToGain (masterParameter->load());
    const auto limiterCeiling = decibelsToGain (limiterCeilingParameter->load());
    const auto limiterRelease = static_cast<float> (std::exp (-1.0 / (0.001 * limiterReleaseParameter->load() * sampleRate)));
    const auto reverbWet = juce::jlimit (0.0f, 1.0f, reverbParameter->load() / 100.0f);
    const auto reverbSize = juce::jlimit (0.1f, 0.98f, reverbSizeParameter->load() / 100.0f);
    const auto reverbDamping = juce::jlimit (0.0f, 1.0f, reverbDampingParameter->load() / 100.0f);
    const auto reverbWidth = juce::jlimit (0.0f, 1.0f, reverbWidthParameter->load() / 100.0f);
    const auto delayWet = juce::jlimit (0.0f, 1.0f, delayParameter->load() / 100.0f);
    const auto delayFeedback = juce::jlimit (0.0f, 0.88f, delayFeedbackParameter->load() / 100.0f);
    const auto delayWidth = juce::jlimit (0.0f, 1.0f, delayWidthParameter->load() / 100.0f);
    const auto delayCutoff = 500.0f + 17500.0f * std::pow (delayToneParameter->load() / 100.0f, 2.0f);
    const auto delayFilterCoefficient = static_cast<float> (1.0 - std::exp (-juce::MathConstants<double>::twoPi * delayCutoff / sampleRate));
    constexpr std::array<double, 5> delayBeats { 0.5, 1.0, 0.75, 2.0, 4.0 };
    const auto delayChoice = juce::jlimit (0, 4, juce::roundToInt (delayDivisionParameter->load()));
    const auto requestedDelaySamples = sampleRate * (60.0 / bpm) * delayBeats[static_cast<size_t> (delayChoice)];
    const auto delaySamples = static_cast<float> (juce::jlimit (1.0, sampleRate * 4.0, requestedDelaySamples));
    const auto delayActive = delayWet > 0.001f;
    if (delayActive)
        delayLine.setDelay (juce::jmin (delaySamples, static_cast<float> (delayLine.getMaximumDelayInSamples())));
    else if (delayWasActive)
    {
        delayLine.reset();
        delayFilterLeft = delayFilterRight = 0.0f;
    }
    delayWasActive = delayActive;
    std::array<double, trackCount> trackSubdivisions {};
    std::array<int, trackCount> trackLengths {};
    std::array<int, trackCount> trackMidiNotes {};
    std::array<int, trackCount> trackMidiChannels {};
    std::array<float, trackCount> panLeftGains {};
    std::array<float, trackCount> panRightGains {};
    for (int track = 0; track < trackCount; ++track)
    {
        const auto t = static_cast<size_t> (track);
        trackSubdivisions[t] = 4.0 * static_cast<double> (rateFromChoice (juce::roundToInt (rateParameters[t]->load())));
        trackLengths[t] = juce::jlimit (1, maxSteps, juce::roundToInt (lengthParameters[t]->load()));
        trackMidiNotes[t] = juce::jlimit (0, 127, juce::roundToInt (midiNoteParameters[t]->load()));
        trackMidiChannels[t] = juce::jlimit (1, 16, juce::roundToInt (midiChannelParameters[t]->load()) + 1);
        const auto pan = juce::jlimit (-1.0f, 1.0f, panParameters[t]->load() + runtime[t].eventPan);
        panLeftGains[t] = std::sqrt (0.5f * (1.0f - pan));
        panRightGains[t] = std::sqrt (0.5f * (1.0f + pan));
    }

    auto midiIterator = midiMessages.begin();
    const auto midiEnd = midiMessages.end();
    bool hasMidi = midiIterator != midiEnd;
    juce::MidiMessage midiMessage = hasMidi ? (*midiIterator).getMessage() : juce::MidiMessage();
    int midiSample = hasMidi ? (*midiIterator).samplePosition : -1;

    auto* left = buffer.getWritePointer (0);
    auto* right = channelCount > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int sample = 0; sample < numSamples; ++sample)
    {
        const auto ppq = ppqAtBlockStart + static_cast<double> (sample) * ppqPerSample;
        for (auto& noteOff : pendingMidiNoteOffs)
            if (noteOff.pending && ppq + ppqPerSample * 0.5 >= noteOff.ppq)
            {
                generatedMidi.addEvent (juce::MidiMessage::noteOff (noteOff.channel, noteOff.note), sample);
                noteOff.pending = false;
            }
        while (hasMidi && midiSample <= sample)
        {
            if (midiMessage.isNoteOn (true) && ! panicMuted.load())
            {
                const auto note = midiMessage.getNoteNumber();
                for (int track = 0; track < trackCount; ++track)
                    if (note == trackMidiNotes[static_cast<size_t> (track)])
                        triggerTrack (track, midiMessage.getFloatVelocity(), sampleRate, 0.0f, 0.0f);
            }
            ++midiIterator;
            hasMidi = midiIterator != midiEnd;

            if (hasMidi)
            {
                midiMessage = (*midiIterator).getMessage();
                midiSample = (*midiIterator).samplePosition;
            }
        }

        if (playing)
        {
            for (int track = 0; track < trackCount; ++track)
            {
                const auto t = static_cast<size_t> (track);
                auto& state = runtime[t];
                const auto subdivision = trackSubdivisions[t];
                const auto floatingOrdinal = juce::jmax (0.0, ppq) * subdivision;
                const auto ordinal = static_cast<int64_t> (std::floor (floatingOrdinal + 1.0e-8));
                const auto length = trackLengths[t];
                const auto cycleIndex = ordinal / length;

                if (ordinal != state.lastOrdinal || cycleIndex != state.lastLoop)
                {
                    state.lastOrdinal = ordinal;
                    state.lastLoop = cycleIndex;
                    const auto step = static_cast<int> (ordinal % length);
                    playheadSteps[t].store (step);
                    const auto velocity = getStepVelocity (track, step);
                    const auto probability = getStepProbability (track, step);
                    const auto hash = hashEvent (seed, track, cycleIndex, step);
                    const auto roll = static_cast<float> (hash & 0x00ffffffu) / 16777215.0f;
                    const auto conditionEvery = getStepCondition (track, step);

                    if (velocity > 0.001f && roll <= probability && cycleIndex % conditionEvery == 0)
                    {
                        const auto interval = 1.0 / subdivision;
                        const auto swingOffset = (ordinal % 2 == 1 ? swing * 0.34 : 0.0) * interval;
                        const auto randomTiming = static_cast<float> ((hash >> 8) & 0x00ffffffu) / 16777215.0f;
                        const auto humanTiming = (static_cast<double> (randomTiming) - 0.5) * 0.20 * static_cast<double> (humanise);
                        const auto micro = static_cast<double> (getStepMicrotiming (track, step)) / 100.0 + humanTiming;
                        const auto offset = (swingOffset + micro * interval);
                        state.pendingTime = static_cast<double> (ordinal) * interval + offset;
                        if (state.pendingTime < ppq)
                            state.pendingTime = ppq;
                        const auto ratchets = getStepRatchets (track, step);
                        state.ratchetsRemaining = ratchets;
                        state.ratchetInterval = interval / static_cast<double> (ratchets);
                        const auto randomVelocity = static_cast<float> ((hash >> 1) & 0x00ffffffu) / 16777215.0f;
                        state.pendingVelocity = juce::jlimit (0.0f, 1.0f,
                            velocity * (1.0f + (randomVelocity - 0.5f) * 0.36f * humanise));
                        state.pendingGate = getStepGate (track, step);
                        state.pendingPan = getStepPan (track, step);
                        state.pendingPitch = getStepPitchOffset (track, step);
                        state.pendingCcValue = getStepCcValue (track, step);
                        state.pendingChannel = trackMidiChannels[t];
                        state.pendingNote = trackMidiNotes[t];
                        state.pendingGateSeconds = static_cast<float> (state.ratchetInterval * state.pendingGate * 60.0 / bpm);
                        state.pending = true;
                    }
                    else
                    {
                        state.pending = false;
                        state.ratchetsRemaining = 0;
                    }
                }

                if (state.pending && ppq + ppqPerSample * 0.5 >= state.pendingTime)
                {
                    triggerTrack (track, state.pendingVelocity, sampleRate, state.pendingPan, state.pendingGateSeconds);
                    if (midiOut && muteParameters[t]->load() < 0.5f)
                    {
                        auto& noteOff = pendingMidiNoteOffs[t];
                        if (noteOff.pending)
                        {
                            generatedMidi.addEvent (juce::MidiMessage::noteOff (noteOff.channel, noteOff.note), sample);
                            noteOff.pending = false;
                        }
                        const auto note = quantizeScale (state.pendingNote + midiTranspose + state.pendingPitch, midiRoot, midiScale);
                        const auto channel = state.pendingChannel;
                        generatedMidi.addEvent (juce::MidiMessage::noteOn (channel, note, state.pendingVelocity), sample);
                        if (std::abs (state.pendingPan) > 0.001f)
                            generatedMidi.addEvent (juce::MidiMessage::controllerEvent (
                                channel, 10, juce::jlimit (0, 127, juce::roundToInt (64.0f + 63.0f * state.pendingPan))), sample);
                        if (state.pendingCcValue >= 0)
                            generatedMidi.addEvent (juce::MidiMessage::controllerEvent (channel, midiCcNumber, state.pendingCcValue), sample);
                        noteOff.ppq = ppq + state.ratchetInterval * static_cast<double> (juce::jlimit (0.05f, 1.0f, state.pendingGate));
                        noteOff.note = note;
                        noteOff.channel = channel;
                        noteOff.pending = true;
                    }
                    --state.ratchetsRemaining;
                    if (state.ratchetsRemaining > 0)
                        state.pendingTime += state.ratchetInterval;
                    else
                        state.pending = false;
                }
            }
        }

        float mixLeft = 0.0f;
        float mixRight = 0.0f;
        for (int track = 0; track < trackCount; ++track)
        {
            const auto t = static_cast<size_t> (track);
            auto value = voices[t].render();
            mixLeft += value * panLeftGains[t];
            mixRight += value * panRightGains[t];
        }

        const auto monoLevel = 0.5 * (std::abs (mixLeft) + std::abs (mixRight));
        const auto detectorCoefficient = monoLevel > compressorEnvelope ? punchAttackCoefficient : punchReleaseCoefficient;
        compressorEnvelope = monoLevel + detectorCoefficient * (compressorEnvelope - monoLevel);
        const auto reduction = compressorEnvelope > punchThreshold
            ? static_cast<float> (std::sqrt (punchThreshold / juce::jmax (compressorEnvelope, 1.0e-5))) : 1.0f;
        const auto compression = 1.0f - punch * (1.0f - reduction);
        mixLeft *= compression;
        mixRight *= compression;

        if (drive > 0.001f)
        {
            driveFilterLeft += driveFilterCoefficient * (mixLeft - driveFilterLeft);
            driveFilterRight += driveFilterCoefficient * (mixRight - driveFilterRight);
            const auto shape = [driveMode] (float input) noexcept
            {
                if (driveMode == 1)
                    return fastSaturate (input + 0.18f * input * std::abs (input));
                if (driveMode == 2)
                    return juce::jlimit (-0.78f, 0.78f, input);
                return fastSaturate (input);
            };
            const auto drivenLeft = shape (driveFilterLeft * driveAmount) / driveNormaliser;
            const auto drivenRight = shape (driveFilterRight * driveAmount) / driveNormaliser;
            mixLeft += (drivenLeft - mixLeft) * driveMix;
            mixRight += (drivenRight - mixRight) * driveMix;
        }

        if (crush > 0.001f)
        {
            if (crushCounter == 0)
            {
                crushHeldLeft = std::round (mixLeft * crushLevels) / crushLevels;
                crushHeldRight = std::round (mixRight * crushLevels) / crushLevels;
            }
            mixLeft += (crushHeldLeft - mixLeft) * crush;
            mixRight += (crushHeldRight - mixRight) * crush;
            crushCounter = (crushCounter + 1) % crushHoldEvery;
        }
        else
        {
            crushCounter = 0;
        }

        mixLeft *= masterGain;
        mixRight *= masterGain;
        if (delayActive)
        {
            const auto echoLeft = delayLine.popSample (0);
            const auto echoRight = delayLine.popSample (1);
            delayFilterLeft += delayFilterCoefficient * (echoLeft - delayFilterLeft);
            delayFilterRight += delayFilterCoefficient * (echoRight - delayFilterRight);
            const auto feedbackLeft = delayFilterLeft * (1.0f - delayWidth) + delayFilterRight * delayWidth;
            const auto feedbackRight = delayFilterRight * (1.0f - delayWidth) + delayFilterLeft * delayWidth;
            delayLine.pushSample (0, mixLeft + feedbackLeft * delayFeedback);
            delayLine.pushSample (1, mixRight + feedbackRight * delayFeedback);
            const auto wetLeft = echoLeft * (1.0f - delayWidth * 0.5f) + echoRight * delayWidth * 0.5f;
            const auto wetRight = echoRight * (1.0f - delayWidth * 0.5f) + echoLeft * delayWidth * 0.5f;
            mixLeft = mixLeft * (1.0f - delayWet) + wetLeft * delayWet;
            mixRight = mixRight * (1.0f - delayWet) + wetRight * delayWet;
        }
        left[sample] = mixLeft;
        if (right != nullptr)
            right[sample] = mixRight;
    }

    if (reverbWet > 0.001f)
    {
        auto reverbParameters = masterReverb.getParameters();
        reverbParameters.roomSize = reverbSize;
        reverbParameters.damping = reverbDamping;
        reverbParameters.wetLevel = reverbWet;
        reverbParameters.dryLevel = 1.0f - reverbWet;
        reverbParameters.width = reverbWidth;
        reverbParameters.freezeMode = 0.0f;
        masterReverb.setParameters (reverbParameters);
        if (right != nullptr)
            masterReverb.processStereo (left, right, numSamples);
        else
            masterReverb.processMono (left, numSamples);
        reverbWasActive = true;
    }
    else if (reverbWasActive)
    {
        masterReverb.reset();
        reverbWasActive = false;
    }

    for (int sample = 0; sample < numSamples; ++sample)
    {
        const auto peak = right != nullptr ? juce::jmax (std::abs (left[sample]), std::abs (right[sample]))
                                           : std::abs (left[sample]);
        const auto targetGain = peak > limiterCeiling ? limiterCeiling / juce::jmax (peak, 1.0e-8f) : 1.0f;
        if (targetGain < limiterGain)
            limiterGain = targetGain;
        else
            limiterGain += (targetGain - limiterGain) * limiterRelease;
        left[sample] *= limiterGain;
        if (right != nullptr)
            right[sample] *= limiterGain;
    }

    if (internalPlaying && ! hostPlaying && ! panicMuted.load())
        internalPpq += static_cast<double> (numSamples) * ppqPerSample;

    midiMessages.clear();
    for (const auto metadata : generatedMidi)
        midiMessages.addEvent (metadata.getMessage(), metadata.samplePosition);
}

bool FractureAudioProcessor::renderPatternToWav (const juce::File& destination, int bars, double sampleRate,
                                                  const juce::MemoryBlock& stateSnapshot, double tempoSnapshot,
                                                  juce::String& errorMessage)
{
    bars = juce::jlimit (1, 16, bars);
    sampleRate = juce::jlimit (8000.0, 192000.0, sampleRate);

    auto wavFile = destination.hasFileExtension ("wav") ? destination : destination.withFileExtension ("wav");
    if (! wavFile.getParentDirectory().exists() && ! wavFile.getParentDirectory().createDirectory())
    {
        errorMessage = "Could not create the destination folder.";
        return false;
    }

    FractureAudioProcessor offlineProcessor;
    offlineProcessor.setStateInformation (stateSnapshot.getData(), static_cast<int> (stateSnapshot.getSize()));

    const auto setBooleanParameter = [&offlineProcessor] (const char* parameterId, bool enabled)
    {
        if (auto* parameter = offlineProcessor.parameters.getParameter (parameterId))
            parameter->setValueNotifyingHost (enabled ? 1.0f : 0.0f);
    };
    if (auto* tempo = offlineProcessor.parameters.getParameter ("tempo"))
    {
        const auto renderTempo = juce::jlimit (60.0, 200.0, tempoSnapshot);
        tempo->setValueNotifyingHost (tempo->convertTo0to1 (static_cast<float> (renderTempo)));
    }
    setBooleanParameter ("tempoSync", false);
    setBooleanParameter ("dawSync", false);
    setBooleanParameter ("midiOut", false);
    setBooleanParameter ("play", true);
    offlineProcessor.prepareToPlay (sampleRate, 512);

    const auto bpm = juce::jlimit (60.0, 200.0,
        static_cast<double> (offlineProcessor.parameters.getRawParameterValue ("tempo")->load()));
    const auto musicalDuration = static_cast<double> (bars * 4) * 60.0 / bpm;
    const auto effectTailSeconds = offlineProcessor.getTailLengthSeconds();
    const auto totalSamples = static_cast<int64_t> (std::ceil ((musicalDuration + effectTailSeconds) * sampleRate));

    if (wavFile.existsAsFile() && ! wavFile.deleteFile())
    {
        errorMessage = "Could not replace the existing WAV file.";
        return false;
    }

    juce::WavAudioFormat wavFormat;
    auto outputStream = wavFile.createOutputStream();
    if (outputStream == nullptr)
    {
        errorMessage = "Could not open the destination WAV file for writing.";
        return false;
    }

    std::unique_ptr<juce::AudioFormatWriter> writer (wavFormat.createWriterFor (
        outputStream.release(), sampleRate, 2, 24, {}, 0));
    if (writer == nullptr)
    {
        errorMessage = "Could not create a 24-bit WAV writer.";
        return false;
    }

    juce::AudioBuffer<float> audio (2, 512);
    juce::MidiBuffer midi;
    for (int64_t position = 0; position < totalSamples; position += audio.getNumSamples())
    {
        midi.clear();
        offlineProcessor.processBlock (audio, midi);
        const auto samplesToWrite = static_cast<int> (juce::jmin<int64_t> (audio.getNumSamples(), totalSamples - position));
        if (! writer->writeFromAudioSampleBuffer (audio, 0, samplesToWrite))
        {
            writer.reset();
            wavFile.deleteFile();
            errorMessage = "Writing the WAV file failed.";
            return false;
        }
    }

    writer.reset();
    offlineProcessor.releaseResources();
    errorMessage = "Rendered " + juce::String (bars) + " bars at " + juce::String (sampleRate / 1000.0, 1) + " kHz, 24-bit stereo.";
    return true;
}


bool FractureAudioProcessor::getStepEnabled (int track, int step) const noexcept { return pattern.getStepEnabled (track, step); }
float FractureAudioProcessor::getStepVelocity (int track, int step) const noexcept { return pattern.getStepVelocity (track, step); }
float FractureAudioProcessor::getStepProbability (int track, int step) const noexcept { return pattern.getStepProbability (track, step); }
float FractureAudioProcessor::getStepPan (int track, int step) const noexcept { return pattern.getStepPan (track, step); }
int FractureAudioProcessor::getStepRatchets (int track, int step) const noexcept { return pattern.getStepRatchets (track, step); }
int FractureAudioProcessor::getStepMicrotiming (int track, int step) const noexcept { return pattern.getStepMicrotiming (track, step); }
int FractureAudioProcessor::getStepPitchOffset (int track, int step) const noexcept { return pattern.getStepPitchOffset (track, step); }
float FractureAudioProcessor::getStepGate (int track, int step) const noexcept { return pattern.getStepGate (track, step); }
int FractureAudioProcessor::getStepCcValue (int track, int step) const noexcept { return pattern.getStepCcValue (track, step); }
int FractureAudioProcessor::getStepCondition (int track, int step) const noexcept { return pattern.getStepCondition (track, step); }

void FractureAudioProcessor::setStepEnabled (int track, int step, bool enabled) noexcept { pattern.setStepEnabled (track, step, enabled); }
void FractureAudioProcessor::setStepVelocity (int track, int step, float value) noexcept { pattern.setStepVelocity (track, step, value); }
void FractureAudioProcessor::setStepProbability (int track, int step, float value) noexcept { pattern.setStepProbability (track, step, value); }
void FractureAudioProcessor::setStepPan (int track, int step, float value) noexcept { pattern.setStepPan (track, step, value); }
void FractureAudioProcessor::setStepRatchets (int track, int step, int count) noexcept { pattern.setStepRatchets (track, step, count); }
void FractureAudioProcessor::setStepMicrotiming (int track, int step, int percent) noexcept { pattern.setStepMicrotiming (track, step, percent); }
void FractureAudioProcessor::setStepPitchOffset (int track, int step, int semitones) noexcept { pattern.setStepPitchOffset (track, step, semitones); }
void FractureAudioProcessor::setStepGate (int track, int step, float fraction) noexcept { pattern.setStepGate (track, step, fraction); }
void FractureAudioProcessor::setStepCcValue (int track, int step, int value) noexcept { pattern.setStepCcValue (track, step, value); }
void FractureAudioProcessor::setStepCondition (int track, int step, int everyLoops) noexcept { pattern.setStepCondition (track, step, everyLoops); }

void FractureAudioProcessor::generatePattern (bool mutate)
{
    fracture::PatternGeneratorSettings settings;
    settings.seed = juce::roundToInt (seedParameter->load());
    settings.style = juce::roundToInt (styleParameter->load());
    settings.density = densityParameter->load();
    settings.variation = variationParameter->load();
    settings.mutate = mutate;
    settings.euclidean = patternModeParameter->load() >= 0.5f;

    for (int track = 0; track < trackCount; ++track)
    {
        const auto t = static_cast<size_t> (track);
        settings.lengths[t] = juce::roundToInt (lengthParameters[t]->load());
        settings.euclideanHits[t] = juce::roundToInt (euclideanHitsParameters[t]->load());
        settings.euclideanRotations[t] = juce::roundToInt (euclideanRotationParameters[t]->load());
    }

    pattern.generate (settings);
}


void FractureAudioProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = parameters.copyState();
    juce::ValueTree sequenceData { "SEQUENCER" };
    for (int track = 0; track < trackCount; ++track)
    {
        juce::ValueTree trackData { "TRACK" };
        for (int step = 0; step < maxSteps; ++step)
        {
            const auto velocity = getStepVelocity (track, step);
            if (velocity <= 0.001f)
                continue;
            juce::ValueTree eventData { "STEP" };
            eventData.setProperty ("index", step, nullptr);
            eventData.setProperty ("velocity", velocity, nullptr);
            eventData.setProperty ("probability", getStepProbability (track, step), nullptr);
            eventData.setProperty ("pan", getStepPan (track, step), nullptr);
            eventData.setProperty ("ratchets", getStepRatchets (track, step), nullptr);
            eventData.setProperty ("micro", getStepMicrotiming (track, step), nullptr);
            eventData.setProperty ("gate", getStepGate (track, step), nullptr);
            eventData.setProperty ("pitch", getStepPitchOffset (track, step), nullptr);
            eventData.setProperty ("cc", getStepCcValue (track, step), nullptr);
            eventData.setProperty ("every", getStepCondition (track, step), nullptr);
            trackData.addChild (eventData, -1, nullptr);
        }
        sequenceData.addChild (trackData, -1, nullptr);
    }
    state.addChild (sequenceData, -1, nullptr);
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destination);
}

void FractureAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid())
        return;

    pattern.clear();

    const auto sequenceData = state.getChildWithName ("SEQUENCER");
    if (sequenceData.isValid())
    {
        for (int track = 0; track < juce::jmin (trackCount, sequenceData.getNumChildren()); ++track)
        {
            const auto trackData = sequenceData.getChild (track);
            for (int eventIndex = 0; eventIndex < trackData.getNumChildren(); ++eventIndex)
            {
                const auto eventData = trackData.getChild (eventIndex);
                const auto step = static_cast<int> (eventData.getProperty ("index", -1));
                if (step < 0 || step >= maxSteps)
                    continue;
                setStepVelocity (track, step, static_cast<float> (eventData.getProperty ("velocity", 0.0f)));
                setStepProbability (track, step, static_cast<float> (eventData.getProperty ("probability", 1.0f)));
                setStepPan (track, step, static_cast<float> (eventData.getProperty ("pan", 0.0f)));
                setStepRatchets (track, step, static_cast<int> (eventData.getProperty ("ratchets", 1)));
                setStepMicrotiming (track, step, static_cast<int> (eventData.getProperty ("micro", 0)));
                setStepGate (track, step, static_cast<float> (eventData.getProperty ("gate", 0.8f)));
                setStepPitchOffset (track, step, static_cast<int> (eventData.getProperty ("pitch", 0)));
                setStepCcValue (track, step, static_cast<int> (eventData.getProperty ("cc", -1)));
                setStepCondition (track, step, static_cast<int> (eventData.getProperty ("every", 1)));
            }
        }
    }

    parameters.replaceState (state);
    resetSequencerRuntime();
}

juce::AudioProcessorEditor* FractureAudioProcessor::createEditor()
{
    return new FractureAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FractureAudioProcessor();
}
