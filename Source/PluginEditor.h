#pragma once

#include "PluginProcessor.h"
#include "ui/EnvelopeEditor.h"
#include "ui/LookAndFeel.h"

#include <array>
#include <memory>

class FractureAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit FractureAudioProcessorEditor (FractureAudioProcessor&);
    ~FractureAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int page);

private:
    class AudioRenderJob;

    class StepButton final : public juce::Button
    {
    public:
        StepButton (FractureAudioProcessorEditor&, int trackIndex, int stepIndex);
        void setStep (int stepIndex);
        void setSelected (bool shouldBeSelected);
        void setPlayhead (bool isPlaying);
        void refresh() { repaint(); }
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;

    private:
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void applyVerticalEdit (float y, bool fine);
        void paintFromDrag (float localY, bool fine, bool toggleTarget);
        void showStepMenu();
        float getModeValue (int mode) const;
        void setModeValue (int mode, float normalised);
    public:
        int getStepIndex() const noexcept { return step; }
        FractureAudioProcessorEditor& editor;
        int track = 0;
        int step = 0;
        bool painting = false;
        bool paintTarget = false;
        bool selected = false;
        bool playhead = false;
    };

    struct TrackRow
    {
        juce::Label name;
        juce::ComboBox engine;
        juce::ComboBox midiNote;
        juce::ComboBox midiChannel;
        juce::Slider length;
        juce::Slider euclideanHits;
        juce::Slider euclideanRotation;
        juce::ComboBox rate;
        juce::Slider pitch;
        juce::Slider decay;
        juce::Slider level;
        juce::Slider pan;
        juce::ComboBox waveform;
        juce::ComboBox oscillator2Waveform;
        juce::ComboBox filterMode;
        juce::Slider fm;
        juce::Slider noise;
        juce::Slider tone;
        juce::Slider oscillator1Level;
        juce::Slider oscillator2Level;
        juce::Slider oscillator2Tune;
        juce::Slider fmRatio;
        juce::Slider filterResonance;
        juce::Slider attack;
        juce::TextButton mute { "M" };
        juce::Label pitchLabel;
        juce::Label decayLabel;
        juce::Label levelLabel;
        juce::Label panLabel;
        juce::Label fmLabel;
        juce::Label noiseLabel;
        juce::Label toneLabel;
        juce::Label oscillator1LevelLabel;
        juce::Label oscillator2TuneLabel;
        juce::Label oscillator2LevelLabel;
        juce::Label fmRatioLabel;
        juce::Label filterResonanceLabel;
        juce::Label attackLabel;
        std::array<std::unique_ptr<StepButton>, 16> steps;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> engineAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> midiNoteAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> midiChannelAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lengthAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> euclideanHitsAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> euclideanRotationAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pitchAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> decayAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> panAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> waveformAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oscillator2WaveformAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> filterModeAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fmAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> noiseAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> toneAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> oscillator1LevelAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> oscillator2LevelAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> oscillator2TuneAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fmRatioAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> filterResonanceAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attackAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAttachment;
    };

    struct EventSnapshot
    {
        bool valid = false;
        bool enabled = false;
        float velocity = 0.0f;
        float probability = 1.0f;
        float pan = 0.0f;
        float gate = 0.8f;
        int ratchets = 1;
        int microtiming = 0;
        int pitch = 0;
        int cc = -1;
        int condition = 1;
    };

    void timerCallback() override;
    bool keyPressed (const juce::KeyPress&) override;
    void updatePalette();
    void updateStepWindow();
    void refreshStepButtons();
    void refreshPlayhead();
    void setSynthView (bool enabled);
    void setFxView (bool enabled);
    void setMidiView (bool enabled);
    void updatePageVisibility();
    void showSizeMenu();
    void showRenderMenu();
    void startAudioRender (int bars);
    void audioRenderFinished (bool success, const juce::File& file, const juce::String& message);
    void configureSmallSlider (juce::Slider&, const juce::String& tooltip, bool rotary = true);

    int getStepMode() const noexcept { return stepMode; }
    void setStepMode (int mode);
    void selectStep (int track, int step);
    void refreshEventControls();
    void resetSelectedEvent();
    void clearSelectedEvent();
    void copySelectedEvent();
    void pasteSelectedEvent();
    StepButton* findStepButton (juce::Point<float> position);
    juce::String getSelectedStepName() const;

    FractureAudioProcessor& processor;
    FractureLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltipWindow;
    std::array<juce::Slider, 26> globalSliders;
    std::array<juce::Label, 26> globalLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 26> globalAttachments;
    std::array<juce::String, 26> globalParameterIds {
        "tempo", "swing", "density", "variation", "seed",
        "drive", "driveMix", "driveTone", "punch", "punchThreshold", "punchAttack", "punchRelease",
        "crush", "crushBits", "crushRate", "master", "ceiling", "limiterRelease",
        "reverb", "reverbSize", "reverbDamping", "reverbWidth",
        "delay", "delayFeedback", "delayTone", "delayWidth"
    };
    std::array<juce::String, 26> globalDisplayNames {
        "TEMPO", "SWING", "DENSITY", "VARIATION", "SEED",
        "DRIVE", "MIX", "TONE", "AMOUNT", "THRESHOLD", "ATTACK", "RELEASE",
        "MIX", "BITS", "RATE", "OUTPUT", "CEILING", "RELEASE",
        "MIX", "SIZE", "DAMPING", "WIDTH",
        "MIX", "FEEDBACK", "TONE", "WIDTH"
    };
    std::array<juce::String, 26> globalTooltips {
        "Manual tempo in beats per minute. Host tempo overrides this when Tempo Sync is on.",
        "Offbeat timing amount.",
        "Pattern generator hit density.",
        "Pattern variation and fill amount.",
        "Seed for reproducible pattern generation.",
        "Input drive into the selected saturation model.",
        "Blend between clean and driven signal.",
        "Pre-drive tone: darker to brighter.",
        "Compressor amount for transient control.",
        "Compressor detector threshold in dBFS.",
        "Compressor attack time in milliseconds.",
        "Compressor release time in milliseconds.",
        "Blend the bit and sample-rate reduced signal.",
        "Quantizer bit depth. Lower values sound grainier.",
        "Sample-rate reduction factor.",
        "Master output gain before the safety limiter.",
        "Limiter output ceiling in dBFS.",
        "Limiter recovery time in milliseconds.",
        "Reverb wet and dry balance.",
        "Reverb room size and decay.",
        "Reverb high-frequency damping.",
        "Reverb stereo width.",
        "Tempo-synced delay wet level.",
        "Delay feedback amount; the limiter controls runaway peaks.",
        "Delay feedback low-pass tone.",
        "Delay stereo spread and cross-feedback."
    };
    std::array<TrackRow, FractureAudioProcessor::trackCount> rows;
    std::array<juce::Label, 16> stepNumbers;
    juce::ComboBox styleChooser;
    juce::ComboBox paletteChooser;
    juce::ComboBox delayDivisionChooser;
    juce::ComboBox driveModeChooser;
    juce::TextButton playButton { "RUN" };
    juce::TextButton tempoSyncButton { "TEMPO SYNC" };
    juce::TextButton dawSyncButton { "DAW SYNC" };
    juce::TextButton generateButton { "GENERATE" };
    juce::TextButton mutateButton { "MUTATE" };
    juce::TextButton renderButton { "RENDER WAV" };
    juce::TextButton panicButton { "PANIC" };
    juce::TextButton sequencerTab { "01 SEQUENCER" };
    juce::TextButton synthTab { "02 SYNTH" };
    juce::TextButton fxTab { "03 FX" };
    juce::TextButton midiTab { "04 MIDI / GEN" };
    juce::TextButton sizeButton { "SIZE" };
    juce::Slider stepWindow;
    juce::ComboBox synthVoiceChooser;
    juce::Label synthVoiceLabel;
    EnvelopeEditor envelopeEditor;
    std::array<juce::TextButton, 9> stepModeButtons;
    std::array<juce::Slider, 8> eventSliders;
    std::array<juce::Label, 8> eventLabels;
    juce::TextButton eventReset { "RESET" };
    juce::TextButton eventClear { "CLEAR" };
    juce::TextButton eventCopy { "COPY" };
    juce::TextButton eventPaste { "PASTE" };
    juce::Slider midiTranspose;
    juce::Slider humanise;
    juce::Slider midiCcNumber;
    juce::TextButton midiOutButton { "MIDI OUT" };
    juce::ComboBox patternModeChooser;
    juce::ComboBox midiRootChooser;
    juce::ComboBox midiScaleChooser;
    juce::Label stepWindowLabel;
    juce::Label title;
    juce::Label brand;
    juce::Label versionLabel;
    juce::Label subtitle;
    juce::Label status;
    juce::Label sectionEyebrow;
    juce::Label sectionTitle;
    juce::Label sectionSubtitle;
    juce::Label eventTitle;
    juce::Label eventSubtitle;
    juce::Label styleLabel;
    juce::Label paletteLabel;
    juce::Label delayDivisionLabel;
    juce::Label driveModeLabel;
    juce::Label patternModeLabel;
    juce::Label midiRootLabel;
    juce::Label midiScaleLabel;
    juce::Label midiTransposeLabel;
    juce::Label humaniseLabel;
    juce::Label midiCcNumberLabel;
    juce::Label tempoReadout;
    juce::Label syncReadout;
    juce::Label footer;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> styleAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> paletteAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> delayDivisionAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> driveModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> playAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tempoSyncAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> dawSyncAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> midiOutAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> patternModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> midiRootAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> midiScaleAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> midiTransposeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> humaniseAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> midiCcNumberAttachment;
    std::unique_ptr<juce::FileChooser> renderFileChooser;
    juce::ThreadPool renderThreadPool { 1 };
    int paletteIndex = -1;
    int paramPaletteSeen = -1;
    int appliedBrandMode = -1;
    bool brandModeActive = true;
    int stepMode = 2;
    int selectedTrack = 0;
    int selectedStep = 0;
    bool updatingEventControls = false;
    EventSnapshot clipboard;
    std::array<int, FractureAudioProcessor::trackCount> lastPlayheadSteps { -1, -1, -1, -1, -1, -1, -1, -1 };
    bool synthView = false;
    bool fxView = false;
    bool midiView = false;
    float uiScale = 1.0f;
    float previousUiScale = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractureAudioProcessorEditor)
};
