#include "PluginEditor.h"
#include "AcnaUserPaths.h"
#include "AcnaBrand.h"

using fracture::ui::labelFont;
using fracture::ui::monoFont;
using fracture::ui::drawPanel;

namespace
{
    constexpr int designHeaderHeight = 72;
    constexpr int designFooterHeight = 28;
    constexpr int designLaneX = 24;
    constexpr int designStepsX = 470;
    constexpr int designTableTop = 304;
    constexpr int designInspectorHeight = 142;
    constexpr int designInspectorGap = 10;

    const juce::StringArray engineLabels { "KICK", "SNARE", "CLOSED HAT", "CLAP", "OPEN HAT", "TOM", "RIM", "TEXTURE" };
    const juce::StringArray engineChoices { "Kick", "Snare", "Closed Hat", "Clap", "Open Hat", "Tom", "Rim", "Texture",
                                           "909 Kick", "606 Kick", "909 Snare", "808 Clap", "Cowbell", "FM Kick", "FM Snare", "Digital FM" };
    const juce::StringArray waveformChoices { "Sine", "Triangle", "Saw", "Square", "Pulse" };
    const juce::StringArray rateChoices { "1/2x", "3/4x", "1x", "3/2x", "2x" };
    const juce::StringArray styleChoices { "EDM", "Trap", "Breaks", "IDM" };
    const juce::StringArray patternModeChoices { "STYLE GEN", "EUCLIDEAN" };
    const juce::StringArray midiRootChoices { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const juce::StringArray midiScaleChoices { "Chromatic", "Major", "Natural Minor", "Dorian", "Mixolydian", "Major Pentatonic", "Minor Pentatonic", "Blues" };
    const juce::StringArray paletteChoices { "LAB LIME", "VIOLET", "SIGNAL AMBER", "ICE BLUE", "CRIMSON" };
    const juce::StringArray delayDivisionChoices { "1/8", "1/4", "DOTTED 1/8", "1/2", "1 BAR" };
    const juce::StringArray driveModeChoices { "Soft Clip", "Tape", "Hard Clip" };
    const juce::StringArray filterModeChoices { "LP", "BP", "HP" };

    juce::String midiNoteName (int note)
    {
        constexpr std::array<const char*, 12> names { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String (names[static_cast<size_t> (juce::jlimit (0, 127, note) % 12)])
             + juce::String (juce::jlimit (0, 127, note) / 12 - 1);
    }
}

class FractureAudioProcessorEditor::AudioRenderJob final : public juce::ThreadPoolJob
{
public:
    AudioRenderJob (FractureAudioProcessorEditor& owner, juce::File outputFile, int renderBars)
        : juce::ThreadPoolJob ("FRACTURE WAV render"), editor (&owner), file (std::move (outputFile)), bars (renderBars)
    {
        owner.processor.getStateInformation (stateSnapshot);
        tempoSnapshot = owner.processor.getEffectiveTempo();
        const auto activeSampleRate = owner.processor.getSampleRate();
        sampleRateSnapshot = activeSampleRate > 0.0 ? activeSampleRate : 48000.0;
    }

    JobStatus runJob() override
    {
        juce::String message;
        const auto success = editor != nullptr && editor->processor.renderPatternToWav (
            file, bars, sampleRateSnapshot, stateSnapshot, tempoSnapshot, message);
        juce::Component::SafePointer<FractureAudioProcessorEditor> safeEditor (editor.getComponent());
        juce::MessageManager::callAsync ([safeEditor, success, file = file, message]
        {
            if (safeEditor != nullptr)
                safeEditor->audioRenderFinished (success, file, message);
        });
        return jobHasFinished;
    }

private:
    juce::Component::SafePointer<FractureAudioProcessorEditor> editor;
    juce::File file;
    juce::MemoryBlock stateSnapshot;
    double tempoSnapshot = 142.0;
    double sampleRateSnapshot = 48000.0;
    int bars = 4;
};

FractureAudioProcessorEditor::StepButton::StepButton (FractureAudioProcessorEditor& owner, int trackIndex, int stepIndex)
    : juce::Button ("Sequencer step"), editor (owner), track (trackIndex), step (stepIndex)
{
    setTooltip ("Click to toggle. Drag vertically to paint the selected value. Shift = fine. Right-click for full event options. Double-click resets overrides.");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setRepaintsOnMouseActivity (true);
    setWantsKeyboardFocus (false);
}

void FractureAudioProcessorEditor::StepButton::setStep (int stepIndex)
{
    if (step == stepIndex)
        return;
    step = stepIndex;
    repaint();
}

void FractureAudioProcessorEditor::StepButton::setSelected (bool shouldBeSelected)
{
    if (selected != shouldBeSelected)
    {
        selected = shouldBeSelected;
        repaint();
    }
}

void FractureAudioProcessorEditor::StepButton::setPlayhead (bool isPlaying)
{
    if (playhead != isPlaying)
    {
        playhead = isPlaying;
        repaint();
    }
}

float FractureAudioProcessorEditor::StepButton::getModeValue (int mode) const
{
    auto& p = editor.processor;

    switch (mode)
    {
        case 2: return p.getStepVelocity (track, step);
        case 3: return (p.getStepPan (track, step) + 1.0f) * 0.5f;
        case 4: return (static_cast<float> (p.getStepPitchOffset (track, step)) + 24.0f) / 48.0f;
        case 5: return (p.getStepGate (track, step) - 0.05f) / 0.95f;
        case 6: return p.getStepProbability (track, step);
        case 7: return (static_cast<float> (p.getStepMicrotiming (track, step)) + 30.0f) / 60.0f;
        case 8: return static_cast<float> (p.getStepRatchets (track, step) - 1) / 3.0f;
        case 9:
        {
            const auto cc = p.getStepCcValue (track, step);
            return cc < 0 ? 0.0f : static_cast<float> (cc) / 127.0f;
        }
        default:
            return p.getStepEnabled (track, step) ? 1.0f : 0.0f;
    }
}

void FractureAudioProcessorEditor::StepButton::setModeValue (int mode, float normalised)
{
    auto& p = editor.processor;
    const auto value = juce::jlimit (0.0f, 1.0f, normalised);

    switch (mode)
    {
        case 2: p.setStepVelocity (track, step, value); break;
        case 3: p.setStepPan (track, step, value * 2.0f - 1.0f); break;
        case 4: p.setStepPitchOffset (track, step, juce::roundToInt (-24.0f + value * 48.0f)); break;
        case 5: p.setStepGate (track, step, 0.05f + value * 0.95f); break;
        case 6: p.setStepProbability (track, step, value); break;
        case 7: p.setStepMicrotiming (track, step, juce::roundToInt (-30.0f + value * 60.0f)); break;
        case 8: p.setStepRatchets (track, step, 1 + juce::roundToInt (value * 3.0f)); break;
        case 9: p.setStepCcValue (track, step, juce::roundToInt (value * 127.0f)); break;
        default: break;
    }
}

void FractureAudioProcessorEditor::StepButton::applyVerticalEdit (float y, bool fine)
{
    const auto mode = editor.getStepMode();

    if (mode == 1)
        return;

    const auto height = juce::jmax (1.0f, static_cast<float> (getHeight()));
    auto value = 1.0f - juce::jlimit (0.0f, 1.0f, y / height);

    if (fine)
    {
        const auto current = getModeValue (mode);
        value = juce::jlimit (0.0f, 1.0f, current + (value - current) * 0.18f);
    }

    if (! editor.processor.getStepEnabled (track, step))
        editor.processor.setStepEnabled (track, step, true);

    setModeValue (mode, value);
}

void FractureAudioProcessorEditor::StepButton::paintFromDrag (float localY, bool fine, bool toggleTarget)
{
    if (editor.getStepMode() == 1)
    {
        if (editor.processor.getStepEnabled (track, step) != toggleTarget)
            editor.processor.setStepEnabled (track, step, toggleTarget);
    }
    else
    {
        applyVerticalEdit (localY, fine);
    }

    repaint();
}

void FractureAudioProcessorEditor::StepButton::mouseDown (const juce::MouseEvent& event)
{
    editor.selectStep (track, step);

    if (event.mods.isPopupMenu())
    {
        showStepMenu();
        return;
    }

    if (event.getNumberOfClicks() > 1)
        return;

    painting = true;
    paintTarget = ! editor.processor.getStepEnabled (track, step);

    if (editor.getStepMode() == 1)
        editor.processor.setStepEnabled (track, step, paintTarget);
    else
        applyVerticalEdit (event.position.y, event.mods.isShiftDown());

    repaint();
}

void FractureAudioProcessorEditor::StepButton::mouseDrag (const juce::MouseEvent& event)
{
    if (! painting)
        return;

    const auto editorPosition = event.getEventRelativeTo (&editor).position;

    if (auto* target = editor.findStepButton (editorPosition))
    {
        const auto localY = editorPosition.y - static_cast<float> (target->getY());
        target->paintFromDrag (localY, event.mods.isShiftDown(), paintTarget);
    }
}

void FractureAudioProcessorEditor::StepButton::mouseUp (const juce::MouseEvent&)
{
    if (painting)
    {
        painting = false;
        editor.refreshEventControls();
        repaint();
    }
}

void FractureAudioProcessorEditor::StepButton::mouseDoubleClick (const juce::MouseEvent&)
{
    if (editor.getStepMode() == 1)
        editor.clearSelectedEvent();
    else
        editor.resetSelectedEvent();

    repaint();
}

void FractureAudioProcessorEditor::StepButton::mouseWheelMove (const juce::MouseEvent& event,
                                                               const juce::MouseWheelDetails& wheel)
{
    auto mode = editor.getStepMode();
    if (mode == 1)
        mode = 2;

    const auto fine = event.mods.isShiftDown();
    const auto delta = wheel.deltaY * (wheel.isReversed ? -1.0f : 1.0f) * (fine ? 0.01f : 0.04f);
    const auto value = juce::jlimit (0.0f, 1.0f, getModeValue (mode) + delta);

    if (! editor.processor.getStepEnabled (track, step))
        editor.processor.setStepEnabled (track, step, true);

    setModeValue (mode, value);
    editor.refreshEventControls();
    repaint();
}

void FractureAudioProcessorEditor::StepButton::showStepMenu()
{
    juce::PopupMenu menu;

    menu.addSectionHeader (editor.getSelectedStepName());

    juce::PopupMenu actionMenu;
    actionMenu.addItem (1001, "COPY EVENT");
    actionMenu.addItem (1002, "PASTE EVENT", editor.clipboard.valid);
    actionMenu.addItem (1003, "RESET OVERRIDES");
    actionMenu.addItem (1004, "CLEAR HIT");
    menu.addSubMenu ("EVENT", actionMenu);

    juce::PopupMenu velocityMenu;
    constexpr std::array<float, 5> velocities { 0.25f, 0.45f, 0.65f, 0.85f, 1.0f };
    for (int i = 0; i < static_cast<int> (velocities.size()); ++i)
        velocityMenu.addItem (601 + i, juce::String (juce::roundToInt (velocities[static_cast<size_t> (i)] * 100.0f)) + "%");
    menu.addSubMenu ("VELOCITY", velocityMenu);

    juce::PopupMenu panMenu;
    constexpr std::array<float, 7> pans { -1.0f, -0.5f, -0.25f, 0.0f, 0.25f, 0.5f, 1.0f };
    constexpr std::array<const char*, 7> panNames { "HARD LEFT", "50% LEFT", "25% LEFT", "CENTER", "25% RIGHT", "50% RIGHT", "HARD RIGHT" };
    for (int i = 0; i < static_cast<int> (pans.size()); ++i)
        panMenu.addItem (810 + i, panNames[static_cast<size_t> (i)]);
    menu.addSubMenu ("PAN", panMenu);

    juce::PopupMenu pitchMenu;
    for (int offset = -24; offset <= 24; offset += 4)
        pitchMenu.addItem (401 + offset + 24, (offset > 0 ? "+" : "") + juce::String (offset) + " st");
    menu.addSubMenu ("PITCH", pitchMenu);

    juce::PopupMenu gateMenu;
    constexpr std::array<float, 6> gates { 0.10f, 0.25f, 0.50f, 0.75f, 0.90f, 1.0f };
    for (int i = 0; i < static_cast<int> (gates.size()); ++i)
        gateMenu.addItem (501 + i, juce::String (juce::roundToInt (gates[static_cast<size_t> (i)] * 100.0f)) + "%");
    menu.addSubMenu ("GATE", gateMenu);

    juce::PopupMenu chanceMenu;
    constexpr std::array<float, 4> chances { 0.50f, 0.75f, 0.90f, 1.0f };
    for (int i = 0; i < static_cast<int> (chances.size()); ++i)
        chanceMenu.addItem (101 + i, juce::String (juce::roundToInt (chances[static_cast<size_t> (i)] * 100.0f)) + "%");
    menu.addSubMenu ("CHANCE", chanceMenu);

    juce::PopupMenu timingMenu;
    constexpr std::array<int, 5> offsets { -15, -7, 0, 7, 15 };
    for (int i = 0; i < static_cast<int> (offsets.size()); ++i)
        timingMenu.addItem (301 + i, (offsets[static_cast<size_t> (i)] > 0 ? "+" : "") + juce::String (offsets[static_cast<size_t> (i)]) + " ms");
    menu.addSubMenu ("MICROTIMING", timingMenu);

    juce::PopupMenu hitsMenu;
    for (int hits = 1; hits <= 4; ++hits)
        hitsMenu.addItem (200 + hits, juce::String (hits) + (hits == 1 ? " hit" : " hits"));
    menu.addSubMenu ("RATCHETS", hitsMenu);

    juce::PopupMenu ccMenu;
    constexpr std::array<int, 6> ccs { -1, 0, 32, 64, 96, 127 };
    constexpr std::array<const char*, 6> ccNames { "OFF", "CC 0", "CC 32", "CC 64", "CC 96", "CC 127" };
    for (int i = 0; i < static_cast<int> (ccs.size()); ++i)
        ccMenu.addItem (701 + i, ccNames[static_cast<size_t> (i)]);
    menu.addSubMenu ("STEP CC", ccMenu);

    juce::PopupMenu conditionMenu;
    for (int loops = 1; loops <= 8; ++loops)
        conditionMenu.addItem (900 + loops, loops == 1 ? "EVERY LOOP" : "EVERY " + juce::String (loops) + " LOOPS");
    menu.addSubMenu ("LOOP CONDITION", conditionMenu);

    juce::Component::SafePointer<FractureAudioProcessorEditor> safe (&editor);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                        [safe, track = track, step = step] (int result)
    {
        if (safe == nullptr || result == 0)
            return;

        auto& processor = safe->processor;

        if (result == 1001) { safe->copySelectedEvent(); return; }
        if (result == 1002) { safe->pasteSelectedEvent(); return; }
        if (result == 1003) { safe->resetSelectedEvent(); return; }
        if (result == 1004) { safe->clearSelectedEvent(); return; }

        if (result >= 101 && result <= 104)
        {
            constexpr std::array<float, 4> chances { 0.50f, 0.75f, 0.90f, 1.0f };
            processor.setStepEnabled (track, step, true);
            processor.setStepProbability (track, step, chances[static_cast<size_t> (result - 101)]);
        }
        else if (result >= 201 && result <= 204)
        {
            processor.setStepEnabled (track, step, true);
            processor.setStepRatchets (track, step, result - 200);
        }
        else if (result >= 301 && result <= 305)
        {
            constexpr std::array<int, 5> offsets { -15, -7, 0, 7, 15 };
            processor.setStepEnabled (track, step, true);
            processor.setStepMicrotiming (track, step, offsets[static_cast<size_t> (result - 301)]);
        }
        else if (result >= 401 && result <= 449)
        {
            processor.setStepEnabled (track, step, true);
            processor.setStepPitchOffset (track, step, result - 425);
        }
        else if (result >= 501 && result <= 506)
        {
            constexpr std::array<float, 6> gates { 0.10f, 0.25f, 0.50f, 0.75f, 0.90f, 1.0f };
            processor.setStepEnabled (track, step, true);
            processor.setStepGate (track, step, gates[static_cast<size_t> (result - 501)]);
        }
        else if (result >= 601 && result <= 605)
        {
            constexpr std::array<float, 5> velocities { 0.25f, 0.45f, 0.65f, 0.85f, 1.0f };
            processor.setStepEnabled (track, step, true);
            processor.setStepVelocity (track, step, velocities[static_cast<size_t> (result - 601)]);
        }
        else if (result >= 701 && result <= 706)
        {
            constexpr std::array<int, 6> ccs { -1, 0, 32, 64, 96, 127 };
            processor.setStepEnabled (track, step, true);
            processor.setStepCcValue (track, step, ccs[static_cast<size_t> (result - 701)]);
        }
        else if (result >= 810 && result <= 816)
        {
            constexpr std::array<float, 7> pans { -1.0f, -0.5f, -0.25f, 0.0f, 0.25f, 0.5f, 1.0f };
            processor.setStepEnabled (track, step, true);
            processor.setStepPan (track, step, pans[static_cast<size_t> (result - 810)]);
        }
        else if (result >= 901 && result <= 908)
        {
            processor.setStepEnabled (track, step, true);
            processor.setStepCondition (track, step, result - 900);
        }

        safe->refreshEventControls();
    });
}

void FractureAudioProcessorEditor::StepButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto& palette = editor.lookAndFeel.getPalette();
    const auto lane = fracture::ui::laneColour (palette, track);
    const auto mode = editor.getStepMode();
    const auto enabled = editor.processor.getStepEnabled (track, step);
    const auto velocity = editor.processor.getStepVelocity (track, step);
    const auto length = juce::roundToInt (editor.processor.parameters.getRawParameterValue (
        fracture::trackParamId (track, "length"))->load());
    const auto inRange = step < length;
    const auto bounds = getLocalBounds().toFloat().reduced (1.4f * editor.uiScale);

    auto fill = inRange ? palette.panel : palette.background;

    if (enabled)
        fill = lane.withAlpha (inRange ? 0.16f + 0.24f * velocity : 0.10f);

    if (highlighted)
        fill = fill.brighter (0.07f);
    if (down)
        fill = fill.brighter (0.12f);

    g.setColour (fill);
    g.fillRoundedRectangle (bounds, 3.0f * editor.uiScale);

    auto border = palette.grid.withAlpha (0.85f);
    if (step % 16 == 0)
        border = palette.grid.brighter (0.20f);
    if (selected)
        border = palette.accent;
    if (playhead)
        border = palette.secondary;

    g.setColour (border);
    g.drawRoundedRectangle (bounds, 3.0f * editor.uiScale, (selected ? 2.0f : (step % 16 == 0 ? 1.3f : 0.8f)) * editor.uiScale);

    if (playhead)
    {
        g.setColour (lane.brighter (0.35f));
        g.fillRoundedRectangle (bounds.withHeight (3.0f * editor.uiScale), 2.0f * editor.uiScale);
    }

    if (enabled)
    {
        const auto inner = bounds.reduced (4.0f * editor.uiScale);
        const auto pan = editor.processor.getStepPan (track, step);
        const auto pitch = editor.processor.getStepPitchOffset (track, step);
        const auto gate = editor.processor.getStepGate (track, step);
        const auto chance = editor.processor.getStepProbability (track, step);
        const auto micro = editor.processor.getStepMicrotiming (track, step);
        const auto ratchets = editor.processor.getStepRatchets (track, step);

        if (mode == 3 || std::abs (pan) > 0.02f)
        {
            const auto centreY = inner.getCentreY();
            g.setColour (lane.withAlpha (0.30f));
            g.drawHorizontalLine (juce::roundToInt (centreY), inner.getX(), inner.getRight());
            const auto dotX = inner.getCentreX() + pan * inner.getWidth() * 0.42f;
            g.setColour (lane.brighter (0.35f));
            g.fillEllipse (dotX - 2.2f * editor.uiScale, centreY - 2.2f * editor.uiScale,
                            4.4f * editor.uiScale, 4.4f * editor.uiScale);
        }

        if (mode == 4 || pitch != 0)
        {
            const auto y = inner.getBottom() - (static_cast<float> (pitch) + 24.0f) / 48.0f * inner.getHeight();
            g.setColour (palette.secondary.withAlpha (pitch != 0 ? 0.90f : 0.35f));
            g.drawHorizontalLine (juce::roundToInt (y), inner.getX(), inner.getRight());
        }

        if (mode == 5)
        {
                auto gateBar = inner;
            gateBar = gateBar.removeFromBottom (3.0f * editor.uiScale);
            g.setColour (lane.withAlpha (0.22f));
            g.fillRoundedRectangle (gateBar, 1.0f * editor.uiScale);
            g.setColour (lane);
            g.fillRoundedRectangle (gateBar.withWidth (gateBar.getWidth() * gate), 1.0f * editor.uiScale);
        }

        auto velocityArea = bounds.reduced (3.5f * editor.uiScale);
        const auto velocityBar = velocityArea.removeFromBottom (3.0f * editor.uiScale);
        g.setColour (palette.background.withAlpha (0.55f));
        g.fillRoundedRectangle (velocityBar, 1.0f * editor.uiScale);
        g.setColour (lane);
        g.fillRoundedRectangle (velocityBar.withWidth (velocityBar.getWidth() * velocity), 1.0f * editor.uiScale);

        juce::String valueText;
        if (ratchets > 1)
            valueText = juce::String (ratchets) + "x";
        else if (mode == 3 && std::abs (pan) > 0.02f)
            valueText = pan < 0 ? "L" + juce::String (juce::roundToInt (-pan * 100.0f))
                                : "R" + juce::String (juce::roundToInt (pan * 100.0f));
        else if (mode == 4 && pitch != 0)
            valueText = (pitch > 0 ? "+" : "") + juce::String (pitch);
        else if (mode == 8)
            valueText = juce::String (ratchets) + "x";
        else if (mode == 9)
        {
            const auto cc = editor.processor.getStepCcValue (track, step);
            valueText = cc < 0 ? "CC --" : "CC " + juce::String (cc);
        }
        else
            valueText = juce::String (juce::roundToInt (velocity * 100.0f));

        g.setColour (palette.text.withAlpha (0.95f));
        g.setFont (fracture::ui::monoFont (10.0f * editor.uiScale, juce::Font::bold));
        g.drawFittedText (valueText, inner.withTrimmedBottom (4.0f * editor.uiScale).toNearestInt(),
                          juce::Justification::centred, 1);

        if (chance < 0.98f || micro != 0 || gate < 0.78f || gate > 0.82f || ratchets > 1)
        {
            g.setColour (chance < 0.80f ? palette.secondary : palette.muted);
            g.fillEllipse (bounds.getRight() - 5.0f * editor.uiScale, bounds.getY() + 2.5f * editor.uiScale,
                           3.0f * editor.uiScale, 3.0f * editor.uiScale);
        }
    }
    else
    {
        g.setColour (palette.muted.withAlpha (step % 4 == 0 ? 0.80f : 0.38f));
        g.setFont (fracture::ui::monoFont (8.5f * editor.uiScale));
        g.drawFittedText (juce::String (step + 1).paddedLeft ('0', 2),
                          bounds.reduced (2.0f * editor.uiScale).toNearestInt(),
                          juce::Justification::centred, 1);
    }

    g.setColour (palette.muted.withAlpha (enabled ? 0.65f : 0.42f));
    g.setFont (fracture::ui::monoFont (7.0f * editor.uiScale, juce::Font::bold));
    g.drawText (juce::String (step + 1).paddedLeft ('0', 2),
                bounds.reduced (3.0f * editor.uiScale).withHeight (10.0f * editor.uiScale).toNearestInt(),
                juce::Justification::topLeft, false);
}

FractureAudioProcessorEditor::FractureAudioProcessorEditor (FractureAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), processor (p), tooltipWindow (this, 450), envelopeEditor (p)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);
    setResizable (true, true);
    setResizeLimits (1100, 700, 3280, 1920);

    title.setText ("ACNA FRACTURE", juce::dontSendNotification);
    title.setFont (labelFont (27.0f, juce::Font::bold));
    title.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (title);

    brand.setText ({}, juce::dontSendNotification);
    brand.setVisible (false);
    addAndMakeVisible (brand);

    subtitle.setText ("GENERATIVE DRUM SYNTHESIS  //  POLYMETRIC WORKSTATION", juce::dontSendNotification);
    subtitle.setFont (monoFont (8.5f, juce::Font::bold));
    subtitle.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (subtitle);

    versionLabel.setText ("V0.7.0", juce::dontSendNotification);
    versionLabel.setFont (monoFont (8.5f, juce::Font::bold));
    versionLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (versionLabel);

    status.setText ("8 VOICES  /  256 STEPS  /  MIDI", juce::dontSendNotification);
    status.setFont (monoFont (8.5f));
    status.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (status);

    tempoReadout.setFont (monoFont (18.0f, juce::Font::bold));
    tempoReadout.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (tempoReadout);

    syncReadout.setFont (monoFont (8.0f, juce::Font::bold));
    syncReadout.setJustificationType (juce::Justification::centredRight);
    syncReadout.setTooltip ("Shows whether tempo comes from the DAW and whether playback follows the DAW transport.");
    addAndMakeVisible (syncReadout);

    for (int index = 0; index < static_cast<int> (globalSliders.size()); ++index)
    {
        auto& slider = globalSliders[static_cast<size_t> (index)];
        configureSmallSlider (slider, globalDisplayNames[static_cast<size_t> (index)]);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 58, 17);
        slider.setNumDecimalPlacesToDisplay (index == 0 || index == 1 || index == 2 || index == 3 || index == 9 || index == 10 || index == 11 ? 1 : 0);
        if (index == 0)
            slider.setTextValueSuffix (" bpm");
        else if (index >= 1 && index <= 3)
            slider.setTextValueSuffix ("%");
        else if (index == 5 || index == 6 || index == 7 || index == 8 || index == 12 || index == 18 || index == 19 || index == 20 || index == 21 || index >= 22)
            slider.setTextValueSuffix ("%");
        else if (index == 9 || index == 15 || index == 16)
            slider.setTextValueSuffix (" dB");
        else if (index == 10 || index == 11 || index == 17)
            slider.setTextValueSuffix (" ms");
        else if (index == 13)
            slider.setTextValueSuffix (" bit");
        else if (index == 14)
            slider.setTextValueSuffix ("x");
        if (index >= 1 && index <= 3)
        {
            slider.textFromValueFunction = [] (double value) { return juce::String (value * 100.0, 1); };
            slider.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue() / 100.0; };
        }
        slider.setTooltip (globalTooltips[static_cast<size_t> (index)]);
        globalLabels[static_cast<size_t> (index)].setText (globalDisplayNames[static_cast<size_t> (index)], juce::dontSendNotification);
        globalLabels[static_cast<size_t> (index)].setFont (labelFont (9.2f, juce::Font::bold));
        globalLabels[static_cast<size_t> (index)].setJustificationType (juce::Justification::centred);
        addAndMakeVisible (globalLabels[static_cast<size_t> (index)]);
        addAndMakeVisible (slider);
        globalAttachments[static_cast<size_t> (index)] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, globalParameterIds[static_cast<size_t> (index)], slider);
    }

    styleLabel.setText ("GENERATOR", juce::dontSendNotification);
    paletteLabel.setText ("PALETTE", juce::dontSendNotification);
    delayDivisionLabel.setText ("DELAY TIME", juce::dontSendNotification);
    driveModeLabel.setText ("DRIVE MODEL", juce::dontSendNotification);
    for (auto* label : { &styleLabel, &paletteLabel, &delayDivisionLabel, &driveModeLabel })
    {
        label->setFont (labelFont (9.2f, juce::Font::bold));
        label->setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (*label);
    }
    styleChooser.addItemList (styleChoices, 1);
    paletteChooser.addItemList (paletteChoices, 1);
    delayDivisionChooser.addItemList (delayDivisionChoices, 1);
    driveModeChooser.addItemList (driveModeChoices, 1);
    styleChooser.setTooltip ("Style-aware rhythmic templates. Changing style also guides the next generation.");
    paletteChooser.setTooltip ("Choose one of five interface colour palettes.");
    delayDivisionChooser.setTooltip ("Tempo-synced delay note value. It follows the effective tempo shown in the header.");
    driveModeChooser.setTooltip ("Choose the saturation curve: smooth soft clipping, tape-like asymmetry, or hard clipping.");
    addAndMakeVisible (styleChooser);
    addAndMakeVisible (paletteChooser);
    addAndMakeVisible (delayDivisionChooser);
    addAndMakeVisible (driveModeChooser);
    styleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.parameters, "style", styleChooser);
    paletteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.parameters, "palette", paletteChooser);
    delayDivisionAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.parameters, "delayDivision", delayDivisionChooser);
    driveModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.parameters, "driveMode", driveModeChooser);

    patternModeLabel.setText ("PATTERN MODE", juce::dontSendNotification);
    midiRootLabel.setText ("ROOT", juce::dontSendNotification);
    midiScaleLabel.setText ("SCALE LOCK", juce::dontSendNotification);
    midiTransposeLabel.setText ("TRANSPOSE", juce::dontSendNotification);
    humaniseLabel.setText ("HUMANISE", juce::dontSendNotification);
    midiCcNumberLabel.setText ("STEP CC", juce::dontSendNotification);
    for (auto* label : { &patternModeLabel, &midiRootLabel, &midiScaleLabel, &midiTransposeLabel, &humaniseLabel, &midiCcNumberLabel })
    {
        label->setFont (labelFont (9.2f, juce::Font::bold));
        label->setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (*label);
    }
    patternModeChooser.addItemList (patternModeChoices, 1);
    midiRootChooser.addItemList (midiRootChoices, 1);
    midiScaleChooser.addItemList (midiScaleChoices, 1);
    patternModeChooser.setTooltip ("Choose the style-aware generator or Euclidean rhythm mode, then press Generate.");
    midiRootChooser.setTooltip ("Root note for scale-constrained step pitches.");
    midiScaleChooser.setTooltip ("Quantise MIDI step notes to this scale. Chromatic leaves every semitone available.");
    addAndMakeVisible (patternModeChooser);
    addAndMakeVisible (midiRootChooser);
    addAndMakeVisible (midiScaleChooser);
    patternModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.parameters, "patternMode", patternModeChooser);
    midiRootAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.parameters, "midiRoot", midiRootChooser);
    midiScaleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.parameters, "midiScale", midiScaleChooser);

    midiOutButton.setClickingTogglesState (true);
    midiOutButton.setTooltip ("Send sequencer events as MIDI notes and step CC to the host. Audio synthesis continues either way.");
    addAndMakeVisible (midiOutButton);
    midiOutAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.parameters, "midiOut", midiOutButton);

    configureSmallSlider (midiTranspose, "Transpose generated MIDI notes by semitones.", false);
    midiTranspose.setTextValueSuffix (" st");
    midiTranspose.setNumDecimalPlacesToDisplay (0);
    addAndMakeVisible (midiTranspose);
    midiTransposeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.parameters, "midiTranspose", midiTranspose);
    configureSmallSlider (humanise, "Deterministic velocity and timing variation, reproducible from the current seed.", false);
    humanise.setTextValueSuffix (" %");
    humanise.setNumDecimalPlacesToDisplay (0);
    addAndMakeVisible (humanise);
    humaniseAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.parameters, "humanise", humanise);
    configureSmallSlider (midiCcNumber, "MIDI controller number used by per-step CC locks.", false);
    midiCcNumber.setNumDecimalPlacesToDisplay (0);
    midiCcNumber.textFromValueFunction = [] (double value) { return "CC " + juce::String (juce::roundToInt (value)); };
    midiCcNumber.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
    addAndMakeVisible (midiCcNumber);
    midiCcNumberAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.parameters, "midiCcNumber", midiCcNumber);

    playButton.setClickingTogglesState (true);
    playButton.setTooltip ("Start or stop FRACTURE's internal clock. DAW Sync follows the host transport when enabled.");
    tempoSyncButton.setClickingTogglesState (true);
    tempoSyncButton.setTooltip ("Follow the DAW tempo. When DAW Sync is active, transport timing also follows the host tempo.");
    dawSyncButton.setClickingTogglesState (true);
    dawSyncButton.setTooltip ("Follow the DAW play state and bar position. When disabled, use RUN for internal playback.");
    generateButton.setTooltip ("Create a reproducible, style-aware pattern from the current seed.");
    mutateButton.setTooltip ("Make a controlled variation while keeping the groove anchors.");
    renderButton.setTooltip ("Capture this instance's active tempo, project sample rate, pattern, voice synthesis and FX settings, then render a 24-bit stereo WAV file.");
    panicButton.setTooltip ("Stop internal playback and silence active voices. If the DAW is running, silence holds until the transport stops or RUN is pressed.");
    addAndMakeVisible (playButton);
    addAndMakeVisible (tempoSyncButton);
    addAndMakeVisible (dawSyncButton);
    addAndMakeVisible (generateButton);
    addAndMakeVisible (mutateButton);
    addAndMakeVisible (renderButton);
    addAndMakeVisible (panicButton);
    sequencerTab.setTooltip ("Show the polyrhythmic step sequencer.");
    synthTab.setTooltip ("Open the dedicated per-voice oscillator and synthesis panel.");
    fxTab.setTooltip ("Open the dedicated master effects and limiter panel.");
    midiTab.setTooltip ("Configure MIDI note output, scales, Euclidean patterns, and per-step modulation.");
    sizeButton.setTooltip ("Choose a size from 40% to 200%. You can also drag the lower-right corner.");
    addAndMakeVisible (sequencerTab);
    addAndMakeVisible (synthTab);
    addAndMakeVisible (fxTab);
    addAndMakeVisible (midiTab);
    addAndMakeVisible (sizeButton);
    sequencerTab.onClick = [this] { setSynthView (false); };
    synthTab.onClick = [this] { setSynthView (true); };
    fxTab.onClick = [this] { setFxView (true); };
    midiTab.onClick = [this] { setMidiView (true); };
    sizeButton.onClick = [this] { showSizeMenu(); };
    renderButton.onClick = [this] { showRenderMenu(); };
    playAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.parameters, "play", playButton);
    tempoSyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.parameters, "tempoSync", tempoSyncButton);
    dawSyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.parameters, "dawSync", dawSyncButton);
    playButton.onClick = [this] { if (playButton.getToggleState()) processor.clearPanic(); };
    generateButton.onClick = [this] { processor.generatePattern (false); refreshStepButtons(); };
    mutateButton.onClick = [this] { processor.generatePattern (true); refreshStepButtons(); };
    panicButton.onClick = [this]
    {
        if (auto* play = processor.parameters.getParameter ("play"))
            play->setValueNotifyingHost (0.0f);
        playButton.setToggleState (false, juce::dontSendNotification);
        processor.panic();
    };

    stepWindow.setSliderStyle (juce::Slider::LinearHorizontal);
    stepWindow.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    stepWindow.setRange (0, 240, 16);
    stepWindow.setValue (0, juce::dontSendNotification);
    stepWindow.setTooltip ("Scroll through the 256-step sequencer window.");
    stepWindow.onValueChange = [this] { updateStepWindow(); };
    addAndMakeVisible (stepWindow);
    stepWindowLabel.setFont (labelFont (9.5f, juce::Font::bold));
    stepWindowLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (stepWindowLabel);
    constexpr std::array<const char*, 9> modeNames { "TRIG", "VEL", "PAN", "PITCH", "GATE", "CHANCE", "TIME", "HITS", "CC" };
    constexpr std::array<const char*, 9> modeTips {
        "Trigger paint: click or drag to turn hits on and off.",
        "Velocity paint: drag vertically to set hit strength.",
        "Pan paint: drag vertically to place the hit across the stereo field.",
        "Pitch paint: drag vertically to set a per-event semitone offset.",
        "Gate paint: drag vertically to shorten or lengthen the hit.",
        "Chance paint: drag vertically to set trigger probability.",
        "Microtiming paint: drag vertically to nudge the hit early or late.",
        "Ratchet paint: drag vertically to add 1-4 repeated hits.",
        "Step CC paint: drag vertically to set the per-step controller value."
    };

    for (int i = 0; i < static_cast<int> (stepModeButtons.size()); ++i)
    {
        auto& button = stepModeButtons[static_cast<size_t> (i)];
        button.setButtonText (modeNames[static_cast<size_t> (i)]);
        button.setClickingTogglesState (true);
        button.setRadioGroupId (9100);
        button.setTooltip (modeTips[static_cast<size_t> (i)]);
        button.onClick = [this, i] { setStepMode (i + 1); };
        addAndMakeVisible (button);
    }

    sectionEyebrow.setText ("STEP EDITOR", juce::dontSendNotification);
    sectionEyebrow.setFont (monoFont (9.0f, juce::Font::bold));
    sectionEyebrow.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (sectionEyebrow);

    sectionTitle.setText ("POLYMETRIC SEQUENCER", juce::dontSendNotification);
    sectionTitle.setFont (labelFont (16.0f, juce::Font::bold));
    sectionTitle.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (sectionTitle);

    sectionSubtitle.setText ("EIGHT LANES / INDEPENDENT 1-256 STEP CYCLES / DIRECT EVENT PAINTING", juce::dontSendNotification);
    sectionSubtitle.setFont (monoFont (8.5f));
    sectionSubtitle.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (sectionSubtitle);

    eventTitle.setText ("EVENT", juce::dontSendNotification);
    eventTitle.setFont (labelFont (13.0f, juce::Font::bold));
    eventTitle.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (eventTitle);

    eventSubtitle.setText ("SELECT A STEP TO EDIT ITS VALUES", juce::dontSendNotification);
    eventSubtitle.setFont (monoFont (8.5f));
    eventSubtitle.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (eventSubtitle);

    constexpr std::array<const char*, 8> eventNames { "VELOCITY", "PAN", "PITCH", "GATE", "CHANCE", "TIMING", "HITS", "CC" };
    constexpr std::array<double, 8> eventMinimums { 0.0, -1.0, -24.0, 0.05, 0.0, -30.0, 1.0, -1.0 };
    constexpr std::array<double, 8> eventMaximums { 1.0, 1.0, 24.0, 1.0, 1.0, 30.0, 4.0, 127.0 };
    constexpr std::array<double, 8> eventSteps { 0.01, 0.01, 1.0, 0.01, 0.01, 1.0, 1.0, 1.0 };
    constexpr std::array<double, 8> eventDefaults { 0.82, 0.0, 0.0, 0.8, 1.0, 0.0, 1.0, -1.0 };
    constexpr std::array<int, 8> eventDecimals { 0, 0, 0, 0, 0, 0, 0, 0 };

    for (int i = 0; i < static_cast<int> (eventSliders.size()); ++i)
    {
        auto& slider = eventSliders[static_cast<size_t> (i)];
        auto& label = eventLabels[static_cast<size_t> (i)];
        label.setText (eventNames[static_cast<size_t> (i)], juce::dontSendNotification);
        label.setFont (monoFont (8.0f, juce::Font::bold));
        label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (label);

        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
        slider.setRange (eventMinimums[static_cast<size_t> (i)], eventMaximums[static_cast<size_t> (i)],
                         eventSteps[static_cast<size_t> (i)]);
        slider.setNumDecimalPlacesToDisplay (eventDecimals[static_cast<size_t> (i)]);
        slider.setDoubleClickReturnValue (true, eventDefaults[static_cast<size_t> (i)]);
        slider.setPopupDisplayEnabled (true, true, this);
        slider.setScrollWheelEnabled (true);
        slider.setVelocityBasedMode (false);
        slider.setTooltip (juce::String (eventNames[static_cast<size_t> (i)]) + " for the selected event. Drag vertically, double-click to reset.");
        slider.onValueChange = [this, i]
        {
            if (updatingEventControls)
                return;

            const auto value = eventSliders[static_cast<size_t> (i)].getValue();
            auto& p = processor;
            const auto t = selectedTrack;
            const auto s = selectedStep;

            if (! p.getStepEnabled (t, s))
                p.setStepEnabled (t, s, true);

            switch (i)
            {
                case 0: p.setStepVelocity (t, s, static_cast<float> (value)); break;
                case 1: p.setStepPan (t, s, static_cast<float> (value)); break;
                case 2: p.setStepPitchOffset (t, s, juce::roundToInt (value)); break;
                case 3: p.setStepGate (t, s, static_cast<float> (value)); break;
                case 4: p.setStepProbability (t, s, static_cast<float> (value)); break;
                case 5: p.setStepMicrotiming (t, s, juce::roundToInt (value)); break;
                case 6: p.setStepRatchets (t, s, juce::roundToInt (value)); break;
                case 7: p.setStepCcValue (t, s, juce::roundToInt (value)); break;
                default: break;
            }

            refreshStepButtons();
        };
        addAndMakeVisible (slider);
    }

    eventSliders[0].textFromValueFunction = [] (double value) { return juce::String (juce::roundToInt (value * 100.0)); };
    eventSliders[1].textFromValueFunction = [] (double value)
    {
        if (std::abs (value) < 0.005)
            return juce::String ("C");
        return (value < 0 ? "L" : "R") + juce::String (juce::roundToInt (std::abs (value) * 100.0));
    };
    eventSliders[2].setTextValueSuffix (" st");
    eventSliders[3].textFromValueFunction = [] (double value) { return juce::String (juce::roundToInt (value * 100.0)); };
    eventSliders[4].textFromValueFunction = [] (double value) { return juce::String (juce::roundToInt (value * 100.0)); };
    eventSliders[5].setTextValueSuffix (" ms");
    eventSliders[6].setTextValueSuffix ("x");
    eventSliders[7].textFromValueFunction = [] (double value)
    {
        return value < 0.0 ? juce::String ("OFF") : juce::String (juce::roundToInt (value));
    };

    eventReset.setTooltip ("Reset every per-step override on the selected hit to its default value.");
    eventClear.setTooltip ("Clear the selected hit.");
    eventCopy.setTooltip ("Copy the selected event.");
    eventPaste.setTooltip ("Paste the copied event into the selected step.");
    eventPaste.setEnabled (false);
    eventReset.onClick = [this] { resetSelectedEvent(); };
    eventClear.onClick = [this] { clearSelectedEvent(); };
    eventCopy.onClick = [this] { copySelectedEvent(); };
    eventPaste.onClick = [this] { pasteSelectedEvent(); };
    for (auto* button : { &eventReset, &eventClear, &eventCopy, &eventPaste })
        addAndMakeVisible (*button);

    setStepMode (2);

    const std::array<juce::String, 8> voiceNames { "01  KICK", "02  SNARE", "03  CLOSED HAT", "04  CLAP", "05  OPEN HAT", "06  TOM", "07  RIM", "08  TEXTURE" };
    for (int track = 0; track < FractureAudioProcessor::trackCount; ++track)
    {
        auto& row = rows[static_cast<size_t> (track)];
        row.name.setText (voiceNames[static_cast<size_t> (track)], juce::dontSendNotification);
        row.name.setFont (labelFont (9.7f, juce::Font::bold));
        row.name.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (row.name);

        row.engine.addItemList (engineChoices, 1);
        row.engine.setTooltip ("Synthesis engine for this voice.");
        addAndMakeVisible (row.engine);
        row.engineAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            processor.parameters, fracture::trackParamId (track, "engine"), row.engine);

        for (int note = 0; note < 128; ++note)
            row.midiNote.addItem (midiNoteName (note), note + 1);
        row.midiNote.setTooltip ("MIDI note sent for this voice before step pitch offsets and scale lock.");
        addAndMakeVisible (row.midiNote);
        row.midiNoteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            processor.parameters, fracture::trackParamId (track, "midiNote"), row.midiNote);

        for (int channel = 1; channel <= 16; ++channel)
            row.midiChannel.addItem (juce::String (channel).paddedLeft ('0', 2), channel);
        row.midiChannel.setTooltip ("MIDI output channel for this voice.");
        addAndMakeVisible (row.midiChannel);
        row.midiChannelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            processor.parameters, fracture::trackParamId (track, "midiChannel"), row.midiChannel);

        configureSmallSlider (row.euclideanHits, "Euclidean pulses (hits) for this voice cycle.", false);
        row.euclideanHits.setNumDecimalPlacesToDisplay (0);
        addAndMakeVisible (row.euclideanHits);
        row.euclideanHitsAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "euclidHits"), row.euclideanHits);
        configureSmallSlider (row.euclideanRotation, "Rotate this voice's Euclidean pattern left or right.", false);
        row.euclideanRotation.setNumDecimalPlacesToDisplay (0);
        addAndMakeVisible (row.euclideanRotation);
        row.euclideanRotationAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "euclidRotation"), row.euclideanRotation);

        configureSmallSlider (row.length, "Independent track cycle length in steps.");
        row.length.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 42, 15);
        row.length.setNumDecimalPlacesToDisplay (0);
    row.length.setTooltip ("Cycle length: 1-256 steps. Each voice loops independently for polymeter.");
        addAndMakeVisible (row.length);
        row.lengthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "length"), row.length);

        row.rate.addItemList (rateChoices, 1);
        row.rate.setTooltip ("Per-track speed ratio, including triplet rates for polyrhythms.");
        addAndMakeVisible (row.rate);
        row.rateAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            processor.parameters, fracture::trackParamId (track, "rate"), row.rate);

        row.pitchLabel.setText ("TUNE", juce::dontSendNotification);
        row.decayLabel.setText ("DECAY", juce::dontSendNotification);
        row.levelLabel.setText ("LEVEL", juce::dontSendNotification);
        row.panLabel.setText ("PAN", juce::dontSendNotification);
        row.fmLabel.setText ("FM DEPTH", juce::dontSendNotification);
        row.noiseLabel.setText ("NOISE", juce::dontSendNotification);
        row.toneLabel.setText ("CUTOFF", juce::dontSendNotification);
        row.oscillator1LevelLabel.setText ("A LEVEL", juce::dontSendNotification);
        row.oscillator2TuneLabel.setText ("B TUNE", juce::dontSendNotification);
        row.oscillator2LevelLabel.setText ("B LEVEL", juce::dontSendNotification);
        row.fmRatioLabel.setText ("FM RATIO", juce::dontSendNotification);
        row.filterResonanceLabel.setText ("RESONANCE", juce::dontSendNotification);
        row.attackLabel.setText ("ATTACK", juce::dontSendNotification);
        for (auto* label : { &row.pitchLabel, &row.decayLabel, &row.levelLabel, &row.panLabel,
                             &row.fmLabel, &row.noiseLabel, &row.toneLabel, &row.oscillator1LevelLabel,
                             &row.oscillator2TuneLabel, &row.oscillator2LevelLabel, &row.fmRatioLabel,
                             &row.filterResonanceLabel, &row.attackLabel })
        {
            label->setFont (labelFont (7.8f, juce::Font::bold));
            label->setJustificationType (juce::Justification::centred);
            addAndMakeVisible (*label);
        }

        configureSmallSlider (row.pitch, "Voice pitch and tuning.");
        row.pitch.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 48, 14);
        row.pitch.setNumDecimalPlacesToDisplay (2);
        row.pitchAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "pitch"), row.pitch);
        row.pitch.textFromValueFunction = [] (double value)
        {
            return juce::String ((value - 0.5) * 61.2, 1) + " st";
        };
        row.pitch.valueFromTextFunction = [] (const juce::String& text)
        {
            return 0.5 + text.getDoubleValue() / 61.2;
        };
        row.pitch.updateText();
        addAndMakeVisible (row.pitch);

        configureSmallSlider (row.decay, "Voice decay time.");
        row.decay.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 48, 14);
        row.decay.setNumDecimalPlacesToDisplay (2);
        row.decay.setTextValueSuffix (" s");
        row.decayAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "decay"), row.decay);
        addAndMakeVisible (row.decay);

        configureSmallSlider (row.level, "Voice output level.");
        row.level.setNumDecimalPlacesToDisplay (1);
        row.level.setTextValueSuffix (" dB");
        row.level.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 48, 14);
        row.level.setTooltip ("Voice level in dB.");
        addAndMakeVisible (row.level);
        row.levelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "level"), row.level);

        configureSmallSlider (row.pan, "Voice stereo pan position.");
        row.pan.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 48, 14);
        row.pan.setNumDecimalPlacesToDisplay (2);
        row.panAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "pan"), row.pan);
        row.pan.textFromValueFunction = [] (double value)
        {
            if (std::abs (value) < 0.005)
                return juce::String ("C");

            return (value < 0.0 ? "L" : "R") + juce::String (juce::roundToInt (std::abs (value) * 100.0));
        };
        row.pan.valueFromTextFunction = [] (const juce::String& text)
        {
            if (text.startsWithIgnoreCase ("L"))
                return -text.getTrailingIntValue() / 100.0;
            if (text.startsWithIgnoreCase ("R"))
                return text.getTrailingIntValue() / 100.0;
            if (text.startsWithIgnoreCase ("C"))
                return 0.0;
            return text.getDoubleValue();
        };
        row.pan.updateText();
        addAndMakeVisible (row.pan);

        row.waveform.addItemList (waveformChoices, 1);
        row.waveform.setTooltip ("Oscillator waveform: sine, triangle, saw, square, or pulse.");
        addAndMakeVisible (row.waveform);
        row.waveformAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            processor.parameters, fracture::trackParamId (track, "waveform"), row.waveform);

        row.oscillator2Waveform.addItemList (waveformChoices, 1);
        row.oscillator2Waveform.setTooltip ("Oscillator B waveform. Its pitch and level can be blended independently with oscillator A.");
        addAndMakeVisible (row.oscillator2Waveform);
        row.oscillator2WaveformAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            processor.parameters, fracture::trackParamId (track, "osc2Waveform"), row.oscillator2Waveform);

        row.filterMode.addItemList (filterModeChoices, 1);
        row.filterMode.setTooltip ("Select low-pass, band-pass or high-pass filter mode.");
        addAndMakeVisible (row.filterMode);
        row.filterModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            processor.parameters, fracture::trackParamId (track, "filterType"), row.filterMode);

        const auto configurePercent = [this, track] (juce::Slider& slider, const juce::String& tip)
        {
            configureSmallSlider (slider, "Voice " + juce::String (track + 1) + " " + tip);
            slider.setRange (0.0, 1.0, 0.01);
            slider.setNumDecimalPlacesToDisplay (0);
            addAndMakeVisible (slider);
        };
        configurePercent (row.fm, "FM amount.");
        configurePercent (row.noise, "noise oscillator level.");
        configureSmallSlider (row.tone, "Filter cutoff frequency.");
        row.tone.setTooltip ("Filter cutoff frequency. Turn resonance up for a sharper, more vocal filter peak.");
        row.tone.setNumDecimalPlacesToDisplay (0);
        row.tone.textFromValueFunction = [] (double value)
        {
            const auto hz = 120.0 + 17880.0 * value * value;
            return hz >= 1000.0 ? juce::String (hz / 1000.0, 1) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
        };
        row.tone.valueFromTextFunction = [] (const juce::String& text)
        {
            auto hz = text.getDoubleValue();
            if (text.containsIgnoreCase ("k")) hz *= 1000.0;
            return std::sqrt (juce::jlimit (0.0, 1.0, (hz - 120.0) / 17880.0));
        };
        configurePercent (row.oscillator1Level, "Oscillator A mix level.");
        configureSmallSlider (row.oscillator2Tune, "Oscillator B tuning in semitones.");
        row.oscillator2Tune.setNumDecimalPlacesToDisplay (1);
        row.oscillator2Tune.setTextValueSuffix (" st");
        configurePercent (row.oscillator2Level, "Oscillator B mix level.");
        configureSmallSlider (row.fmRatio, "Frequency modulation ratio from 0.5:1 to 8:1.");
        row.fmRatio.setNumDecimalPlacesToDisplay (2);
        row.fmRatio.setTextValueSuffix (":1");
        configurePercent (row.filterResonance, "Filter resonance.");
        configureSmallSlider (row.attack, "Amplitude envelope attack in milliseconds.");
        row.attack.setNumDecimalPlacesToDisplay (1);
        row.attack.setTextValueSuffix (" ms");
        addAndMakeVisible (row.oscillator1Level);
        addAndMakeVisible (row.oscillator2Tune);
        addAndMakeVisible (row.oscillator2Level);
        addAndMakeVisible (row.fmRatio);
        addAndMakeVisible (row.filterResonance);
        addAndMakeVisible (row.attack);
        row.oscillator1LevelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "osc1Level"), row.oscillator1Level);
        row.oscillator2LevelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "osc2Level"), row.oscillator2Level);
        row.oscillator2TuneAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "osc2Tune"), row.oscillator2Tune);
        row.fmRatioAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "fmRatio"), row.fmRatio);
        row.filterResonanceAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "filterResonance"), row.filterResonance);
        row.attackAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "attack"), row.attack);
        row.fmAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "fm"), row.fm);
        row.noiseAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "noise"), row.noise);
        row.toneAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, fracture::trackParamId (track, "tone"), row.tone);

        row.mute.setTooltip ("Mute this voice.");
        row.mute.setClickingTogglesState (true);
        addAndMakeVisible (row.mute);
        row.muteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            processor.parameters, fracture::trackParamId (track, "mute"), row.mute);

        for (int column = 0; column < static_cast<int> (row.steps.size()); ++column)
        {
            row.steps[static_cast<size_t> (column)] = std::make_unique<StepButton> (*this, track, column);
            addAndMakeVisible (*row.steps[static_cast<size_t> (column)]);
        }
    }

    synthVoiceLabel.setText ("ENVELOPE VOICE", juce::dontSendNotification);
    synthVoiceLabel.setFont (monoFont (8.5f, juce::Font::bold));
    synthVoiceLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (synthVoiceLabel);

    for (int i = 0; i < static_cast<int> (voiceNames.size()); ++i)
        synthVoiceChooser.addItem (voiceNames[static_cast<size_t> (i)], i + 1);

    synthVoiceChooser.setSelectedId (1, juce::dontSendNotification);
    synthVoiceChooser.setTooltip ("Choose the voice shown in the amplitude envelope editor. Selecting a voice also selects its sequencer lane.");
    synthVoiceChooser.onChange = [this]
    {
        const auto selected = juce::jlimit (0, FractureAudioProcessor::trackCount - 1,
                                            synthVoiceChooser.getSelectedId() - 1);
        selectStep (selected, selectedStep);
        envelopeEditor.setTrack (selected);
    };
    addAndMakeVisible (synthVoiceChooser);

    envelopeEditor.setTrack (0);
    envelopeEditor.setPalette (lookAndFeel.getPalette());
    addAndMakeVisible (envelopeEditor);

    constexpr std::array<const char*, 16> numberLabels {
        "01", "02", "03", "04", "05", "06", "07", "08", "09", "10", "11", "12", "13", "14", "15", "16"
    };
    for (int column = 0; column < static_cast<int> (stepNumbers.size()); ++column)
    {
        stepNumbers[static_cast<size_t> (column)].setText (numberLabels[static_cast<size_t> (column)], juce::dontSendNotification);
        stepNumbers[static_cast<size_t> (column)].setFont (labelFont (8.5f, juce::Font::bold));
        stepNumbers[static_cast<size_t> (column)].setJustificationType (juce::Justification::centred);
        addAndMakeVisible (stepNumbers[static_cast<size_t> (column)]);
    }

    const auto setDoubleClickDefault = [this] (juce::Slider& slider, const juce::String& parameterId)
    {
        if (auto* parameter = dynamic_cast<juce::RangedAudioParameter*> (processor.parameters.getParameter (parameterId)))
        {
            slider.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));
            slider.setTooltip (slider.getTooltip() + " Double-click to reset to its default value.");
        }
    };
    for (int index = 0; index < static_cast<int> (globalSliders.size()); ++index)
        setDoubleClickDefault (globalSliders[static_cast<size_t> (index)], globalParameterIds[static_cast<size_t> (index)]);
    setDoubleClickDefault (midiTranspose, "midiTranspose");
    setDoubleClickDefault (humanise, "humanise");
    setDoubleClickDefault (midiCcNumber, "midiCcNumber");
    constexpr std::array<const char*, 16> resettableTrackSliders {
        "length", "euclidHits", "euclidRotation", "pitch", "decay", "level", "pan", "fm",
        "noise", "tone", "osc1Level", "osc2Tune", "osc2Level", "fmRatio", "filterResonance", "attack"
    };
    for (int track = 0; track < FractureAudioProcessor::trackCount; ++track)
    {
        auto& row = rows[static_cast<size_t> (track)];
        const std::array<juce::Slider*, resettableTrackSliders.size()> sliders {
            &row.length, &row.euclideanHits, &row.euclideanRotation, &row.pitch, &row.decay, &row.level,
            &row.pan, &row.fm, &row.noise, &row.tone, &row.oscillator1Level, &row.oscillator2Tune,
            &row.oscillator2Level, &row.fmRatio, &row.filterResonance, &row.attack
        };
        for (size_t index = 0; index < sliders.size(); ++index)
            setDoubleClickDefault (*sliders[index], fracture::trackParamId (track, resettableTrackSliders[index]));
    }

    footer.setText ("SELECT STEP EDIT MODE  |  HOLD AND DRAG UP / DOWN TO DRAW VALUES  |  RIGHT-CLICK FOR FULL STEP OPTIONS  |  DOUBLE-CLICK KNOBS TO RESET", juce::dontSendNotification);
    footer.setFont (labelFont (9.0f, juce::Font::bold));
    footer.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (footer);

    // Set the initial size only after all row step controls exist. setSize()
    // calls resized() synchronously, which lays out every StepButton.
    setSize (1500, 900);
    setSynthView (false);
    setStepMode (2);
    selectStep (0, 0);
    updatePalette();
    updateStepWindow();
    startTimerHz (24);
}

FractureAudioProcessorEditor::~FractureAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void FractureAudioProcessorEditor::configureSmallSlider (juce::Slider& slider, const juce::String& tooltip, bool rotary)
{
    slider.setSliderStyle (rotary ? juce::Slider::RotaryHorizontalVerticalDrag : juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 48, 17);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
    slider.setVelocityBasedMode (false);
    slider.setTooltip (tooltip);
}

void FractureAudioProcessorEditor::setStepMode (int mode)
{
    stepMode = juce::jlimit (1, 9, mode);

    for (int i = 0; i < static_cast<int> (stepModeButtons.size()); ++i)
        stepModeButtons[static_cast<size_t> (i)].setToggleState (i + 1 == stepMode, juce::dontSendNotification);

    constexpr std::array<const char*, 9> modeNames { "TRIGGER", "VELOCITY", "PAN", "PITCH", "GATE", "CHANCE", "TIMING", "HITS", "CC" };

    if (! synthView && ! fxView && ! midiView)
        footer.setText ("PAINT " + juce::String (modeNames[static_cast<size_t> (stepMode - 1)])
                            + "  |  DRAG ACROSS STEPS TO PAINT  |  SHIFT = FINE  |  RIGHT-CLICK = EVENT MENU  |  DBL-CLICK = RESET",
                        juce::dontSendNotification);

    refreshStepButtons();
    refreshEventControls();
    repaint();
}

void FractureAudioProcessorEditor::selectStep (int track, int step)
{
    selectedTrack = juce::jlimit (0, FractureAudioProcessor::trackCount - 1, track);
    selectedStep = juce::jlimit (0, FractureAudioProcessor::maxSteps - 1, step);

    for (int row = 0; row < FractureAudioProcessor::trackCount; ++row)
        for (auto& stepButton : rows[static_cast<size_t> (row)].steps)
            if (stepButton != nullptr)
                stepButton->setSelected (row == selectedTrack && stepButton->getStepIndex() == selectedStep);

    synthVoiceChooser.setSelectedId (selectedTrack + 1, juce::dontSendNotification);
    envelopeEditor.setTrack (selectedTrack);
    refreshEventControls();
}

juce::String FractureAudioProcessorEditor::getSelectedStepName() const
{
    return "VOICE " + juce::String (selectedTrack + 1).paddedLeft ('0', 2)
         + "  /  STEP " + juce::String (selectedStep + 1).paddedLeft ('0', 3);
}

void FractureAudioProcessorEditor::refreshEventControls()
{
    const juce::ScopedValueSetter<bool> guard (updatingEventControls, true);
    const auto& palette = lookAndFeel.getPalette();
    const auto lane = fracture::ui::laneColour (palette, selectedTrack);
    const auto enabled = processor.getStepEnabled (selectedTrack, selectedStep);

    eventTitle.setText (getSelectedStepName(), juce::dontSendNotification);
    eventSubtitle.setText (enabled ? "ACTIVE HIT  /  EDIT VALUES BELOW"
                                   : "EMPTY STEP  /  EDIT A VALUE TO CREATE A HIT",
                           juce::dontSendNotification);

    const std::array<double, 8> values {
        processor.getStepVelocity (selectedTrack, selectedStep),
        processor.getStepPan (selectedTrack, selectedStep),
        static_cast<double> (processor.getStepPitchOffset (selectedTrack, selectedStep)),
        processor.getStepGate (selectedTrack, selectedStep),
        processor.getStepProbability (selectedTrack, selectedStep),
        static_cast<double> (processor.getStepMicrotiming (selectedTrack, selectedStep)),
        static_cast<double> (processor.getStepRatchets (selectedTrack, selectedStep)),
        static_cast<double> (processor.getStepCcValue (selectedTrack, selectedStep))
    };

    for (int i = 0; i < static_cast<int> (eventSliders.size()); ++i)
    {
        auto& slider = eventSliders[static_cast<size_t> (i)];
        slider.setValue (values[static_cast<size_t> (i)], juce::dontSendNotification);
        slider.updateText();
        slider.setColour (juce::Slider::rotarySliderFillColourId, lane);
        slider.setColour (juce::Slider::thumbColourId, lane.brighter (0.4f));
        slider.setEnabled (true);
    }

    eventClear.setEnabled (enabled);
    eventCopy.setEnabled (enabled);
    eventPaste.setEnabled (clipboard.valid);
    eventReset.setEnabled (enabled);
}

void FractureAudioProcessorEditor::resetSelectedEvent()
{
    auto& p = processor;
    const auto t = selectedTrack;
    const auto s = selectedStep;

    p.setStepVelocity (t, s, 0.82f);
    p.setStepProbability (t, s, 1.0f);
    p.setStepPan (t, s, 0.0f);
    p.setStepGate (t, s, 0.8f);
    p.setStepRatchets (t, s, 1);
    p.setStepMicrotiming (t, s, 0);
    p.setStepPitchOffset (t, s, 0);
    p.setStepCcValue (t, s, -1);
    p.setStepCondition (t, s, 1);
    p.setStepEnabled (t, s, true);

    refreshStepButtons();
    refreshEventControls();
}

void FractureAudioProcessorEditor::clearSelectedEvent()
{
    processor.setStepEnabled (selectedTrack, selectedStep, false);
    refreshStepButtons();
    refreshEventControls();
}

void FractureAudioProcessorEditor::copySelectedEvent()
{
    auto& p = processor;
    clipboard.valid = true;
    clipboard.enabled = p.getStepEnabled (selectedTrack, selectedStep);
    clipboard.velocity = p.getStepVelocity (selectedTrack, selectedStep);
    clipboard.probability = p.getStepProbability (selectedTrack, selectedStep);
    clipboard.pan = p.getStepPan (selectedTrack, selectedStep);
    clipboard.gate = p.getStepGate (selectedTrack, selectedStep);
    clipboard.ratchets = p.getStepRatchets (selectedTrack, selectedStep);
    clipboard.microtiming = p.getStepMicrotiming (selectedTrack, selectedStep);
    clipboard.pitch = p.getStepPitchOffset (selectedTrack, selectedStep);
    clipboard.cc = p.getStepCcValue (selectedTrack, selectedStep);
    clipboard.condition = p.getStepCondition (selectedTrack, selectedStep);
    eventPaste.setEnabled (true);
}

void FractureAudioProcessorEditor::pasteSelectedEvent()
{
    if (! clipboard.valid)
        return;

    auto& p = processor;
    const auto t = selectedTrack;
    const auto s = selectedStep;

    p.setStepVelocity (t, s, clipboard.velocity);
    p.setStepProbability (t, s, clipboard.probability);
    p.setStepPan (t, s, clipboard.pan);
    p.setStepGate (t, s, clipboard.gate);
    p.setStepRatchets (t, s, clipboard.ratchets);
    p.setStepMicrotiming (t, s, clipboard.microtiming);
    p.setStepPitchOffset (t, s, clipboard.pitch);
    p.setStepCcValue (t, s, clipboard.cc);
    p.setStepCondition (t, s, clipboard.condition);
    p.setStepEnabled (t, s, clipboard.enabled);

    refreshStepButtons();
    refreshEventControls();
}

FractureAudioProcessorEditor::StepButton* FractureAudioProcessorEditor::findStepButton (juce::Point<float> position)
{
    for (auto& row : rows)
        for (auto& step : row.steps)
            if (step != nullptr && step->getBounds().toFloat().contains (position))
                return step.get();

    return nullptr;
}

void FractureAudioProcessorEditor::refreshPlayhead()
{
    for (int track = 0; track < FractureAudioProcessor::trackCount; ++track)
    {
        const auto playhead = processor.getPlayheadStep (track);

        for (auto& step : rows[static_cast<size_t> (track)].steps)
            if (step != nullptr)
                step->setPlayhead (playhead == step->getStepIndex());
    }
}

bool FractureAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (acna::brandtheme::handleThemeKey (key))
    {
        brandModeActive = true;
        paramPaletteSeen = juce::jlimit (0, 4, juce::roundToInt (processor.parameters.getRawParameterValue ("palette")->load()));
        appliedBrandMode = -1;
        updatePalette();
        envelopeEditor.setPalette (lookAndFeel.getPalette());
        sendLookAndFeelChange();
        repaint();
        return true;
    }

    const auto character = key.getTextCharacter();
    const auto command = key.getModifiers().isCommandDown();

    if (command)
    {
        if (character == 'c' || character == 'C') { copySelectedEvent(); return true; }
        if (character == 'v' || character == 'V') { pasteSelectedEvent(); return true; }
        if (character >= '1' && character <= '4')
        {
            showPage (character - '1');
            return true;
        }
        return false;
    }

    const auto sequencer = ! synthView && ! fxView && ! midiView;

    if (sequencer && character >= '1' && character <= '9')
    {
        setStepMode (character - '0');
        return true;
    }

    if (sequencer && (character == 't' || character == 'T')) { setStepMode (1); return true; }
    if (sequencer && (character == 'r' || character == 'R')) { resetSelectedEvent(); return true; }

    if (key.getKeyCode() == juce::KeyPress::deleteKey || key.getKeyCode() == juce::KeyPress::backspaceKey)
    {
        clearSelectedEvent();
        return true;
    }

    return false;
}

void FractureAudioProcessorEditor::updatePalette()
{
    const auto nextPalette = juce::jlimit (0, 4, juce::roundToInt (processor.parameters.getRawParameterValue ("palette")->load()));

    // Brand System V1 is the default surface. Choosing one of the five classic
    // palettes hands control back to the product palette chooser.
    if (brandModeActive)
    {
        if (paramPaletteSeen < 0)
            paramPaletteSeen = nextPalette;
        else if (nextPalette != paramPaletteSeen)
        {
            brandModeActive = false;
            paletteIndex = -1;
        }
    }

    if (brandModeActive)
    {
        const auto brandMode = static_cast<int> (acna::brandtheme::currentMode);
        if (appliedBrandMode == brandMode)
            return;
        appliedBrandMode = brandMode;
        lookAndFeel.setBrandMode (acna::brandtheme::currentMode);
    }
    else
    {
        if (nextPalette == paletteIndex)
            return;
        paletteIndex = nextPalette;
        lookAndFeel.setPalette (paletteIndex);
    }
    for (auto& slider : globalSliders)
        slider.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
    for (auto& row : rows)
    {
        row.length.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
        row.pitch.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
        row.decay.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
        row.level.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
        row.pan.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
        row.fm.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
        row.noise.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
        row.tone.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
        row.oscillator1Level.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
        row.oscillator2Level.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
        row.oscillator2Tune.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
        row.fmRatio.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
        row.filterResonance.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
        row.attack.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
    }
    title.setColour (juce::Label::textColourId, lookAndFeel.getPalette().text);
    brand.setColour (juce::Label::textColourId, lookAndFeel.getPalette().accent);
    versionLabel.setColour (juce::Label::textColourId, lookAndFeel.getPalette().muted);
    subtitle.setColour (juce::Label::textColourId, lookAndFeel.getPalette().muted);
    status.setColour (juce::Label::textColourId, lookAndFeel.getPalette().muted);
    tempoReadout.setColour (juce::Label::textColourId, lookAndFeel.getPalette().secondary);
    syncReadout.setColour (juce::Label::textColourId, lookAndFeel.getPalette().accent);
    stepWindowLabel.setColour (juce::Label::textColourId, lookAndFeel.getPalette().accent);
    sectionEyebrow.setColour (juce::Label::textColourId, lookAndFeel.getPalette().accent);
    sectionTitle.setColour (juce::Label::textColourId, lookAndFeel.getPalette().text);
    sectionSubtitle.setColour (juce::Label::textColourId, lookAndFeel.getPalette().muted);
    eventTitle.setColour (juce::Label::textColourId, lookAndFeel.getPalette().text);
    eventSubtitle.setColour (juce::Label::textColourId, lookAndFeel.getPalette().muted);
    for (auto& label : eventLabels)
        label.setColour (juce::Label::textColourId, lookAndFeel.getPalette().muted);
    footer.setColour (juce::Label::textColourId, lookAndFeel.getPalette().muted);
    for (auto& slider : eventSliders)
        slider.setColour (juce::Slider::textBoxBackgroundColourId, lookAndFeel.getPalette().panel);
    envelopeEditor.setPalette (lookAndFeel.getPalette());
    refreshEventControls();
    refreshStepButtons();
    repaint();
}

void FractureAudioProcessorEditor::updateStepWindow()
{
    const auto start = juce::jlimit (0, 240, juce::roundToInt (stepWindow.getValue()));
    stepWindowLabel.setText ("WINDOW  " + juce::String (start + 1).paddedLeft ('0', 3) + "-" + juce::String (start + 16).paddedLeft ('0', 3), juce::dontSendNotification);
    for (auto& row : rows)
        for (int column = 0; column < static_cast<int> (row.steps.size()); ++column)
            if (row.steps[static_cast<size_t> (column)] != nullptr)
                row.steps[static_cast<size_t> (column)]->setStep (start + column);
    for (int column = 0; column < static_cast<int> (stepNumbers.size()); ++column)
        stepNumbers[static_cast<size_t> (column)].setText (juce::String (start + column + 1).paddedLeft ('0', 3), juce::dontSendNotification);
}

void FractureAudioProcessorEditor::timerCallback()
{
    updatePalette();
    refreshPlayhead();
    tempoReadout.setText (juce::String (processor.getEffectiveTempo(), 1) + " BPM", juce::dontSendNotification);
    const auto hostTempo = processor.isHostTempoActive();
    globalSliders[0].setEnabled (! hostTempo);
    globalSliders[0].setTooltip (hostTempo
        ? "The DAW is supplying tempo. Turn off TEMPO SYNC (or DAW SYNC during playback) to edit local tempo. Double-click to reset to default."
        : globalTooltips[0] + " Double-click to reset to its default value.");
    const auto tempoSource = processor.isHostTempoActive() ? "HOST BPM" : "LOCAL BPM";
    const auto transport = processor.isHostTransportActive() ? "DAW PLAYING"
        : (playButton.getToggleState() ? "INTERNAL RUN"
            : (dawSyncButton.getToggleState() ? "WAITING FOR DAW" : "STOPPED"));
    syncReadout.setText (juce::String (tempoSource) + "  |  " + transport, juce::dontSendNotification);
}

void FractureAudioProcessorEditor::refreshStepButtons()
{
    for (auto& row : rows)
        for (auto& step : row.steps)
            if (step != nullptr)
                step->refresh();
}

void FractureAudioProcessorEditor::showPage (int page)
{
    switch (juce::jlimit (0, 3, page))
    {
        case 0: setSynthView (false); break;
        case 1: setSynthView (true); break;
        case 2: setFxView (true); break;
        case 3: setMidiView (true); break;
        default: break;
    }
}

void FractureAudioProcessorEditor::setSynthView (bool enabled)
{
    synthView = enabled;
    fxView = false;
    midiView = false;
    updatePageVisibility();
}

void FractureAudioProcessorEditor::setFxView (bool enabled)
{
    fxView = enabled;
    synthView = false;
    midiView = false;
    updatePageVisibility();
}

void FractureAudioProcessorEditor::setMidiView (bool enabled)
{
    midiView = enabled;
    synthView = false;
    fxView = false;
    updatePageVisibility();
}

void FractureAudioProcessorEditor::updatePageVisibility()
{
    const auto sequencer = ! synthView && ! fxView && ! midiView;
    sequencerTab.setToggleState (sequencer, juce::dontSendNotification);
    synthTab.setToggleState (synthView, juce::dontSendNotification);
    fxTab.setToggleState (fxView, juce::dontSendNotification);
    midiTab.setToggleState (midiView, juce::dontSendNotification);

    for (int index = 0; index < static_cast<int> (globalSliders.size()); ++index)
    {
        const auto visible = sequencer ? index < 5 : (fxView && index >= 5);
        globalSliders[static_cast<size_t> (index)].setVisible (visible);
        globalLabels[static_cast<size_t> (index)].setVisible (visible);
    }
    paletteChooser.setVisible (true);
    paletteLabel.setVisible (true);
    styleChooser.setVisible (sequencer);
    styleLabel.setVisible (sequencer);
    patternModeLabel.setVisible (midiView);
    patternModeChooser.setVisible (midiView);
    midiRootLabel.setVisible (midiView);
    midiScaleLabel.setVisible (midiView);
    midiOutButton.setVisible (midiView);
    midiTransposeLabel.setVisible (midiView);
    midiTranspose.setVisible (midiView);
    midiRootChooser.setVisible (midiView);
    midiScaleChooser.setVisible (midiView);
    humaniseLabel.setVisible (midiView);
    humanise.setVisible (midiView);
    midiCcNumberLabel.setVisible (midiView);
    midiCcNumber.setVisible (midiView);
    delayDivisionChooser.setVisible (fxView);
    delayDivisionLabel.setVisible (fxView);
    driveModeChooser.setVisible (fxView);
    driveModeLabel.setVisible (fxView);
    for (auto* button : { &playButton, &tempoSyncButton, &dawSyncButton, &generateButton, &mutateButton, &renderButton })
        button->setVisible (sequencer);
    panicButton.setVisible (true);
    stepWindow.setVisible (sequencer);
    stepWindowLabel.setVisible (sequencer);
    sectionEyebrow.setVisible (true);
    sectionTitle.setVisible (true);
    sectionSubtitle.setVisible (true);
    synthVoiceLabel.setVisible (synthView);
    synthVoiceChooser.setVisible (synthView);
    envelopeEditor.setVisible (synthView);
    eventTitle.setVisible (sequencer);
    eventSubtitle.setVisible (sequencer);
    for (auto& button : stepModeButtons)
        button.setVisible (sequencer);
    for (auto& slider : eventSliders)
        slider.setVisible (sequencer);
    for (auto& label : eventLabels)
        label.setVisible (sequencer);
    for (auto* button : { &eventReset, &eventClear, &eventCopy, &eventPaste })
        button->setVisible (sequencer);
    if (sequencer)
    {
        sectionEyebrow.setText ("STEP EDITOR", juce::dontSendNotification);
        sectionTitle.setText ("POLYMETRIC SEQUENCER", juce::dontSendNotification);
        sectionSubtitle.setText ("EIGHT LANES / INDEPENDENT 1-256 STEP CYCLES / DIRECT EVENT PAINTING", juce::dontSendNotification);
    }
    else if (synthView)
    {
        sectionEyebrow.setText ("SYNTH ENGINE", juce::dontSendNotification);
        sectionTitle.setText ("VOICE ARCHITECTURE", juce::dontSendNotification);
        sectionSubtitle.setText ("DUAL OSCILLATORS / FM / FILTER / AMP ENVELOPE / LEVEL AND PAN", juce::dontSendNotification);
    }
    else if (fxView)
    {
        sectionEyebrow.setText ("MASTER FX", juce::dontSendNotification);
        sectionTitle.setText ("OUTPUT PROCESSING", juce::dontSendNotification);
        sectionSubtitle.setText ("DRIVE / PUNCH / CRUSH / REVERB / DELAY / LIMITER", juce::dontSendNotification);
    }
    else if (midiView)
    {
        sectionEyebrow.setText ("MIDI / GENERATION", juce::dontSendNotification);
        sectionTitle.setText ("VOICE ROUTING", juce::dontSendNotification);
        sectionSubtitle.setText ("NOTES / CHANNELS / EUCLIDEAN RHYTHMS / SCALES", juce::dontSendNotification);
    }

    footer.setText (synthView
        ? "SYNTH ENGINE  |  8 INDEPENDENT VOICES  |  DRAG A / D / S / R ENVELOPE HANDLES  |  SHIFT = FINE"
        : (fxView
            ? "MASTER FX  |  DRIVE, PUNCH, BIT CRUSH, LIMITER, REVERB AND TEMPO-SYNCED STEREO DELAY"
            : (midiView
                ? "MIDI / GENERATION  |  PER-VOICE NOTE AND CHANNEL  |  EUCLIDEAN HITS / ROTATION  |  SCALE LOCK AND PER-STEP CC"
                : "PAINT MODE  |  DRAG ACROSS STEPS  |  SHIFT = FINE  |  RIGHT-CLICK = EVENT MENU  |  DOUBLE-CLICK = RESET")),
        juce::dontSendNotification);
    for (auto& number : stepNumbers)
        number.setVisible (sequencer);
    for (auto& row : rows)
    {
        row.name.setVisible (sequencer || synthView || midiView);
        row.engine.setVisible (sequencer || synthView);
        row.midiNote.setVisible (midiView);
        row.midiChannel.setVisible (midiView);
        row.euclideanHits.setVisible (midiView);
        row.euclideanRotation.setVisible (midiView);
        row.length.setVisible (sequencer || midiView);
        row.rate.setVisible (sequencer || midiView);
        row.mute.setVisible (sequencer);
        row.pitch.setVisible (synthView);
        row.decay.setVisible (synthView);
        row.level.setVisible (synthView);
        row.pan.setVisible (synthView);
        row.pitchLabel.setVisible (false);
        row.decayLabel.setVisible (false);
        row.levelLabel.setVisible (false);
        row.panLabel.setVisible (false);
        row.waveform.setVisible (synthView);
        row.oscillator2Waveform.setVisible (synthView);
        row.filterMode.setVisible (synthView);
        row.fm.setVisible (synthView);
        row.noise.setVisible (synthView);
        row.tone.setVisible (synthView);
        row.oscillator1Level.setVisible (synthView);
        row.oscillator2Tune.setVisible (synthView);
        row.oscillator2Level.setVisible (synthView);
        row.fmRatio.setVisible (synthView);
        row.filterResonance.setVisible (synthView);
        row.attack.setVisible (synthView);
        row.fmLabel.setVisible (false);
        row.noiseLabel.setVisible (false);
        row.toneLabel.setVisible (false);
        row.oscillator1LevelLabel.setVisible (false);
        row.oscillator2TuneLabel.setVisible (false);
        row.oscillator2LevelLabel.setVisible (false);
        row.fmRatioLabel.setVisible (false);
        row.filterResonanceLabel.setVisible (false);
        row.attackLabel.setVisible (false);
        for (auto& step : row.steps)
            if (step != nullptr)
                step->setVisible (sequencer);
    }

    if (sequencer)
        setStepMode (stepMode);

    resized();
    repaint();
}

void FractureAudioProcessorEditor::showSizeMenu()
{
    juce::PopupMenu menu;
    for (int percent = 40; percent <= 200; percent += 10)
    {
        menu.addItem (percent, juce::String (percent) + "%", true,
                      std::abs (uiScale - static_cast<float> (percent) / 100.0f) < 0.035f);
    }
    juce::Component::SafePointer<FractureAudioProcessorEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&sizeButton), [safe] (int result)
    {
        if (safe == nullptr || result < 40 || result > 200 || result % 10 != 0)
            return;
        const auto scale = static_cast<float> (result) / 100.0f;
        safe->setSize (juce::roundToInt (1640.0f * scale), juce::roundToInt (960.0f * scale));
    });
}

void FractureAudioProcessorEditor::showRenderMenu()
{
    juce::PopupMenu barsMenu;
    for (const auto bars : { 1, 2, 4, 8, 16 })
        barsMenu.addItem (bars, juce::String (bars) + (bars == 1 ? " bar" : " bars"));

    juce::PopupMenu menu;
    menu.addSubMenu ("Bars at active project tempo", barsMenu);
    juce::Component::SafePointer<FractureAudioProcessorEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&renderButton), [safe] (int bars)
    {
        if (safe != nullptr && (bars == 1 || bars == 2 || bars == 4 || bars == 8 || bars == 16))
            safe->startAudioRender (bars);
    });
}

void FractureAudioProcessorEditor::startAudioRender (int bars)
{
    if (renderThreadPool.getNumJobs() > 0)
        return;

    renderButton.setEnabled (false);
    renderButton.setButtonText ("CHOOSE FILE");
    const auto defaultName = "FRACTURE-" + juce::String (bars) + (bars == 1 ? "-bar.wav" : "-bars.wav");
    const auto defaultFile = acna::userpaths::renders ("FRACTURE").getChildFile (defaultName);
    renderFileChooser = std::make_unique<juce::FileChooser> ("Render FRACTURE audio", defaultFile, "*.wav");
    juce::Component::SafePointer<FractureAudioProcessorEditor> safe (this);
    renderFileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                      | juce::FileBrowserComponent::canSelectFiles
                                      | juce::FileBrowserComponent::warnAboutOverwriting,
                                    [safe, bars] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr)
            return;
        const auto destination = chooser.getResult();
        safe->renderFileChooser.reset();
        if (destination == juce::File {})
        {
            safe->renderButton.setButtonText ("RENDER WAV");
            safe->renderButton.setEnabled (true);
            return;
        }

        safe->renderButton.setButtonText ("RENDERING...");
        safe->renderButton.setEnabled (false);
        auto* job = new AudioRenderJob (*safe, destination, bars);
        safe->renderThreadPool.addJob (job, true);
    });
}

void FractureAudioProcessorEditor::audioRenderFinished (bool success, const juce::File& file, const juce::String& message)
{
    renderButton.setButtonText ("RENDER WAV");
    renderButton.setEnabled (true);
    juce::AlertWindow::showMessageBoxAsync (success ? juce::AlertWindow::InfoIcon : juce::AlertWindow::WarningIcon,
                                            "FRACTURE WAV Render",
                                            success ? message + "\n\nSaved to:\n" + file.withFileExtension ("wav").getFullPathName()
                                                    : message);
}

void FractureAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto& p = lookAndFeel.getPalette();
    const auto s = [this] (float value) { return value * uiScale; };
    const auto width = static_cast<float> (getWidth());
    const auto height = static_cast<float> (getHeight());
    const auto footerTop = height - s (designFooterHeight);

    g.fillAll (p.background);

    if (acna::brandtheme::palette().technical)
    {
        auto tech = getLocalBounds().toFloat();
        acna::brandtheme::drawTechnicalGrid (g, tech, p.grid, 28.0f, 0.30f);
        acna::brandtheme::drawCalibrationMarks (g, tech.removeFromBottom (18.0f),
                                                p.muted, 40, 0.55f);
    }

    // Suite-style flat header.
    g.setColour (p.panel);
    g.fillRect (0.0f, 0.0f, width, s (designHeaderHeight));
    g.setColour (p.grid.withAlpha (0.9f));
    g.drawHorizontalLine (juce::roundToInt (s (designHeaderHeight)), 0.0f, width);
    g.setColour (p.accent);
    g.fillRect (s (24.0f), s (64.0f), s (64.0f), s (2.0f));

    acna::brand::drawMark (g, juce::Rectangle<float> (s (24.0f), s (12.0f), s (24.0f), s (24.0f)),
                           p.accent, p.accent);

    if (synthView)
    {
        drawPanel (g, { s (16.0f), s (84.0f), width - s (32.0f), footerTop - s (84.0f) },
                   p.grid, p.grid.withAlpha (0.8f), s (6.0f));
        const auto tableTop = s (172.0f);
        const auto rowHeight = (footerTop - s (190.0f) - s (10.0f) - tableTop)
                             / static_cast<float> (FractureAudioProcessor::trackCount);
        constexpr std::array<const char*, 18> headings {
            "VOICE", "DRUM MODEL", "OSC A WAVE", "TUNE", "A LEVEL", "OSC B WAVE", "B TUNE", "B LEVEL",
            "FM DEPTH", "FM RATIO", "NOISE", "CUTOFF", "RESONANCE", "FILTER MODE", "ATTACK", "DECAY", "LEVEL", "PAN"
        };
        g.setFont (monoFont (s (8.4f), juce::Font::bold));
        g.setColour (p.muted);
        g.drawText (headings[0], static_cast<int> (s (25.0f)), static_cast<int> (s (146.0f)), static_cast<int> (s (112.0f)), static_cast<int> (s (20.0f)), juce::Justification::centredLeft);
        g.drawText (headings[1], static_cast<int> (s (145.0f)), static_cast<int> (s (146.0f)), static_cast<int> (s (151.0f)), static_cast<int> (s (20.0f)), juce::Justification::centred);
        g.drawText (headings[2], static_cast<int> (s (305.0f)), static_cast<int> (s (146.0f)), static_cast<int> (s (131.0f)), static_cast<int> (s (20.0f)), juce::Justification::centred);
        const auto sliderStart = s (444.0f);
        const auto sliderWidth = (width - sliderStart - s (24.0f)) / 15.0f;
        for (int column = 3; column < static_cast<int> (headings.size()); ++column)
        {
            const auto index = column - 3;
            const auto x = sliderStart + static_cast<float> (index) * sliderWidth;
            g.drawText (headings[static_cast<size_t> (column)], static_cast<int> (x), static_cast<int> (s (146.0f)),
                        static_cast<int> (sliderWidth), static_cast<int> (s (20.0f)), juce::Justification::centred);
        }
        for (int track = 0; track < FractureAudioProcessor::trackCount; ++track)
        {
            const auto top = tableTop + static_cast<float> (track) * rowHeight;
            g.setColour (track % 2 == 0 ? p.panel : p.panel.withAlpha (0.70f));
            g.fillRoundedRectangle (s (19.0f), top + s (1.0f), width - s (38.0f), rowHeight - s (2.0f), s (5.0f));
            g.setColour (p.grid.withAlpha (0.75f));
            g.drawHorizontalLine (static_cast<int> (top + rowHeight), s (24.0f), width - s (24.0f));
            g.setColour (fracture::ui::laneColour (p, track).withAlpha (0.8f));
            g.fillRoundedRectangle (s (21.0f), top + rowHeight * 0.25f, s (2.0f), rowHeight * 0.5f, s (1.0f));
        }
    }
    else if (fxView)
    {
        drawPanel (g, { s (16.0f), s (84.0f), width - s (32.0f), footerTop - s (84.0f) },
                   p.grid, p.grid.withAlpha (0.8f), s (6.0f));
        const auto left = s (16.0f);
        const auto gap = s (10.0f);
        const auto cardWidth = (width - s (32.0f) - 2.0f * gap) / 3.0f;
        const auto cardTop = s (150.0f);
        const auto cardHeight = (footerTop - cardTop - gap) / 2.0f;
        constexpr std::array<const char*, 6> groupNames { "DRIVE", "PUNCH COMPRESSOR", "BIT CRUSHER", "MASTER / LIMITER", "REVERB", "STEREO DELAY" };
        constexpr std::array<const char*, 6> groupDescriptions {
            "Choose a curve and blend clean with saturation.", "Set detector threshold and time constants.",
            "Adjust quantization depth and sample-rate reduction.", "Set output gain and limiter recovery.",
            "Shape decay, damping and stereo image.", "Set synced time, repeats, tone and stereo spread."
        };
        for (int card = 0; card < 6; ++card)
        {
            const auto column = card % 3;
            const auto row = card / 3;
            const auto x = left + column * (cardWidth + gap);
            const auto y = cardTop + row * (cardHeight + gap);
            g.setColour (card % 2 == 0 ? p.panel : p.panel.withAlpha (0.86f));
            g.fillRoundedRectangle (x + s (2.0f), y, cardWidth - s (4.0f), cardHeight - s (3.0f), s (8.0f));
            g.setColour (p.grid.withAlpha (0.7f));
            g.drawRoundedRectangle (x + s (2.0f), y, cardWidth - s (4.0f), cardHeight - s (3.0f), s (8.0f), s (1.0f));
            g.setColour (p.accent.withAlpha (0.8f));
            g.fillRoundedRectangle (x + s (12.0f), y + s (14.0f), s (3.0f), s (25.0f), s (1.5f));
            g.setColour (p.text);
            g.setFont (labelFont (s (13.0f), juce::Font::bold));
            g.drawText (groupNames[static_cast<size_t> (card)], static_cast<int> (x + s (23.0f)), static_cast<int> (y + s (11.0f)),
                        static_cast<int> (cardWidth - s (36.0f)), static_cast<int> (s (22.0f)), juce::Justification::centredLeft);
            g.setColour (p.muted);
            g.setFont (labelFont (s (9.0f)));
            g.drawText (groupDescriptions[static_cast<size_t> (card)], static_cast<int> (x + s (15.0f)), static_cast<int> (y + s (39.0f)),
                        static_cast<int> (cardWidth - s (30.0f)), static_cast<int> (s (18.0f)), juce::Justification::centredLeft);
        }
    }
    else if (midiView)
    {
        drawPanel (g, { s (16.0f), s (84.0f), width - s (32.0f), footerTop - s (84.0f) },
                   p.grid, p.grid.withAlpha (0.8f), s (6.0f));
        g.setColour (p.muted);
        g.setFont (monoFont (s (9.0f), juce::Font::bold));
        g.drawText ("VOICE", static_cast<int> (s (25.0f)), static_cast<int> (s (204.0f)), static_cast<int> (s (112.0f)), static_cast<int> (s (22.0f)), juce::Justification::centredLeft);
        g.drawText ("MIDI NOTE", static_cast<int> (s (150.0f)), static_cast<int> (s (204.0f)), static_cast<int> (s (150.0f)), static_cast<int> (s (22.0f)), juce::Justification::centred);
        g.drawText ("CHANNEL", static_cast<int> (s (310.0f)), static_cast<int> (s (204.0f)), static_cast<int> (s (100.0f)), static_cast<int> (s (22.0f)), juce::Justification::centred);
        g.drawText ("CYCLE", static_cast<int> (s (420.0f)), static_cast<int> (s (204.0f)), static_cast<int> (s (82.0f)), static_cast<int> (s (22.0f)), juce::Justification::centred);
        g.drawText ("RATE", static_cast<int> (s (515.0f)), static_cast<int> (s (204.0f)), static_cast<int> (s (90.0f)), static_cast<int> (s (22.0f)), juce::Justification::centred);
        g.drawText ("EUCLIDEAN HITS", static_cast<int> (s (620.0f)), static_cast<int> (s (204.0f)), static_cast<int> (s (150.0f)), static_cast<int> (s (22.0f)), juce::Justification::centred);
        g.drawText ("ROTATION", static_cast<int> (s (785.0f)), static_cast<int> (s (204.0f)), static_cast<int> (s (145.0f)), static_cast<int> (s (22.0f)), juce::Justification::centred);
        const auto tableTop = s (230.0f);
        const auto rowHeight = (footerTop - tableTop) / static_cast<float> (FractureAudioProcessor::trackCount);
        for (int track = 0; track < FractureAudioProcessor::trackCount; ++track)
        {
            const auto top = tableTop + static_cast<float> (track) * rowHeight;
            g.setColour (track % 2 == 0 ? p.panel : p.panel.withAlpha (0.70f));
            g.fillRoundedRectangle (s (19.0f), top + s (1.0f), width - s (38.0f), rowHeight - s (2.0f), s (5.0f));
            g.setColour (p.grid.withAlpha (0.75f));
            g.drawHorizontalLine (static_cast<int> (top + rowHeight), s (24.0f), width - s (24.0f));
            g.setColour (fracture::ui::laneColour (p, track).withAlpha (0.8f));
            g.fillRoundedRectangle (s (21.0f), top + rowHeight * 0.25f, s (2.0f), rowHeight * 0.5f, s (1.0f));
        }
    }
    else
    {
        // Transport / generator strip.
        drawPanel (g, { s (16.0f), s (82.0f), width - s (32.0f), s (112.0f) }, p.panel, p.grid, s (6.0f));

        // Sequencer body.
        drawPanel (g, { s (16.0f), s (202.0f), width - s (32.0f), footerTop - s (202.0f) - s (8.0f) },
                   p.panel.withAlpha (0.55f), p.grid, s (6.0f));

        // Paint mode bar.
        const auto modeBar = juce::Rectangle<float> (s (24.0f), s (248.0f), width - s (48.0f), s (34.0f));
        drawPanel (g, modeBar, p.raised.withAlpha (0.6f), p.grid, s (4.0f));

        // Event inspector.
        const auto inspectorTop = footerTop - s (designInspectorHeight);
        const auto inspector = juce::Rectangle<float> (s (24.0f), inspectorTop, width - s (48.0f), s (designInspectorHeight - 10));
        drawPanel (g, inspector, p.raised, p.grid, s (7.0f));
        g.setColour (fracture::ui::laneColour (p, selectedTrack));
        g.fillRoundedRectangle (inspector.getX(), inspector.getY(), s (3.0f), inspector.getHeight(), s (1.5f));

        // Lane table.
        const auto tableTop = s (designTableTop);
        const auto tableBottom = inspector.getY() - s (designInspectorGap);
        const auto rowHeight = (tableBottom - tableTop) / static_cast<float> (FractureAudioProcessor::trackCount);

        g.setColour (p.muted);
        g.setFont (monoFont (s (8.0f), juce::Font::bold));
        const auto labelRow = juce::roundToInt (s (284.0f));
        const auto labelHeight = juce::roundToInt (s (14.0f));
        g.drawText ("VOICE", juce::roundToInt (s (30.0f)), labelRow, juce::roundToInt (s (100.0f)), labelHeight, juce::Justification::centredLeft, false);
        g.drawText ("ENGINE", juce::roundToInt (s (135.0f)), labelRow, juce::roundToInt (s (150.0f)), labelHeight, juce::Justification::centredLeft, false);
        g.drawText ("CYCLE", juce::roundToInt (s (291.0f)), labelRow, juce::roundToInt (s (58.0f)), labelHeight, juce::Justification::centred, false);
        g.drawText ("RATE", juce::roundToInt (s (353.0f)), labelRow, juce::roundToInt (s (66.0f)), labelHeight, juce::Justification::centred, false);
        g.drawText ("MUTE", juce::roundToInt (s (423.0f)), labelRow, juce::roundToInt (s (36.0f)), labelHeight, juce::Justification::centred, false);

        for (int track = 0; track < FractureAudioProcessor::trackCount; ++track)
        {
            const auto top = tableTop + static_cast<float> (track) * rowHeight;
            const auto row = juce::Rectangle<float> (s (16.0f), top + s (1.0f), width - s (32.0f), rowHeight - s (2.0f));

            g.setColour (track % 2 == 0 ? p.panel : p.panel.withAlpha (0.62f));
            g.fillRoundedRectangle (row, s (5.0f));

            g.setColour (p.grid.withAlpha (0.6f));
            g.drawHorizontalLine (static_cast<int> (top + rowHeight), s (24.0f), width - s (24.0f));

            g.setColour (fracture::ui::laneColour (p, track).withAlpha (0.9f));
            g.fillRoundedRectangle (s (19.0f), top + rowHeight * 0.24f, s (3.0f), rowHeight * 0.52f, s (1.5f));
        }

        // Beat and bar guides over the step area.
        const auto stepsX = s (designStepsX);
        const auto stepWidth = (width - stepsX - s (24.0f)) / 16.0f;
        for (int column = 1; column < 16; ++column)
        {
            const auto x = stepsX + static_cast<float> (column) * stepWidth;
            g.setColour (p.grid.withAlpha (column % 4 == 0 ? 0.55f : 0.18f));
            g.drawVerticalLine (juce::roundToInt (x), tableTop, tableBottom);
        }

        g.setColour (p.grid.withAlpha (0.55f));
        g.drawVerticalLine (juce::roundToInt (stepsX - s (8.0f)), tableTop, tableBottom);
    }

    // Footer.
    g.setColour (p.panel);
    g.fillRect (0.0f, footerTop, width, s (designFooterHeight));
    g.setColour (p.grid);
    g.drawHorizontalLine (juce::roundToInt (footerTop), 0.0f, width);
    g.setColour (p.accent);
    g.fillRect (s (24.0f), footerTop + s (13.0f), s (3.0f), s (3.0f));

    g.setColour (p.muted.withAlpha (0.7f));
    for (int line = 0; line < 3; ++line)
    {
        const auto inset = s (7.0f + static_cast<float> (line) * 5.0f);
        g.drawLine (width - inset, height - s (7.0f), width - s (7.0f), height - inset, s (1.2f));
    }
}

void FractureAudioProcessorEditor::resized()
{
    const auto width = getWidth();
    const auto height = getHeight();
    const auto nextScale = juce::jlimit (0.40f, 2.00f, juce::jmin (static_cast<float> (width) / 1640.0f,
                                                                      static_cast<float> (height) / 960.0f));
    const auto scaleRatio = nextScale / juce::jmax (0.01f, previousUiScale);
    uiScale = nextScale;
    previousUiScale = nextScale;
    lookAndFeel.setUiScale (uiScale);
    const auto s = [this] (int value) { return juce::roundToInt (static_cast<float> (value) * uiScale); };
    const auto scaleLabel = [scaleRatio] (juce::Label& label)
    {
        auto font = label.getFont();
        label.setFont (font.withHeight (font.getHeight() * scaleRatio));
    };

    scaleLabel (title); scaleLabel (brand); scaleLabel (versionLabel); scaleLabel (subtitle);
    scaleLabel (status); scaleLabel (tempoReadout); scaleLabel (syncReadout);
    scaleLabel (styleLabel); scaleLabel (paletteLabel); scaleLabel (delayDivisionLabel); scaleLabel (driveModeLabel);
    scaleLabel (patternModeLabel); scaleLabel (midiRootLabel); scaleLabel (midiScaleLabel);
    scaleLabel (midiTransposeLabel); scaleLabel (humaniseLabel); scaleLabel (midiCcNumberLabel);
    scaleLabel (stepWindowLabel); scaleLabel (footer); scaleLabel (synthVoiceLabel);
    scaleLabel (sectionEyebrow); scaleLabel (sectionTitle); scaleLabel (sectionSubtitle);
    scaleLabel (eventTitle); scaleLabel (eventSubtitle);
    for (auto& label : globalLabels) scaleLabel (label);
    for (auto& label : stepNumbers) scaleLabel (label);
    for (auto& label : eventLabels) scaleLabel (label);
    for (auto& row : rows)
    {
        scaleLabel (row.name); scaleLabel (row.pitchLabel); scaleLabel (row.decayLabel);
        scaleLabel (row.levelLabel); scaleLabel (row.panLabel); scaleLabel (row.fmLabel);
        scaleLabel (row.noiseLabel); scaleLabel (row.toneLabel);
        scaleLabel (row.oscillator1LevelLabel); scaleLabel (row.oscillator2TuneLabel);
        scaleLabel (row.oscillator2LevelLabel); scaleLabel (row.fmRatioLabel);
        scaleLabel (row.filterResonanceLabel); scaleLabel (row.attackLabel);
    }

    title.setBounds (s (56), s (8), s (260), s (34));
    brand.setBounds (s (58), s (40), s (140), s (12));
    subtitle.setBounds (s (190), s (40), s (330), s (12));
    status.setBounds (s (28), s (57), s (300), s (10));
    versionLabel.setBounds (width - s (88), s (56), s (60), s (10));
    tempoReadout.setBounds (width - s (170), s (12), s (140), s (26));
    syncReadout.setBounds (width - s (300), s (42), s (270), s (14));

    sequencerTab.setBounds (s (555), s (26), s (100), s (32));
    synthTab.setBounds (s (661), s (26), s (80), s (32));
    fxTab.setBounds (s (747), s (26), s (58), s (32));
    midiTab.setBounds (s (811), s (26), s (95), s (32));
    sizeButton.setBounds (s (912), s (26), s (55), s (32));
    panicButton.setBounds (s (973), s (26), s (75), s (32));
    paletteLabel.setBounds (s (1056), s (16), s (100), s (14));
    paletteChooser.setBounds (s (1056), s (32), s (100), s (32));

    constexpr int sliderStart = 22;
    constexpr int sliderWidth = 67;
    constexpr int sliderGap = 1;
    const int sequencerRightX = sliderStart + 5 * (sliderWidth + sliderGap) + 4;
    for (int index = 0; index < static_cast<int> (globalSliders.size()); ++index)
    {
        auto& slider = globalSliders[static_cast<size_t> (index)];
        if (! fxView && index < 5)
        {
            const auto x = sliderStart + index * (sliderWidth + sliderGap);
            globalLabels[static_cast<size_t> (index)].setBounds (s (x), s (84), s (sliderWidth), s (16));
            slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, s (58), s (17));
            slider.setBounds (s (x), s (100), s (sliderWidth), s (94));
        }
    }

    styleLabel.setBounds (s (sequencerRightX), s (84), s (102), s (16));
    styleChooser.setBounds (s (sequencerRightX), s (102), s (102), s (34));
    const auto actionX = sequencerRightX + 112;
    playButton.setBounds (s (actionX), s (101), s (62), s (35));
    generateButton.setBounds (s (actionX + 68), s (101), s (96), s (35));
    tempoSyncButton.setBounds (s (sequencerRightX), s (145), s (95), s (32));
    dawSyncButton.setBounds (s (sequencerRightX + 101), s (145), s (95), s (32));
    mutateButton.setBounds (s (sequencerRightX + 202), s (145), s (90), s (32));
    renderButton.setBounds (s (sequencerRightX + 298), s (145), s (112), s (32));

    delayDivisionLabel.setBounds (s (16), s (16), s (110), s (14));
    delayDivisionChooser.setBounds (s (16), s (32), s (110), s (32));

    patternModeLabel.setBounds (s (150), s (126), s (130), s (12));
    patternModeChooser.setBounds (s (150), s (140), s (130), s (30));
    midiOutButton.setBounds (s (25), s (132), s (110), s (32));
    midiRootLabel.setBounds (s (292), s (126), s (65), s (12));
    midiRootChooser.setBounds (s (292), s (140), s (65), s (30));
    midiScaleLabel.setBounds (s (370), s (126), s (140), s (12));
    midiScaleChooser.setBounds (s (370), s (140), s (140), s (30));
    midiTransposeLabel.setBounds (s (525), s (126), s (120), s (12));
    midiTranspose.setTextBoxStyle (juce::Slider::TextBoxBelow, false, s (70), s (18));
    midiTranspose.setBounds (s (525), s (140), s (120), s (54));
    humaniseLabel.setBounds (s (660), s (126), s (120), s (12));
    humanise.setTextBoxStyle (juce::Slider::TextBoxBelow, false, s (70), s (18));
    humanise.setBounds (s (660), s (140), s (120), s (54));
    midiCcNumberLabel.setBounds (s (795), s (126), s (120), s (12));
    midiCcNumber.setTextBoxStyle (juce::Slider::TextBoxBelow, false, s (70), s (18));
    midiCcNumber.setBounds (s (795), s (140), s (120), s (54));

    const auto sectionY = (! synthView && ! fxView && ! midiView) ? 206 : 84;
    sectionEyebrow.setBounds (s (26), s (sectionY), s (180), s (10));
    sectionTitle.setBounds (s (26), s (sectionY + 11), s (420), s (20));
    sectionSubtitle.setBounds (s (26), s (sectionY + 32), s (620), s (9));

    synthVoiceLabel.setBounds (width - s (260), s (84), s (100), s (12));
    synthVoiceChooser.setBounds (width - s (160), s (80), s (150), s (28));

    for (int i = 0; i < static_cast<int> (stepModeButtons.size()); ++i)
        stepModeButtons[static_cast<size_t> (i)].setBounds (s (32 + i * 55), s (252), s (52), s (28));

    stepWindowLabel.setBounds (s (540), s (254), s (94), s (22));
    stepWindow.setBounds (s (634), s (252), juce::jmax (s (120), width - s (658)), s (28));

    const auto stepsX = s (designStepsX);
    const auto stepsRight = s (24);
    const auto stepWidth = static_cast<float> (width - stepsX - stepsRight) / 16.0f;
    for (int column = 0; column < 16; ++column)
    {
        const auto x = static_cast<float> (stepsX) + static_cast<float> (column) * stepWidth;
        stepNumbers[static_cast<size_t> (column)].setBounds (static_cast<int> (x), s (288),
            juce::jmax (s (8), static_cast<int> (stepWidth) - s (2)), s (14));
    }

    if (synthView)
    {
        const auto footerTop = height - s (designFooterHeight);
        const auto envelopeHeight = s (190);
        const auto envelopeTop = footerTop - envelopeHeight;
        const auto tableTop = s (172);
        const auto tableBottom = envelopeTop - s (10);
        const auto rowHeight = (tableBottom - tableTop) / FractureAudioProcessor::trackCount;
        const auto sliderStartX = s (444);
        const auto sliderWidthX = (width - sliderStartX - s (24)) / 15;

        envelopeEditor.setBounds (s (24), envelopeTop, width - s (48), envelopeHeight - s (8));
        for (int track = 0; track < FractureAudioProcessor::trackCount; ++track)
        {
            auto& row = rows[static_cast<size_t> (track)];
            const auto y = tableTop + track * rowHeight;
            row.name.setBounds (s (25), y + s (10), s (112), rowHeight - s (20));
            row.engine.setBounds (s (145), y + s (19), s (151), s (42));
            row.waveform.setBounds (s (305), y + s (19), s (131), s (42));
            const auto setSynthControl = [&] (juce::Component& control, int index)
            {
                const auto x = sliderStartX + index * sliderWidthX;
                const auto cellWidth = juce::jmax (s (24), sliderWidthX - s (3));
                if (auto* slider = dynamic_cast<juce::Slider*> (&control))
                {
                    slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmax (s (16), juce::jmin (s (70), cellWidth - s (4))), s (16));
                    control.setBounds (x, y + s (7), cellWidth, juce::jmax (s (18), rowHeight - s (12)));
                }
                else
                    control.setBounds (x, y + (rowHeight - s (42)) / 2, cellWidth, s (42));
            };
            setSynthControl (row.pitch, 0);
            setSynthControl (row.oscillator1Level, 1);
            setSynthControl (row.oscillator2Waveform, 2);
            setSynthControl (row.oscillator2Tune, 3);
            setSynthControl (row.oscillator2Level, 4);
            setSynthControl (row.fm, 5);
            setSynthControl (row.fmRatio, 6);
            setSynthControl (row.noise, 7);
            setSynthControl (row.tone, 8);
            setSynthControl (row.filterResonance, 9);
            setSynthControl (row.filterMode, 10);
            setSynthControl (row.attack, 11);
            setSynthControl (row.decay, 12);
            setSynthControl (row.level, 13);
            setSynthControl (row.pan, 14);
        }
    }
    else if (midiView)
    {
        const auto tableTop = s (230);
        const auto footerTop = height - s (designFooterHeight);
        const auto rowHeight = (footerTop - tableTop) / FractureAudioProcessor::trackCount;
        for (int track = 0; track < FractureAudioProcessor::trackCount; ++track)
        {
            auto& row = rows[static_cast<size_t> (track)];
            const auto y = tableTop + track * rowHeight;
            row.name.setBounds (s (25), y + s (8), s (112), rowHeight - s (16));
            row.midiNote.setBounds (s (150), y + s (12), s (150), rowHeight - s (24));
            row.midiChannel.setBounds (s (310), y + s (12), s (100), rowHeight - s (24));
            row.length.setTextBoxStyle (juce::Slider::TextBoxBelow, false, s (54), s (16));
            row.length.setBounds (s (420), y + s (5), s (82), rowHeight - s (10));
            row.rate.setBounds (s (515), y + s (12), s (90), rowHeight - s (24));
            row.euclideanHits.setTextBoxStyle (juce::Slider::TextBoxBelow, false, s (60), s (16));
            row.euclideanHits.setBounds (s (620), y + s (5), s (150), rowHeight - s (10));
            row.euclideanRotation.setTextBoxStyle (juce::Slider::TextBoxBelow, false, s (60), s (16));
            row.euclideanRotation.setBounds (s (785), y + s (5), s (145), rowHeight - s (10));
        }
    }
    else if (! fxView)
    {
        const auto tableTop = s (designTableTop);
        const auto footerTop = height - s (designFooterHeight);
        const auto inspectorTop = footerTop - s (designInspectorHeight);
        const auto tableBottom = inspectorTop - s (designInspectorGap);
        const auto rowHeight = (tableBottom - tableTop) / static_cast<float> (FractureAudioProcessor::trackCount);

        const auto rowHeightInt = juce::jmax (s (24), juce::roundToInt (rowHeight));

        for (int track = 0; track < FractureAudioProcessor::trackCount; ++track)
        {
            auto& row = rows[static_cast<size_t> (track)];
            const auto y = tableTop + track * rowHeightInt;
            row.name.setBounds (s (30), y + s (4), s (100), rowHeightInt - s (8));
            row.engine.setBounds (s (135), y + s (8), s (150), rowHeightInt - s (16));
            row.length.setTextBoxStyle (juce::Slider::TextBoxBelow, false, s (42), s (15));
            row.length.setBounds (s (291), y + s (4), s (58), rowHeightInt - s (8));
            row.rate.setBounds (s (353), y + s (8), s (66), rowHeightInt - s (16));
            row.mute.setBounds (s (423), y + s (12), s (36), rowHeightInt - s (24));

            for (int column = 0; column < static_cast<int> (row.steps.size()); ++column)
            {
                const auto x = stepsX + juce::roundToInt (static_cast<float> (column) * stepWidth);
                if (auto* step = row.steps[static_cast<size_t> (column)].get())
                    step->setBounds (x + s (1), y + s (6),
                        juce::jmax (s (8), juce::roundToInt (stepWidth) - s (2)),
                        juce::jmax (s (10), rowHeightInt - s (12)));
            }
        }

        eventTitle.setBounds (s (38), inspectorTop + s (10), s (210), s (18));
        eventSubtitle.setBounds (s (38), inspectorTop + s (30), s (220), s (24));

        const auto buttonY = inspectorTop + s (62);
        eventReset.setBounds (s (38), buttonY, s (50), s (24));
        eventClear.setBounds (s (92), buttonY, s (50), s (24));
        eventCopy.setBounds (s (38), buttonY + s (28), s (50), s (24));
        eventPaste.setBounds (s (92), buttonY + s (28), s (50), s (24));

        const auto knobStart = s (270);
        const auto knobArea = width - s (40) - knobStart;
        const auto knobCell = static_cast<float> (knobArea) / 8.0f;
        for (int i = 0; i < static_cast<int> (eventSliders.size()); ++i)
        {
            const auto cellX = static_cast<float> (knobStart) + static_cast<float> (i) * knobCell;
            eventLabels[static_cast<size_t> (i)].setBounds (static_cast<int> (cellX), inspectorTop + s (10),
                                                            static_cast<int> (knobCell), s (14));
            const auto knobSize = juce::jmin (s (64), static_cast<int> (knobCell) - s (8));
            auto& slider = eventSliders[static_cast<size_t> (i)];
            slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false,
                                    juce::jmax (s (34), juce::jmin (s (64), knobSize)), s (16));
            slider.setBounds (static_cast<int> (cellX) + (static_cast<int> (knobCell) - knobSize) / 2,
                              inspectorTop + s (28), knobSize, s (78));
        }
    }
    else
    {
        const auto footerTop = height - s (designFooterHeight);
        const auto left = s (16);
        const auto gap = s (10);
        const auto cardWidth = (width - s (32) - 2 * gap) / 3;
        const auto cardTop = s (150);
        const auto cardHeight = (footerTop - cardTop - gap) / 2;
        constexpr std::array<int, 6> groupStarts { 5, 8, 12, 15, 18, 22 };
        constexpr std::array<int, 6> groupSizes { 3, 4, 3, 3, 4, 4 };
        for (int group = 0; group < static_cast<int> (groupStarts.size()); ++group)
        {
            const auto groupStart = groupStarts[static_cast<size_t> (group)];
            const auto column = group % 3;
            const auto row = group / 3;
            const auto cardX = left + column * (cardWidth + gap);
            const auto cardY = cardTop + row * (cardHeight + gap);
            const auto innerLeft = cardX + s (12);
            const auto innerWidth = cardWidth - s (24);
            const auto controlCellWidth = innerWidth / 2;
            for (int slot = 0; slot < groupSizes[static_cast<size_t> (group)]; ++slot)
            {
                const auto index = groupStart + slot;
                const auto controlRow = slot / 2;
                const auto controlColumn = slot % 2;
                const auto controlX = innerLeft + controlColumn * controlCellWidth;
                const auto controlY = cardY + s (64) + controlRow * s (166);
                globalLabels[static_cast<size_t> (index)].setBounds (controlX, controlY, controlCellWidth, s (18));
                auto& slider = globalSliders[static_cast<size_t> (index)];
                slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmax (s (36), juce::jmin (s (92), controlCellWidth - s (6))), s (20));
                const auto knobSize = juce::jmin (s (116), controlCellWidth - s (8));
                const auto sliderX = controlX + (controlCellWidth - knobSize) / 2;
                slider.setBounds (sliderX, controlY + s (18), knobSize, s (136));
            }
        }
        const auto driveCardX = left;
        const auto driveCardY = cardTop;
        const auto halfDrive = (cardWidth - s (24)) / 2;
        driveModeLabel.setBounds (driveCardX + s (12) + halfDrive, driveCardY + s (230), halfDrive, s (17));
        driveModeChooser.setBounds (driveCardX + s (18) + halfDrive, driveCardY + s (250), halfDrive - s (12), s (34));

        const auto delayCardX = left + 2 * (cardWidth + gap);
        const auto delayCardY = cardTop + cardHeight + gap;
        delayDivisionLabel.setText ("SYNC TIME", juce::dontSendNotification);
        delayDivisionLabel.setBounds (delayCardX + cardWidth - s (230), delayCardY + s (13), s (78), s (18));
        delayDivisionChooser.setBounds (delayCardX + cardWidth - s (148), delayCardY + s (8), s (132), s (30));
    }

    footer.setBounds (s (28), height - s (24), width - s (90), s (18));
    repaint();
}

