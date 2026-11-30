#include "EnvelopeEditor.h"

#include <array>
#include <cmath>

namespace
{
    constexpr float attackMinMs = 0.0f;
    constexpr float attackMaxMs = 200.0f;
    constexpr float decayMinSeconds = 0.04f;
    constexpr float decayMaxSeconds = 1.8f;
    constexpr float releaseMinSeconds = 0.01f;
    constexpr float releaseMaxSeconds = 2.0f;

    juce::String formatTime (float seconds)
    {
        if (seconds < 0.01f)
            return juce::String (seconds * 1000.0f, 1) + " ms";

        if (seconds < 1.0f)
            return juce::String (juce::roundToInt (seconds * 1000.0f)) + " ms";

        return juce::String (seconds, 2) + " s";
    }
}

EnvelopeEditor::EnvelopeEditor (FractureAudioProcessor& processorToUse)
    : processor (processorToUse)
{
    setOpaque (false);
    setMouseCursor (juce::MouseCursor::NormalCursor);
    setTooltip ("Drag the A, D, S and R handles to shape the selected voice's amplitude envelope. Shift = fine. Double-click = reset.");
    startTimerHz (20);
}

void EnvelopeEditor::setTrack (int trackIndex)
{
    track = juce::jlimit (0, FractureAudioProcessor::trackCount - 1, trackIndex);
    repaint();
}

void EnvelopeEditor::setPalette (const FracturePalette& newPalette)
{
    palette = newPalette;
    repaint();
}

EnvelopeEditor::Values EnvelopeEditor::readValues() const
{
    const auto read = [this] (const char* suffix, float fallback)
    {
        if (auto* value = processor.parameters.getRawParameterValue (fracture::trackParamId (track, suffix)))
            return value->load();

        return fallback;
    };

    Values values;
    values.attackMs = read ("attack", 0.5f);
    values.decaySeconds = read ("decay", 0.34f);
    values.sustain = read ("sustain", 0.0f);
    values.releaseSeconds = read ("release", 0.15f);
    return values;
}

juce::RangedAudioParameter* EnvelopeEditor::getParameter (Handle handle) const
{
    const char* suffix = nullptr;

    switch (handle)
    {
        case Handle::attack: suffix = "attack"; break;
        case Handle::decay: suffix = "decay"; break;
        case Handle::sustain: suffix = "sustain"; break;
        case Handle::release: suffix = "release"; break;
        case Handle::none: break;
    }

    if (suffix == nullptr)
        return nullptr;

    return dynamic_cast<juce::RangedAudioParameter*> (
        processor.parameters.getParameter (fracture::trackParamId (track, suffix)));
}

float EnvelopeEditor::getDefaultValue (Handle handle) const
{
    if (auto* parameter = getParameter (handle))
        return parameter->convertFrom0to1 (parameter->getDefaultValue());

    return 0.0f;
}

void EnvelopeEditor::setParameterValue (Handle handle, float value)
{
    if (auto* parameter = getParameter (handle))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

juce::Rectangle<float> EnvelopeEditor::getPlotArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f).withTrimmedTop (40.0f);
}

juce::Point<float> EnvelopeEditor::getHandlePosition (Handle handle, const Values& values,
                                                       juce::Rectangle<float> plot) const
{
    const auto attackNorm = juce::jlimit (0.0f, 1.0f,
        (values.attackMs - attackMinMs) / (attackMaxMs - attackMinMs));
    const auto decayNorm = juce::jlimit (0.0f, 1.0f,
        (values.decaySeconds - decayMinSeconds) / (decayMaxSeconds - decayMinSeconds));
    const auto releaseNorm = juce::jlimit (0.0f, 1.0f,
        (values.releaseSeconds - releaseMinSeconds) / (releaseMaxSeconds - releaseMinSeconds));

    const auto xA = plot.getX() + plot.getWidth() * (0.05f + 0.35f * attackNorm);
    const auto xD = plot.getX() + plot.getWidth() * (0.40f + 0.28f * decayNorm);
    const auto xS = plot.getX() + plot.getWidth() * 0.68f;
    const auto xR = plot.getX() + plot.getWidth() * (0.72f + 0.26f * releaseNorm);
    const auto yTop = plot.getY() + 4.0f;
    const auto yBottom = plot.getBottom() - 4.0f;
    const auto ySustain = yBottom - (yBottom - yTop) * juce::jlimit (0.0f, 1.0f, values.sustain);

    switch (handle)
    {
        case Handle::attack: return { xA, yTop };
        case Handle::decay: return { xD, ySustain };
        case Handle::sustain: return { xS, ySustain };
        case Handle::release: return { xR, yBottom };
        case Handle::none: break;
    }

    return plot.getCentre();
}

float EnvelopeEditor::getHandleValue (Handle handle, const Values& values) const
{
    switch (handle)
    {
        case Handle::attack: return values.attackMs;
        case Handle::decay: return values.decaySeconds;
        case Handle::sustain: return values.sustain;
        case Handle::release: return values.releaseSeconds;
        case Handle::none: break;
    }

    return 0.0f;
}

juce::String EnvelopeEditor::getValueText (Handle handle, const Values& values) const
{
    switch (handle)
    {
        case Handle::attack: return "A " + formatTime (values.attackMs / 1000.0f);
        case Handle::decay: return "D " + formatTime (values.decaySeconds);
        case Handle::sustain: return "S " + juce::String (juce::roundToInt (values.sustain * 100.0f)) + "%";
        case Handle::release: return "R " + formatTime (values.releaseSeconds);
        case Handle::none: break;
    }

    return {};
}

juce::String EnvelopeEditor::getTrackName() const
{
    constexpr std::array<const char*, FractureAudioProcessor::trackCount> names {
        "01 KICK", "02 SNARE", "03 CLOSED HAT", "04 CLAP",
        "05 OPEN HAT", "06 TOM", "07 RIM", "08 TEXTURE"
    };

    return names[static_cast<size_t> (juce::jlimit (0, FractureAudioProcessor::trackCount - 1, track))];
}

EnvelopeEditor::Handle EnvelopeEditor::hitTest (juce::Point<float> position) const
{
    const auto plot = getPlotArea();
    const auto values = readValues();
    constexpr std::array<Handle, 4> handles { Handle::attack, Handle::decay, Handle::sustain, Handle::release };

    Handle best = Handle::none;
    auto bestDistance = 16.0f;

    for (const auto handle : handles)
    {
        const auto distance = getHandlePosition (handle, values, plot).getDistanceFrom (position);

        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = handle;
        }
    }

    return best;
}

void EnvelopeEditor::mouseDown (const juce::MouseEvent& event)
{
    activeHandle = hitTest (event.position);

    if (activeHandle == Handle::none)
        return;

    if (auto* parameter = getParameter (activeHandle))
        parameter->beginChangeGesture();

    const auto values = readValues();
    dragStartX = event.position.x;
    dragStartY = event.position.y;
    dragStartValue = getHandleValue (activeHandle, values);
    repaint();
}

void EnvelopeEditor::mouseDrag (const juce::MouseEvent& event)
{
    if (activeHandle == Handle::none)
        return;

    const auto plot = getPlotArea();
    const auto fine = event.mods.isShiftDown() ? 0.2f : 1.0f;
    const auto deltaX = (event.position.x - dragStartX) * fine;
    const auto deltaY = (event.position.y - dragStartY) * fine;

    switch (activeHandle)
    {
        case Handle::attack:
            setParameterValue (Handle::attack,
                juce::jlimit (attackMinMs, attackMaxMs,
                    dragStartValue + deltaX / juce::jmax (1.0f, plot.getWidth() * 0.35f)
                        * (attackMaxMs - attackMinMs)));
            break;
        case Handle::decay:
            setParameterValue (Handle::decay,
                juce::jlimit (decayMinSeconds, decayMaxSeconds,
                    dragStartValue + deltaX / juce::jmax (1.0f, plot.getWidth() * 0.28f)
                        * (decayMaxSeconds - decayMinSeconds)));
            break;
        case Handle::sustain:
            setParameterValue (Handle::sustain,
                juce::jlimit (0.0f, 1.0f,
                    dragStartValue - deltaY / juce::jmax (1.0f, plot.getHeight())));
            break;
        case Handle::release:
            setParameterValue (Handle::release,
                juce::jlimit (releaseMinSeconds, releaseMaxSeconds,
                    dragStartValue + deltaX / juce::jmax (1.0f, plot.getWidth() * 0.26f)
                        * (releaseMaxSeconds - releaseMinSeconds)));
            break;
        case Handle::none:
            break;
    }

    repaint();
}

void EnvelopeEditor::mouseUp (const juce::MouseEvent&)
{
    if (activeHandle != Handle::none)
        if (auto* parameter = getParameter (activeHandle))
            parameter->endChangeGesture();

    activeHandle = Handle::none;
    repaint();
}

void EnvelopeEditor::mouseDoubleClick (const juce::MouseEvent& event)
{
    const auto handle = hitTest (event.position);

    if (handle == Handle::none)
        return;

    if (auto* parameter = getParameter (handle))
        parameter->setValueNotifyingHost (parameter->getDefaultValue());

    repaint();
}

void EnvelopeEditor::mouseMove (const juce::MouseEvent& event)
{
    const auto handle = hitTest (event.position);

    if (handle == Handle::attack || handle == Handle::decay || handle == Handle::release)
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    else if (handle == Handle::sustain)
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    else
        setMouseCursor (juce::MouseCursor::NormalCursor);
}

void EnvelopeEditor::timerCallback()
{
    if (isShowing())
        repaint();
}

void EnvelopeEditor::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    fracture::ui::drawPanel (g, bounds, palette.panel, palette.grid, 7.0f);

    const auto values = readValues();
    const auto plot = getPlotArea();

    g.setColour (palette.accent);
    g.setFont (fracture::ui::monoFont (9.0f, juce::Font::bold));
    g.drawText ("AMP ENVELOPE", 14, 8, 220, 12, juce::Justification::centredLeft, false);

    g.setColour (palette.text);
    g.setFont (fracture::ui::labelFont (12.0f, juce::Font::bold));
    g.drawText ("VOICE " + getTrackName(), 14, 22, 220, 14, juce::Justification::centredLeft, false);

    constexpr std::array<Handle, 4> handles { Handle::attack, Handle::decay, Handle::sustain, Handle::release };
    juce::String valuesText;

    for (const auto handle : handles)
        valuesText << getValueText (handle, values) << "   ";

    g.setColour (palette.muted);
    g.setFont (fracture::ui::monoFont (8.5f, juce::Font::bold));
    g.drawText (valuesText.trimEnd(), static_cast<int> (bounds.getWidth() * 0.34f), 9,
                static_cast<int> (bounds.getWidth() * 0.64f), 12,
                juce::Justification::centredRight, false);

    // Grid.
    g.setColour (palette.grid.withAlpha (0.55f));
    for (int i = 1; i < 4; ++i)
    {
        const auto x = plot.getX() + plot.getWidth() * static_cast<float> (i) / 4.0f;
        const auto y = plot.getY() + plot.getHeight() * static_cast<float> (i) / 4.0f;
        g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
        g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
    }

    g.setColour (palette.grid);
    g.drawHorizontalLine (juce::roundToInt (plot.getBottom()), plot.getX(), plot.getRight());

    const auto attackPoint = getHandlePosition (Handle::attack, values, plot);
    const auto decayPoint = getHandlePosition (Handle::decay, values, plot);
    const auto sustainPoint = getHandlePosition (Handle::sustain, values, plot);
    const auto releasePoint = getHandlePosition (Handle::release, values, plot);
    const auto startPoint = juce::Point<float> (plot.getX(), plot.getBottom());

    juce::Path curve;
    curve.startNewSubPath (startPoint);
    curve.lineTo (attackPoint);
    curve.lineTo (decayPoint);
    curve.lineTo (sustainPoint);
    curve.lineTo (releasePoint);

    auto fill = curve;
    fill.lineTo (plot.getBottomRight());
    fill.closeSubPath();

    g.setColour (palette.accent.withAlpha (0.12f));
    g.fillPath (fill);

    g.setColour (palette.accent);
    g.strokePath (curve, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    const auto drawHandle = [&] (Handle handle, juce::Point<float> point, const juce::String& letter)
    {
        const auto active = activeHandle == handle;
        g.setColour (active ? palette.accent.brighter (0.35f) : palette.accent);
        g.fillEllipse (point.x - 5.5f, point.y - 5.5f, 11.0f, 11.0f);
        g.setColour (palette.background);
        g.drawEllipse (point.x - 5.5f, point.y - 5.5f, 11.0f, 11.0f, 1.2f);
        g.setColour (active ? palette.text : palette.accent.brighter (0.15f));
        g.setFont (fracture::ui::monoFont (8.0f, juce::Font::bold));
        g.drawText (letter, juce::roundToInt (point.x + 7.0f), juce::roundToInt (point.y - 15.0f),
                    16, 11, juce::Justification::centredLeft, false);
    };

    drawHandle (Handle::attack, attackPoint, "A");
    drawHandle (Handle::decay, decayPoint, "D");
    drawHandle (Handle::sustain, sustainPoint, "S");
    drawHandle (Handle::release, releasePoint, "R");

    g.setColour (palette.muted.withAlpha (0.75f));
    g.setFont (fracture::ui::monoFont (7.5f, juce::Font::bold));
    g.drawText ("TIME", juce::roundToInt (plot.getRight() - 34.0f), juce::roundToInt (plot.getBottom() + 2.0f),
                34, 10, juce::Justification::centredRight, false);
    g.drawText ("LEVEL", juce::roundToInt (plot.getX()), juce::roundToInt (plot.getY() - 13.0f),
                42, 10, juce::Justification::centredLeft, false);
}
