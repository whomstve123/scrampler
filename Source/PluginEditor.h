/*
  ==============================================================================
    PluginEditor.h
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
// ScramperLAF  — custom Nudistort-style rotary knob renderer.
//==============================================================================
class ScramperLAF  : public juce::LookAndFeel_V4
{
public:
    static ScramperLAF& get()
    {
        static ScramperLAF instance;
        return instance;
    }

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPos,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override;

    void drawButtonBackground (juce::Graphics& g, juce::Button& b,
                                const juce::Colour& bg,
                                bool isHighlighted, bool isDown) override;

    void drawButtonText (juce::Graphics& g, juce::TextButton& b,
                         bool isHighlighted, bool isDown) override;

private:
    ScramperLAF() = default;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScramperLAF)
};

//==============================================================================
// EffectsPanel — four rows (A–D) of return-effect parameter knobs.
//==============================================================================
class EffectsPanel  : public juce::Component
{
public:
    explicit EffectsPanel (Scrampler1AudioProcessor& processor);

    void paint   (juce::Graphics&) override;
    void resized ()                override;

    static constexpr int kRowH = 66;

private:
    Scrampler1AudioProcessor& processor;

    juce::Slider reverbRoomKnob, reverbDampKnob,  reverbMixKnob,  reverbShimmerKnob;
    juce::Slider delayTimeKnob,  delayFeedKnob,   delayMixKnob,   delayWowKnob;
    juce::Slider chorusRateKnob, chorusDepthKnob, chorusMixKnob,  chorusFlangeKnob;
    juce::Slider distDriveKnob,  distToneKnob,    distMixKnob,    distBitsKnob;

    void setupKnob (juce::Slider& s,
                    double lo, double hi, double val,
                    juce::Colour fillColour,
                    std::function<void()> onChange);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectsPanel)
};

//==============================================================================
// SequencerPanel — drum-machine step sequencer grid.
//
//  Layout:  [label col] | [16 step columns]
//  Rows:    one per slice
//  Clicking a cell in column S sets seqSliceForStep[S] = row.
//  Clicking an already-active cell silences that step (sets to -1).
//  The currently-playing step column is highlighted live via a 30 Hz timer.
//==============================================================================
class SequencerPanel  : public juce::Component,
                        private juce::Timer
{
public:
    explicit SequencerPanel (Scrampler1AudioProcessor& processor);
    ~SequencerPanel() override;

    // Call whenever the slice count changes so the panel resizes itself.
    void updateNumSlices (int numSlices);

    void paint    (juce::Graphics&)         override;
    void resized  ()                        override {}
    void mouseDown (const juce::MouseEvent&) override;

    static constexpr int kHeaderH = 22;   // step-number header row height
    static constexpr int kRowH    = 24;   // height per slice row
    static constexpr int kLabelW  = 30;   // left label column width

    // Called after every user edit to the step grid; set by the editor.
    std::function<void()> onSeqChanged;

private:
    void timerCallback() override;

    Scrampler1AudioProcessor& processor;
    int numSlices           = 0;
    int lastHighlightedStep = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SequencerPanel)
};

//==============================================================================
// ChannelStripArea
//
// Scrollable list — one 60 px row per slice.
// Each row has:  [slice#] [play▶] [REV btn] [time range]   [LVL] [PCH] [A] [B] [C] [D]
//
//==============================================================================
class ChannelStripArea  : public juce::Component,
                          private juce::Timer
{
public:
    explicit ChannelStripArea (Scrampler1AudioProcessor& processor);
    ~ChannelStripArea() override;

    void setSlices (const std::vector<int>& slicePoints, double sr, int totalSamples);
    void clearSlices();
    int  getNumSlices() const;

    // Visually reorder strips to match scrambled playback order.
    // Pass an empty vector to restore natural (chronological) order.
    void setDisplayOrder (const std::vector<int>& sliceOrder);

    void paint      (juce::Graphics&)           override;
    void resized    ()                           override;
    void mouseDown  (const juce::MouseEvent&)   override;
    void mouseMove  (const juce::MouseEvent&)   override;
    void mouseExit  (const juce::MouseEvent&)   override;

    static constexpr int kStripH    = 60;   // height per row
    static constexpr int kInfoW     = 200;  // left section (info + rev button)
    static constexpr int kKnobSlotW = 33;   // width per knob slot (6 slots)

private:
    void timerCallback() override;
    // sliceOrder[i] = processor slice index for visual row i
    void buildControls (const std::vector<int>& sliceOrder);
    void positionControls();

    // Mapping: visual row i → processor slice index.
    // Empty means natural order (visual row i = processor index i).
    std::vector<int> sliceDisplayOrder;

    Scrampler1AudioProcessor& processor;

    std::vector<int> boundaries;
    double           sampleRate = 44100.0;
    int              currentHighlightedSlice = -1;
    int              hoveredSlice            = -1;

    // Per-slice UI controls
    struct SliceControls
    {
        juce::Slider      levelKnob;
        juce::Slider      pitchKnob;
        juce::TextButton  reverseBtn;
        juce::Slider      stretchKnob;   // content playback rate 0.25–4.0, next to REV
        juce::Slider      sendA, sendB, sendC, sendD;
    };
    std::vector<std::unique_ptr<SliceControls>> sliceControls;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelStripArea)
};

//==============================================================================
// WaveformDisplay — waveform bars, slice markers, time ruler, playhead.
// Play/pause symbol drawn at bottom-left; clickable.
//==============================================================================
class WaveformDisplay  : public juce::Component,
                         private juce::Timer
{
public:
    explicit WaveformDisplay (Scrampler1AudioProcessor& processor);
    ~WaveformDisplay() override;

    void fileLoaded();
    void fileClear();
    void setSlicePoints (const std::vector<int>& points);

    void paint      (juce::Graphics&) override;
    void resized    ()                override;
    void mouseDown  (const juce::MouseEvent&) override;

    // Rebuild the thumbnail using the scrambled playback order.
    // Call after scramble(); call fileLoaded() to restore natural order.
    void rebuildThumbnailScrambled (const std::vector<int>& naturalBoundaries,
                                    const std::vector<int>& scrambleOrder);

private:
    Scrampler1AudioProcessor& processor;

    std::vector<std::pair<float, float>> thumbnailData;
    std::vector<int>                     displaySlicePoints;
    bool                                 hasFile = false;

    juce::Rectangle<int> playBtnBounds;

    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformDisplay)
};

//==============================================================================
// Scrampler1AudioProcessorEditor
//==============================================================================
class Scrampler1AudioProcessorEditor  : public juce::AudioProcessorEditor,
                                        public juce::FileDragAndDropTarget,
                                        private juce::Timer
{
public:
    Scrampler1AudioProcessorEditor (Scrampler1AudioProcessor&);
    ~Scrampler1AudioProcessorEditor() override;

    void paint   (juce::Graphics&) override;
    void resized ()                override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped           (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter          (const juce::StringArray& files, int x, int y) override;
    void fileDragExit           (const juce::StringArray& files)               override;

    // Spacebar playback toggle
    bool keyPressed (const juce::KeyPress& key) override;

    // Mouse routing for image-backed buttons (SCRAMBLE / CUT / FX / SEQ)
    // These buttons use setInterceptsMouseClicks(false,false) so all mouse
    // events bubble up here for manual dispatch — eliminates JUCE hover state.
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    Scrampler1AudioProcessor& audioProcessor;

    bool         isDraggingOver  = false;
    bool         scrambleEnabled = false;   // true when slices exist; used by mouseDown
    juce::String loadedFileName;
    SliceMode    activeSliceMode  = SliceMode::None;
    int          beatCycleIndex   = 0;    // 0=1/4  1=1/8  2=1/3, cycles on repeated Beat clicks

    // ── Workflow state machine ─────────────────────────────────────────────────
    // Controls which buttons are enabled at each stage of the slice→scramble pipeline.
    // Updated by updateWorkflowButtons() after every user action.
    enum class WorkflowState { NoFile, SliceReady, Sliced, Scrambled };
    WorkflowState workflowState = WorkflowState::NoFile;

    juce::Image  bgImage;   // embedded background (BinaryData::scrmplr_bg3_png)

    // Glitch effect state
    float        glitchAlpha    = 0.0f;   // 0 = none, 1 = full
    int          glitchFrames   = 0;
    juce::Random glitchRng;
    void timerCallback() override;

    enum class ActiveTab { Cut, Fx, Seq };
    ActiveTab activeTab = ActiveTab::Cut;

    void updateChannelStrips();
    void updateSliceButtonStyles();
    void updateWorkflowButtons();   // single source of truth for button enable/disable
    void showTab (ActiveTab tab);

    // Visual rearrangement helpers — called after scramble() / resetScrambleOrder()
    void applyScrambleVisuals();
    void resetScrambleVisuals();

    //==========================================================================
    WaveformDisplay  waveformDisplay;
    ChannelStripArea channelStripArea;
    juce::Viewport   channelStripViewport;

    // FX tab — effects panel scrolls when taller than Box 3
    juce::Viewport   effectsViewport;    // declared before effectsPanel (destroyed after)

    // SEQ tab — sequencer panel lives inside a viewport so it can scroll
    // when there are more rows than the content area can show.
    SequencerPanel   sequencerPanel;     // declared before viewport (destroyed after)
    juce::Viewport   sequencerViewport;

    juce::TextButton tabCutBtn;
    juce::TextButton tabFxBtn;
    juce::TextButton tabSeqBtn;

    // SETUP controls
    juce::Label      sliceLabel;
    juce::TextButton sliceBeatButton;
    juce::TextButton sliceTransientButton;
    juce::TextButton sliceRandomButton;
    juce::TextButton sliceClearButton;

    // EFFECTS panel (viewed through effectsViewport)
    EffectsPanel effectsPanel;

    // Scramble / reset  (visible only when slices are active in Setup tab)
    juce::TextButton scrambleButton;
    juce::TextButton resetOrderButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Scrampler1AudioProcessorEditor)
};
