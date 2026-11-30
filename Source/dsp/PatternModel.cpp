#include "PatternModel.h"

namespace fracture
{
bool PatternModel::getStepEnabled (int track, int step) const noexcept
{
    if (track < 0 || track >= trackCount || step < 0 || step >= maxSteps)
        return false;
    return events[static_cast<size_t> (track)][static_cast<size_t> (step)].velocity.load() > 0.001f;
}

float PatternModel::getStepVelocity (int track, int step) const noexcept
{
    if (track < 0 || track >= trackCount || step < 0 || step >= maxSteps)
        return 0.0f;
    return events[static_cast<size_t> (track)][static_cast<size_t> (step)].velocity.load();
}

float PatternModel::getStepProbability (int track, int step) const noexcept
{
    if (track < 0 || track >= trackCount || step < 0 || step >= maxSteps)
        return 1.0f;
    return events[static_cast<size_t> (track)][static_cast<size_t> (step)].probability.load();
}

float PatternModel::getStepPan (int track, int step) const noexcept
{
    if (track < 0 || track >= trackCount || step < 0 || step >= maxSteps)
        return 0.0f;
    return events[static_cast<size_t> (track)][static_cast<size_t> (step)].pan.load();
}

int PatternModel::getStepRatchets (int track, int step) const noexcept
{
    if (track < 0 || track >= trackCount || step < 0 || step >= maxSteps)
        return 1;
    return events[static_cast<size_t> (track)][static_cast<size_t> (step)].ratchets.load();
}

int PatternModel::getStepMicrotiming (int track, int step) const noexcept
{
    if (track < 0 || track >= trackCount || step < 0 || step >= maxSteps)
        return 0;
    return events[static_cast<size_t> (track)][static_cast<size_t> (step)].microtiming.load();
}

int PatternModel::getStepPitchOffset (int track, int step) const noexcept
{
    if (track < 0 || track >= trackCount || step < 0 || step >= maxSteps)
        return 0;
    return events[static_cast<size_t> (track)][static_cast<size_t> (step)].pitchOffset.load();
}

float PatternModel::getStepGate (int track, int step) const noexcept
{
    if (track < 0 || track >= trackCount || step < 0 || step >= maxSteps)
        return 0.8f;
    return events[static_cast<size_t> (track)][static_cast<size_t> (step)].gate.load();
}

int PatternModel::getStepCcValue (int track, int step) const noexcept
{
    if (track < 0 || track >= trackCount || step < 0 || step >= maxSteps)
        return -1;
    return events[static_cast<size_t> (track)][static_cast<size_t> (step)].ccValue.load();
}

int PatternModel::getStepCondition (int track, int step) const noexcept
{
    if (track < 0 || track >= trackCount || step < 0 || step >= maxSteps)
        return 1;
    return events[static_cast<size_t> (track)][static_cast<size_t> (step)].conditionEvery.load();
}

void PatternModel::setStepEnabled (int track, int step, bool enabled) noexcept
{
    if (track < 0 || track >= trackCount || step < 0 || step >= maxSteps)
        return;
    auto& cell = events[static_cast<size_t> (track)][static_cast<size_t> (step)];
    cell.velocity.store (enabled ? 0.82f : 0.0f);
    if (enabled)
        cell.probability.store (0.95f);
}

void PatternModel::setStepVelocity (int track, int step, float value) noexcept
{
    if (track >= 0 && track < trackCount && step >= 0 && step < maxSteps)
        events[static_cast<size_t> (track)][static_cast<size_t> (step)].velocity.store (juce::jlimit (0.0f, 1.0f, value));
}

void PatternModel::setStepProbability (int track, int step, float value) noexcept
{
    if (track >= 0 && track < trackCount && step >= 0 && step < maxSteps)
        events[static_cast<size_t> (track)][static_cast<size_t> (step)].probability.store (juce::jlimit (0.0f, 1.0f, value));
}

void PatternModel::setStepPan (int track, int step, float value) noexcept
{
    if (track >= 0 && track < trackCount && step >= 0 && step < maxSteps)
        events[static_cast<size_t> (track)][static_cast<size_t> (step)].pan.store (juce::jlimit (-1.0f, 1.0f, value));
}

void PatternModel::setStepRatchets (int track, int step, int count) noexcept
{
    if (track >= 0 && track < trackCount && step >= 0 && step < maxSteps)
        events[static_cast<size_t> (track)][static_cast<size_t> (step)].ratchets.store (juce::jlimit (1, 4, count));
}

void PatternModel::setStepMicrotiming (int track, int step, int percent) noexcept
{
    if (track >= 0 && track < trackCount && step >= 0 && step < maxSteps)
        events[static_cast<size_t> (track)][static_cast<size_t> (step)].microtiming.store (juce::jlimit (-30, 30, percent));
}

void PatternModel::setStepPitchOffset (int track, int step, int semitones) noexcept
{
    if (track >= 0 && track < trackCount && step >= 0 && step < maxSteps)
        events[static_cast<size_t> (track)][static_cast<size_t> (step)].pitchOffset.store (juce::jlimit (-24, 24, semitones));
}

void PatternModel::setStepGate (int track, int step, float fraction) noexcept
{
    if (track >= 0 && track < trackCount && step >= 0 && step < maxSteps)
        events[static_cast<size_t> (track)][static_cast<size_t> (step)].gate.store (juce::jlimit (0.05f, 1.0f, fraction));
}

void PatternModel::setStepCcValue (int track, int step, int value) noexcept
{
    if (track >= 0 && track < trackCount && step >= 0 && step < maxSteps)
        events[static_cast<size_t> (track)][static_cast<size_t> (step)].ccValue.store (juce::jlimit (-1, 127, value));
}

void PatternModel::setStepCondition (int track, int step, int everyLoops) noexcept
{
    if (track >= 0 && track < trackCount && step >= 0 && step < maxSteps)
        events[static_cast<size_t> (track)][static_cast<size_t> (step)].conditionEvery.store (juce::jlimit (1, 8, everyLoops));
}

void PatternModel::clear() noexcept
{
    for (auto& track : events)
        for (auto& cell : track)
        {
            cell.velocity.store (0.0f);
            cell.probability.store (1.0f);
            cell.pan.store (0.0f);
            cell.ratchets.store (1);
            cell.microtiming.store (0);
            cell.gate.store (0.8f);
            cell.pitchOffset.store (0);
            cell.ccValue.store (-1);
            cell.conditionEvery.store (1);
        }
}

void PatternModel::generate (const PatternGeneratorSettings& settings)
{
    const auto seed = static_cast<int64_t> (juce::jlimit (1, 999999, juce::roundToInt (settings.seed)));
    juce::Random random (seed);
    const auto style = juce::jlimit (0, 3, juce::roundToInt (settings.style));
    const auto density = settings.density;
    const auto variation = settings.variation;

    if (settings.mutate)
    {
        for (int track = 0; track < trackCount; ++track)
        {
            const auto length = juce::jlimit (1, maxSteps, juce::roundToInt (settings.lengths[static_cast<size_t> (track)]));
            for (int step = 0; step < length; ++step)
            {
                auto& cell = events[static_cast<size_t> (track)][static_cast<size_t> (step)];
                auto velocity = cell.velocity.load();
                if (velocity > 0.001f)
                {
                    if (random.nextFloat() < variation * 0.12f)
                        velocity = 0.0f;
                    else
                    {
                        velocity = juce::jlimit (0.18f, 1.0f, velocity + (random.nextFloat() - 0.5f) * variation * 0.35f);
                        if (track >= 2 && track <= 4 && random.nextFloat() < variation * 0.12f)
                            cell.ratchets.store (random.nextInt (juce::Range<int> { 2, 5 }));
                    }
                    cell.velocity.store (velocity);
                }
                else if (random.nextFloat() < density * variation * (track == 2 ? 0.11f : 0.045f))
                {
                    cell.velocity.store (0.30f + random.nextFloat() * 0.48f);
                    cell.probability.store (0.70f + random.nextFloat() * 0.28f);
                    cell.ratchets.store (track == 2 && random.nextFloat() < variation * 0.25f ? random.nextInt (juce::Range<int> { 2, 5 }) : 1);
                    cell.microtiming.store (random.nextInt (juce::Range<int> { -13, 14 }));
                }
            }
        }
        return;
    }

    clear();

    if (settings.euclidean)
    {
        for (int track = 0; track < trackCount; ++track)
        {
            const auto t = static_cast<size_t> (track);
            const auto length = juce::jlimit (1, maxSteps, juce::roundToInt (settings.lengths[t]));
            const auto hits = juce::jlimit (0, length, juce::roundToInt (settings.euclideanHits[t]));
            const auto rotation = juce::roundToInt (settings.euclideanRotations[t]);
            if (hits == 0)
                continue;
            for (int step = 0; step < length; ++step)
            {
                auto rotated = (step - rotation) % length;
                if (rotated < 0)
                    rotated += length;
                if ((rotated * hits) % length >= hits)
                    continue;
                auto& cell = events[t][static_cast<size_t> (step)];
                const auto accent = (step * hits) % juce::jmax (1, length) == 0;
                cell.velocity.store (accent ? 0.94f : 0.68f);
                cell.probability.store (1.0f);
            }
        }
        return;
    }

    for (int track = 0; track < trackCount; ++track)
    {
        const auto length = juce::jlimit (1, maxSteps, juce::roundToInt (settings.lengths[static_cast<size_t> (track)]));
        for (int step = 0; step < length; ++step)
        {
            const auto beat = step % 16;
            const auto bar = step / 16;
            bool core = false;
            float baseVelocity = 0.0f;
            float extraChance = 0.0f;

            switch (track)
            {
                case 0: // Kick anchors establish a recognizable pulse first.
                    if (style == 0) core = beat % 4 == 0;
                    else if (style == 1) core = beat == 0 || beat == 7 || beat == 10;
                    else if (style == 2) core = beat == 0 || beat == 3 || beat == 7 || beat == 10 || beat == 14;
                    else core = beat == 0 || beat == 5 || beat == 9 || beat == 13;
                    baseVelocity = (beat == 0 || beat == 8) ? 0.98f : 0.82f;
                    extraChance = (0.018f + density * 0.13f) * variation;
                    break;
                case 1: // Half-time and backbeat snare placements by style.
                    if (style == 0) core = beat == 4 || beat == 12;
                    else if (style == 1) core = beat == 8;
                    else if (style == 2) core = beat == 4 || beat == 12;
                    else core = beat == 5 || beat == 13;
                    baseVelocity = 0.84f + random.nextFloat() * 0.13f;
                    extraChance = (style == 1 ? 0.035f : 0.06f) * variation;
                    break;
                case 2: // Closed hats carry the subdivision, with restrained rolls.
                    if (style == 0) core = beat % 2 == 0;
                    else if (style == 1) core = true;
                    else if (style == 2) core = beat % 2 == 0;
                    else core = beat % 2 == 0 || beat % 4 == 3;
                    baseVelocity = (beat % 4 == 0) ? 0.78f : (0.43f + random.nextFloat() * 0.20f);
                    extraChance = (0.025f + density * 0.11f) * variation;
                    break;
                case 3: // Clap doubles selected backbeats without turning every bar into a stack.
                    core = style == 1 ? beat == 8 : (beat == 4 || beat == 12);
                    baseVelocity = 0.42f + random.nextFloat() * 0.25f;
                    extraChance = (style == 0 ? 0.30f : 0.19f) * variation;
                    break;
                case 4: // Open hats mark offbeats against the closed-hat line.
                    core = style == 1 ? (beat == 6 || beat == 14) : (beat == 2 || beat == 6 || beat == 10 || beat == 14);
                    baseVelocity = 0.50f + random.nextFloat() * 0.30f;
                    extraChance = 0.055f * variation;
                    break;
                case 5: // Toms appear as phrase-end pickups.
                    core = (beat == 14 || beat == 15) && (bar % 2 == 1);
                    baseVelocity = 0.48f + random.nextFloat() * 0.36f;
                    extraChance = (beat >= 12 ? 0.08f : 0.014f) * variation;
                    break;
                case 6: // Rim ghosts provide light syncopation.
                    core = beat == 3 || beat == 11;
                    baseVelocity = 0.30f + random.nextFloat() * 0.30f;
                    extraChance = 0.10f * variation;
                    break;
                default: // Texture hits are sparse and intentionally sit around the main pulse.
                    core = false;
                    baseVelocity = 0.34f + random.nextFloat() * 0.42f;
                    extraChance = (0.015f + density * 0.075f) * variation;
                    break;
            }

            const auto protectedAnchor = track == 0 && beat == 0;
            const auto keepCore = core && (protectedAnchor || random.nextFloat() < (0.78f + density * 0.22f));
            const auto addVariation = ! core && random.nextFloat() < extraChance;
            if (! keepCore && ! addVariation)
                continue;

            auto& cell = events[static_cast<size_t> (track)][static_cast<size_t> (step)];
            const auto accent = track == 1 || (track == 2 && beat % 4 == 0) || beat == 0;
            auto velocity = keepCore ? baseVelocity : (0.26f + random.nextFloat() * 0.45f);
            if (accent && keepCore)
                velocity = juce::jmin (1.0f, velocity + random.nextFloat() * 0.08f);
            cell.velocity.store (juce::jlimit (0.18f, 1.0f, velocity));
            cell.probability.store (keepCore ? (0.90f + random.nextFloat() * 0.10f) : (0.62f + random.nextFloat() * 0.34f));
            const auto canRoll = track == 2 || track == 4 || track == 7;
            const auto rollChance = canRoll ? variation * (style == 1 ? 0.28f : 0.13f) : 0.0f;
            cell.ratchets.store (random.nextFloat() < rollChance ? random.nextInt (juce::Range<int> { 2, 5 }) : 1);
            cell.microtiming.store (random.nextInt (juce::Range<int> { -8, 9 }));
        }
    }
}
}
