/*
  ==============================================================================
    PluginEditor.cpp
  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
// Layout constants — pixel-measured from scrmplr_bg2.png (2100×1500 → 620×459)
//==============================================================================
static constexpr int kEditorW = 620;
static constexpr int kBaseH   = 459;

// Box 1: waveform display (top-left)
static constexpr int kBox1X = 28;
static constexpr int kBox1Y = 21;
static constexpr int kBox1W = 394;
static constexpr int kBox1H = 145;

// Box 2: slice buttons (top-right)
static constexpr int kBox2X = 458;
static constexpr int kBox2Y = 22;
static constexpr int kBox2W = 135;
static constexpr int kBox2H = 143;

// Box 3: channel strips / effects / seq viewport
static constexpr int kBox3X = 28;
static constexpr int kBox3Y = 193;
static constexpr int kBox3W = 565;
static constexpr int kBox3H = 175;

// Bottom bar: SCRAMBLE + tabs (kBottomBarH = 89 = kBaseH - kBottomBarY)
static constexpr int kBottomBarY = 370;

// EffectsPanel content height (panel taller than viewport → scrollable)
static constexpr int kContentH = EffectsPanel::kRowH * 4;   // 264


//==============================================================================
// ScramperLAF::drawRotarySlider
//==============================================================================
void ScramperLAF::drawRotarySlider (juce::Graphics& g,
                                    int x, int y, int width, int height,
                                    float sliderPos,
                                    float rotaryStartAngle,
                                    float rotaryEndAngle,
                                    juce::Slider& slider)
{
    const float diameter  = juce::jmin (width, height) * 0.80f;
    const float radius    = diameter * 0.5f;
    const float centreX   = (float) x + width  * 0.5f;
    const float centreY   = (float) y + height * 0.5f;
    const float rx        = centreX - radius;
    const float ry        = centreY - radius;
    const float angle     = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    juce::Colour fillCol = slider.findColour (juce::Slider::rotarySliderFillColourId);

    g.setColour (juce::Colour (0xff0c0c18));
    g.fillEllipse (rx, ry, diameter, diameter);

    g.setColour (juce::Colours::white.withAlpha (0.22f));
    g.drawEllipse (rx, ry, diameter, diameter, 1.0f);

    {
        const float inset = diameter * 0.10f;
        juce::Path track;
        track.addArc (rx + inset, ry + inset,
                      diameter - inset * 2.f, diameter - inset * 2.f,
                      rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.strokePath (track, juce::PathStrokeType (1.5f,
                                                   juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    if (sliderPos > 0.001f)
    {
        const float inset = diameter * 0.10f;
        juce::Path valueArc;
        valueArc.addArc (rx + inset, ry + inset,
                         diameter - inset * 2.f, diameter - inset * 2.f,
                         rotaryStartAngle, angle, true);
        g.setColour (fillCol.withAlpha (0.90f));
        g.strokePath (valueArc, juce::PathStrokeType (2.2f,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
    }

    const float dotDist   = radius * 0.72f;
    const float dotRadius = juce::jmax (1.8f, radius * 0.12f);
    const float dotX = centreX + std::sin (angle) * dotDist;
    const float dotY = centreY - std::cos (angle) * dotDist;
    g.setColour (fillCol.withAlpha (1.0f));
    g.fillEllipse (dotX - dotRadius, dotY - dotRadius, dotRadius * 2.f, dotRadius * 2.f);
}


//==============================================================================
// ScramperLAF::drawButtonBackground / drawButtonText
//==============================================================================
void ScramperLAF::drawButtonBackground (juce::Graphics& g, juce::Button& b,
                                         const juce::Colour& /*bg*/,
                                         bool isHighlighted, bool isDown)
{
    const auto bounds = b.getLocalBounds().toFloat();
    const juce::String name = b.getName();

    const bool isScramble = name.startsWith ("SCRAMBLE");
    const bool isTab      = (name == "CUT" || name == "FX" || name == "SEQ");
    const bool isSlice    = (name == "Beat" || name == "Transient" ||
                              name == "Random" || name == "Clear");

    if (isScramble)
    {
        // Always completely transparent — background image provides all visuals.
        // No hover, no press overlay, no fill ever.  Glitch animation = press feedback.
        (void) isDown; (void) isHighlighted;
        return;   // nothing drawn
    }
    else if (isTab)
    {
        // NEVER draw a fill — the background image must always show through.
        // The ONLY visual change: a bright outline on the currently active tab.
        // Hover/press states produce zero visual change (cursor handles feedback).
        (void) isHighlighted; (void) isDown;

        const juce::Colour base = b.findColour (juce::TextButton::buttonColourId);
        const float storedAlpha = base.getFloatAlpha();   // 0 = inactive, >0 = active (signal only)

        if (storedAlpha > 0.05f)
        {
            // Active tab: sharp-cornered outline only — matches shape of the baked-in
            // button silhouette in the background image; no fill, never obscures it.
            g.setColour (juce::Colour (0xffffc840));   // bright amber, fully opaque
            g.drawRect (bounds.reduced (0.5f), 1.5f);
        }
        // Inactive tabs: nothing drawn at all — fully transparent
    }
    else if (isSlice)
    {
        // Slice-mode buttons: dark with subtle border.
        // When disabled (scrambled state), draw visibly greyed-out so user
        // understands they must reset order before re-slicing.
        const bool enabled = b.isEnabled();
        const juce::Colour base = enabled
            ? b.findColour (juce::TextButton::buttonColourId)
            : juce::Colour (0xff161620);   // very dark — clearly inactive
        const juce::Colour fill = (enabled && isDown)        ? base.brighter (0.2f)
                                : (enabled && isHighlighted) ? base.brighter (0.10f)
                                : base;
        g.setColour (fill);
        g.fillRoundedRectangle (bounds, 3.0f);
        g.setColour (enabled ? juce::Colour (0xff3a7080).withAlpha (0.55f)
                             : juce::Colour (0xff252535).withAlpha (0.30f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);
    }
    else
    {
        // Default: regular dark button
        const juce::Colour base = b.findColour (juce::TextButton::buttonColourId);
        const juce::Colour fill = isDown ? base.brighter (0.2f)
                                : isHighlighted ? base.brighter (0.10f) : base;
        g.setColour (fill);
        g.fillRoundedRectangle (bounds, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);
    }
}

void ScramperLAF::drawButtonText (juce::Graphics& g, juce::TextButton& b,
                                   bool /*isHighlighted*/, bool /*isDown*/)
{
    const juce::String name = b.getName();
    const bool isScramble = name.startsWith ("SCRAMBLE");
    const bool isTab      = (name == "CUT" || name == "FX" || name == "SEQ");

    juce::Font font { juce::FontOptions{} };
    juce::Colour col;

    if (isScramble)
    {
        font = juce::Font (juce::FontOptions (16.0f).withStyle ("Bold Italic"));
        col  = juce::Colours::white.withAlpha (0.85f);
    }
    else if (isTab)
    {
        font = juce::Font (juce::FontOptions (11.0f).withStyle ("Bold"));
        col  = juce::Colour (0xff3a88a8);
    }
    else
    {
        font = juce::Font (juce::FontOptions (11.0f));
        col  = b.isEnabled()
             ? b.findColour (juce::TextButton::textColourOffId)
             : juce::Colours::white.withAlpha (0.22f);   // visibly dimmed when disabled
    }

    g.setFont   (font);
    g.setColour (col);
    g.drawFittedText (b.getButtonText(), b.getLocalBounds(),
                      juce::Justification::centred, 1, 0.9f);
}

//==============================================================================
// EffectsPanel
//==============================================================================
EffectsPanel::EffectsPanel (Scrampler1AudioProcessor& p)
    : processor (p)
{
    const juce::Colour colA { 0xff4ec9b0 };
    setupKnob (reverbRoomKnob,    0.0, 1.0,   p.reverbRoomSize.load(), colA, [&]{ p.reverbRoomSize.store  ((float)reverbRoomKnob.getValue());    });
    setupKnob (reverbDampKnob,    0.0, 1.0,   p.reverbDamping.load(),  colA, [&]{ p.reverbDamping.store   ((float)reverbDampKnob.getValue());    });
    setupKnob (reverbMixKnob,     0.0, 1.0,   p.reverbMix.load(),      colA, [&]{ p.reverbMix.store       ((float)reverbMixKnob.getValue());     });
    setupKnob (reverbShimmerKnob, 0.0, 1.0,   p.reverbShimmer.load(),  colA, [&]{ p.reverbShimmer.store   ((float)reverbShimmerKnob.getValue()); });

    const juce::Colour colB { 0xfff0c060 };
    setupKnob (delayTimeKnob, 50.0, 2000.0, p.delayTimeMs.load(),   colB, [&]{ p.delayTimeMs.store   ((float)delayTimeKnob.getValue());  });
    setupKnob (delayFeedKnob,  0.0, 0.95,   p.delayFeedback.load(), colB, [&]{ p.delayFeedback.store ((float)delayFeedKnob.getValue());  });
    setupKnob (delayMixKnob,   0.0, 1.0,    p.delayMix.load(),      colB, [&]{ p.delayMix.store      ((float)delayMixKnob.getValue());   });
    setupKnob (delayWowKnob,   0.0, 1.0,    p.delayWow.load(),      colB, [&]{ p.delayWow.store      ((float)delayWowKnob.getValue());   });

    const juce::Colour colC { 0xff90b0ff };
    setupKnob (chorusRateKnob,  0.1, 8.0, p.chorusRate.load(),   colC, [&]{ p.chorusRate.store   ((float)chorusRateKnob.getValue());  });
    setupKnob (chorusDepthKnob, 0.0, 1.0, p.chorusDepth.load(),  colC, [&]{ p.chorusDepth.store  ((float)chorusDepthKnob.getValue()); });
    setupKnob (chorusMixKnob,   0.0, 1.0, p.chorusMix.load(),    colC, [&]{ p.chorusMix.store    ((float)chorusMixKnob.getValue());   });
    setupKnob (chorusFlangeKnob,0.0, 1.0, p.chorusFlange.load(), colC, [&]{ p.chorusFlange.store ((float)chorusFlangeKnob.getValue()); });

    const juce::Colour colD { 0xffff7070 };
    setupKnob (distDriveKnob, 1.0, 20.0, p.distDrive.load(), colD, [&]{ p.distDrive.store ((float)distDriveKnob.getValue()); });
    setupKnob (distToneKnob,  0.01, 1.0, p.distTone.load(),  colD, [&]{ p.distTone.store  ((float)distToneKnob.getValue());  });
    setupKnob (distMixKnob,   0.0, 1.0,  p.distMix.load(),   colD, [&]{ p.distMix.store   ((float)distMixKnob.getValue());   });
    setupKnob (distBitsKnob,  1.0, 16.0, p.distBits.load(),  colD, [&]{ p.distBits.store  ((float)distBitsKnob.getValue());  });
}

void EffectsPanel::setupKnob (juce::Slider& s,
                               double lo, double hi, double val,
                               juce::Colour fillColour,
                               std::function<void()> onChange)
{
    s.setLookAndFeel  (&ScramperLAF::get());
    s.setSliderStyle  (juce::Slider::Rotary);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRange        (lo, hi);
    s.setValue        (val, juce::dontSendNotification);
    s.setColour (juce::Slider::rotarySliderFillColourId,    fillColour);
    s.setColour (juce::Slider::rotarySliderOutlineColourId, fillColour.withAlpha (0.4f));
    s.onValueChange = std::move (onChange);
    addAndMakeVisible (s);
}

void EffectsPanel::resized()
{
    const int labelW = 60;
    const int slotW  = (getWidth() - labelW) / 4;
    const int knobSz = 48;

    auto placeRow = [&] (int row,
                         juce::Slider& k1, juce::Slider& k2,
                         juce::Slider& k3, juce::Slider& k4)
    {
        const int rowY  = row * kRowH;
        const int knobY = rowY + (kRowH - knobSz) / 2;
        k1.setBounds (labelW + 0 * slotW + (slotW - knobSz) / 2, knobY, knobSz, knobSz);
        k2.setBounds (labelW + 1 * slotW + (slotW - knobSz) / 2, knobY, knobSz, knobSz);
        k3.setBounds (labelW + 2 * slotW + (slotW - knobSz) / 2, knobY, knobSz, knobSz);
        k4.setBounds (labelW + 3 * slotW + (slotW - knobSz) / 2, knobY, knobSz, knobSz);
    };

    placeRow (0, reverbRoomKnob,  reverbDampKnob,  reverbMixKnob,  reverbShimmerKnob);
    placeRow (1, delayTimeKnob,   delayFeedKnob,   delayMixKnob,   delayWowKnob);
    placeRow (2, chorusRateKnob,  chorusDepthKnob, chorusMixKnob,  chorusFlangeKnob);
    placeRow (3, distDriveKnob,   distToneKnob,    distMixKnob,    distBitsKnob);
}

void EffectsPanel::paint (juce::Graphics& g)
{
    struct RowInfo
    {
        const char* letter;
        juce::Colour colour;
        const char* name;
        const char* p1; const char* p2; const char* p3; const char* p4;
        const char* p4tip;
    };

    const RowInfo rows[4] =
    {
        { "A", juce::Colour(0xff4ec9b0), "REVERB",  "SIZE",  "DAMP", "MIX", "SHIM", "spectral" },
        { "B", juce::Colour(0xfff0c060), "DELAY",   "TIME",  "FDBK", "MIX", "WOW",  "flutter"  },
        { "C", juce::Colour(0xff90b0ff), "CHORUS",  "RATE",  "DPTH", "MIX", "FLNG", "flanger"  },
        { "D", juce::Colour(0xffff7070), "DISTORT", "DRIVE", "TONE", "MIX", "BITS", "crush"    },
    };

    const int labelW = 60;
    const int slotW  = (getWidth() - labelW) / 4;

    for (int row = 0; row < 4; ++row)
    {
        const int rowY = row * kRowH;

        // Semi-transparent rows so the box background shows through
        g.setColour (row % 2 == 0 ? juce::Colour (0xb0161625) : juce::Colour (0xb0111118));
        g.fillRect  (0, rowY, getWidth(), kRowH);

        g.setColour (rows[row].colour.withAlpha (0.7f));
        g.fillRect  (0, rowY + 3, 3, kRowH - 6);

        g.setColour (rows[row].colour);
        g.setFont   (juce::FontOptions (14.0f).withStyle ("Bold"));
        g.drawText  (rows[row].letter, 6, rowY, 18, kRowH, juce::Justification::centredLeft);

        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.setFont   (juce::FontOptions (9.0f));
        g.drawText  (rows[row].name, 24, rowY, labelW - 26, kRowH,
                     juce::Justification::centredLeft);

        const char* labels[4] = { rows[row].p1, rows[row].p2, rows[row].p3, rows[row].p4 };

        for (int col = 0; col < 4; ++col)
        {
            const int slotX  = labelW + col * slotW;
            const bool isW   = (col == 3);

            g.setColour (isW ? rows[row].colour.withAlpha (0.80f)
                             : juce::Colours::white.withAlpha (0.45f));
            g.setFont   (juce::FontOptions (9.0f));
            g.drawText  (labels[col], slotX, rowY + kRowH - 18, slotW, 11,
                         juce::Justification::centred, false);

            if (isW)
            {
                g.setColour (rows[row].colour.withAlpha (0.35f));
                g.setFont   (juce::FontOptions (7.5f));
                g.drawText  (rows[row].p4tip, slotX, rowY + kRowH - 8, slotW, 9,
                             juce::Justification::centred, false);
            }
        }

        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawHorizontalLine (rowY + kRowH - 1, 0.0f, (float) getWidth());
    }
}


//==============================================================================
// SequencerPanel
//==============================================================================
SequencerPanel::SequencerPanel (Scrampler1AudioProcessor& p)
    : processor (p)
{
    setInterceptsMouseClicks (true, false);
    setSize (400, kHeaderH);   // minimal initial size
}

SequencerPanel::~SequencerPanel()
{
    stopTimer();
}

void SequencerPanel::updateNumSlices (int n)
{
    numSlices = n;

    const int newH = kHeaderH + n * kRowH;
    setSize (getWidth() > 0 ? getWidth() : 400,
             juce::jmax (kHeaderH, newH));

    if (n > 0 && !isTimerRunning())
        startTimerHz (30);
    else if (n == 0)
        stopTimer();

    repaint();
}

void SequencerPanel::timerCallback()
{
    const int step = processor.seqCurrentStep.load();
    if (step != lastHighlightedStep)
    {
        lastHighlightedStep = step;
        repaint();
    }
}

void SequencerPanel::paint (juce::Graphics& g)
{
    const int w = getWidth();

    g.fillAll (juce::Colour (0xc00d0d18));   // semi-transparent so bg box shows

    if (numSlices == 0)
    {
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.setFont   (juce::FontOptions (12.0f));
        g.drawText  ("Load and slice a sample to use the sequencer",
                     0, 0, w, getHeight(), juce::Justification::centred);
        return;
    }

    const int curStep = processor.seqCurrentStep.load();
    const int gridW   = w - kLabelW;
    const int N       = juce::jmax (1, processor.seqNumSteps.load());
    const int cellW   = juce::jmax (1, gridW / N);
    const bool seqActive = processor.seqEnabled.load() && processor.isPlaying.load();

    // ── Step-number header ────────────────────────────────────────────────────
    g.setColour (juce::Colour (0xff111122));
    g.fillRect  (0, 0, kLabelW, kHeaderH);

    g.setFont   (juce::FontOptions (8.0f));
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.drawText  ("SL", 0, 0, kLabelW, kHeaderH, juce::Justification::centred);

    for (int s = 0; s < N; ++s)
    {
        const int  cx    = kLabelW + s * cellW;
        const bool isBar = (s % 4 == 0);

        g.setColour (isBar ? juce::Colour (0xff1e1e38) : juce::Colour (0xff161625));
        g.fillRect  (cx, 0, cellW, kHeaderH);

        g.setColour (isBar ? juce::Colour (0xff9090cc) : juce::Colour (0xff555577));
        g.setFont   (juce::FontOptions (9.0f));
        g.drawText  (juce::String (s + 1), cx, 0, cellW, kHeaderH,
                     juce::Justification::centred);
    }

    // Header bottom separator
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawHorizontalLine (kHeaderH - 1, 0.0f, (float) w);

    // ── Slice rows ────────────────────────────────────────────────────────────
    for (int row = 0; row < numSlices; ++row)
    {
        const int rowY = kHeaderH + row * kRowH;

        const bool rowIsPlaying = seqActive && (curStep >= 0) && (curStep < N) &&
                                  (processor.seqSliceForStep[curStep].load() == row);

        // Slice label cell
        g.setColour (rowIsPlaying ? juce::Colour (0xff26264a)
                                  : juce::Colour (0xff141422));
        g.fillRect (0, rowY, kLabelW, kRowH);

        g.setColour (rowIsPlaying ? juce::Colour (0xffb070ff)
                                  : juce::Colours::white.withAlpha (0.40f));
        g.setFont   (juce::FontOptions (10.0f));
        g.drawText  (juce::String (row + 1), 0, rowY, kLabelW, kRowH,
                     juce::Justification::centred);

        // Step cells
        for (int s = 0; s < N; ++s)
        {
            const int  sliceForStep = processor.seqSliceForStep[s].load();
            const bool isActive     = (sliceForStep == row);
            const bool isCurStep    = seqActive && (s == curStep);
            const bool isBar        = (s % 4 == 0);
            const int  cx           = kLabelW + s * cellW;

            juce::Colour bg;
            if (isCurStep && isActive)
                bg = juce::Colour (0xffcc88ff);   // currently playing + lit
            else if (isCurStep)
                bg = juce::Colour (0xff22223a);   // playhead column, not lit
            else if (isActive)
                bg = juce::Colour (0xff7030c0);   // lit (assigned) cell
            else if (isBar)
                bg = juce::Colour (0xff191926);   // downbeat background
            else
                bg = juce::Colour (0xff131320);   // normal background

            g.setColour (bg);
            g.fillRect  (cx + 1, rowY + 1, cellW - 2, kRowH - 2);

            // Subtle top-edge glow on lit cells
            if (isActive && !isCurStep)
            {
                g.setColour (juce::Colour (0xffb060ff).withAlpha (0.22f));
                g.fillRect  (cx + 1, rowY + 1, cellW - 2, 3);
            }

            // Cell border
            g.setColour (juce::Colour (0xff1e1e30));
            g.drawRect  (cx, rowY, cellW, kRowH);
        }

        // Row separator
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawHorizontalLine (rowY + kRowH - 1, 0.0f, (float) w);
    }

    // Outer border
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawRect  (getLocalBounds());
}

void SequencerPanel::mouseDown (const juce::MouseEvent& e)
{
    if (numSlices == 0) return;

    const int mx = e.x, my = e.y;
    if (mx < kLabelW || my < kHeaderH) return;

    const int N     = juce::jmax (1, processor.seqNumSteps.load());
    const int gridW = getWidth() - kLabelW;
    const int cellW = juce::jmax (1, gridW / N);

    const int step = juce::jlimit (0, N - 1, (mx - kLabelW) / cellW);
    const int row  = (my - kHeaderH) / kRowH;

    if (row < 0 || row >= numSlices) return;

    // Toggle: clicking the active row silences the step; clicking another row assigns it
    const int current = processor.seqSliceForStep[step].load();
    processor.seqSliceForStep[step].store (current == row ? -1 : row);

    // Notify the editor so it can update the waveform display and channel strip order
    if (onSeqChanged) onSeqChanged();

    repaint();
}


//==============================================================================
// ChannelStripArea
//==============================================================================

ChannelStripArea::ChannelStripArea (Scrampler1AudioProcessor& p)
    : processor (p)
{
    setInterceptsMouseClicks (true, true);
}

ChannelStripArea::~ChannelStripArea() { stopTimer(); }

//------------------------------------------------------------------------------
// knob slot geometry helpers
//   Slots 0=LVL  1=PCH  2=A  3=B  4=C  5=D
static int slotX (int w, int slot)
{
    const int rightW  = w - ChannelStripArea::kInfoW;
    const int slotW   = rightW / 6;
    return ChannelStripArea::kInfoW + slot * slotW + (slotW - ChannelStripArea::kKnobSlotW) / 2;
}

//------------------------------------------------------------------------------
void ChannelStripArea::buildControls (const std::vector<int>& sliceOrder)
{
    for (auto& sc : sliceControls)
    {
        removeChildComponent (&sc->levelKnob);
        removeChildComponent (&sc->pitchKnob);
        removeChildComponent (&sc->reverseBtn);
        removeChildComponent (&sc->stretchKnob);
        removeChildComponent (&sc->sendA);
        removeChildComponent (&sc->sendB);
        removeChildComponent (&sc->sendC);
        removeChildComponent (&sc->sendD);
    }
    sliceControls.clear();

    const juce::Colour colLvl { 0xffe0e0e0 };
    const juce::Colour colPch { 0xffb0c8ff };
    const juce::Colour colABC[4] =
    {
        juce::Colour (0xff4ec9b0),
        juce::Colour (0xfff0c060),
        juce::Colour (0xff90b0ff),
        juce::Colour (0xffff7070)
    };

    // sliceOrder[i] = processor slice index for visual row i.
    // visRow   — index into sliceControls[] (which widget to read/write)
    // procIdx  — index into processor.sliceLevel[] etc. (which audio data)
    for (int i = 0; i < (int) sliceOrder.size() && i < processor.MAX_SLICES; ++i)
    {
        const int procIdx = juce::jlimit (0, processor.MAX_SLICES - 1, sliceOrder[i]);
        auto sc = std::make_unique<SliceControls>();

        sc->levelKnob.setLookAndFeel  (&ScramperLAF::get());
        sc->levelKnob.setSliderStyle  (juce::Slider::Rotary);
        sc->levelKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        sc->levelKnob.setRange        (0.0, 1.5);
        sc->levelKnob.setValue        (processor.sliceLevel[procIdx].load(), juce::dontSendNotification);
        sc->levelKnob.setColour (juce::Slider::rotarySliderFillColourId,    colLvl);
        sc->levelKnob.setColour (juce::Slider::rotarySliderOutlineColourId, colLvl.withAlpha (0.35f));
        { const int visRow = i, pi = procIdx;
          sc->levelKnob.onValueChange = [&, visRow, pi]
          { processor.sliceLevel[pi].store ((float) sliceControls[(size_t) visRow]->levelKnob.getValue()); };
        }
        addAndMakeVisible (sc->levelKnob);

        sc->pitchKnob.setLookAndFeel  (&ScramperLAF::get());
        sc->pitchKnob.setSliderStyle  (juce::Slider::Rotary);
        sc->pitchKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        sc->pitchKnob.setRange        (-12.0, 12.0);
        sc->pitchKnob.setValue        (processor.slicePitch[procIdx].load(), juce::dontSendNotification);
        sc->pitchKnob.setColour (juce::Slider::rotarySliderFillColourId,    colPch);
        sc->pitchKnob.setColour (juce::Slider::rotarySliderOutlineColourId, colPch.withAlpha (0.35f));
        { const int visRow = i, pi = procIdx;
          sc->pitchKnob.onValueChange = [&, visRow, pi]
          { processor.slicePitch[pi].store ((float) sliceControls[(size_t) visRow]->pitchKnob.getValue()); };
        }
        addAndMakeVisible (sc->pitchKnob);

        sc->reverseBtn.setButtonText ("REV");
        sc->reverseBtn.setClickingTogglesState (true);
        sc->reverseBtn.setToggleState (processor.sliceReverse[procIdx].load(), juce::dontSendNotification);
        sc->reverseBtn.setColour (juce::TextButton::buttonColourId,   juce::Colour (0xff2a1a3a));
        sc->reverseBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff7040c0));
        sc->reverseBtn.setColour (juce::TextButton::textColourOffId,  juce::Colours::lightgrey);
        sc->reverseBtn.setColour (juce::TextButton::textColourOnId,   juce::Colours::white);
        { const int visRow = i, pi = procIdx;
          sc->reverseBtn.onClick = [&, visRow, pi]
          { processor.sliceReverse[pi].store (sliceControls[(size_t) visRow]->reverseBtn.getToggleState()); };
        }
        addAndMakeVisible (sc->reverseBtn);

        // Stretch slider — content playback rate (0.5×–2.0×), horizontal bar next to REV.
        // ×1.0 (no stretch) is the visual centre and snaps sticky when close.
        // >1.0: content exhausted early → silence fills rest of slice duration.
        // <1.0: content is cut off at the slice boundary.
        {
            // Skew so the slider's visual midpoint == ×1.0 (unity, no stretch).
            juce::NormalisableRange<double> stretchRange (0.5, 2.0);
            stretchRange.setSkewForCentre (1.0);

            sc->stretchKnob.setSliderStyle  (juce::Slider::LinearBar);
            sc->stretchKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            sc->stretchKnob.setNormalisableRange (stretchRange);
            sc->stretchKnob.setValue             (juce::jlimit (0.5, 2.0, (double) processor.sliceStretch[procIdx].load()),
                                                  juce::dontSendNotification);
            sc->stretchKnob.setDoubleClickReturnValue (true, 1.0);   // double-click resets to ×1.0
            sc->stretchKnob.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff131320));
            sc->stretchKnob.setColour (juce::Slider::thumbColourId,      juce::Colour (0xffff9050));
            sc->stretchKnob.setColour (juce::Slider::trackColourId,      juce::Colour (0xffff9050).withAlpha (0.65f));
            const int visRow = i, pi = procIdx;
            sc->stretchKnob.onValueChange = [&, visRow, pi]
            {
                auto& sk = sliceControls[(size_t) visRow]->stretchKnob;
                double v = sk.getValue();
                // Sticky centre: values within ±0.05 of ×1.0 snap to exactly ×1.0.
                // setValue with dontSendNotification won't re-enter this lambda.
                if (std::abs (v - 1.0) < 0.05)
                {
                    v = 1.0;
                    sk.setValue (1.0, juce::dontSendNotification);
                }
                processor.sliceStretch[pi].store ((float) v);
            };
            addAndMakeVisible (sc->stretchKnob);
        }

        juce::Slider* sends[4] = { &sc->sendA, &sc->sendB, &sc->sendC, &sc->sendD };
        for (int e = 0; e < 4; ++e)
        {
            const int visRow = i, pi = procIdx, ei = e;
            auto& s = *sends[e];
            s.setLookAndFeel  (&ScramperLAF::get());
            s.setSliderStyle  (juce::Slider::Rotary);
            s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.setRange        (0.0, 1.0);
            s.setValue        (processor.sendLevel[procIdx][e].load(), juce::dontSendNotification);
            s.setColour (juce::Slider::rotarySliderFillColourId,    colABC[e]);
            s.setColour (juce::Slider::rotarySliderOutlineColourId, colABC[e].withAlpha (0.35f));
            s.onValueChange = [&, visRow, pi, ei]
            {
                juce::Slider* snds[4] = { &sliceControls[(size_t) visRow]->sendA,
                                          &sliceControls[(size_t) visRow]->sendB,
                                          &sliceControls[(size_t) visRow]->sendC,
                                          &sliceControls[(size_t) visRow]->sendD };
                processor.sendLevel[pi][ei].store ((float) snds[ei]->getValue());
            };
            addAndMakeVisible (s);
        }

        sliceControls.push_back (std::move (sc));
    }
}

void ChannelStripArea::positionControls()
{
    const int numSlices = getNumSlices();
    const int w         = getWidth();
    const int knobSz    = kKnobSlotW - 2;
    const int knobY     = (kStripH - knobSz) / 2;

    for (int i = 0; i < numSlices && i < (int) sliceControls.size(); ++i)
    {
        const int y  = i * kStripH;
        auto& sc     = *sliceControls[(size_t) i];
        const int ky = y + 8 + (kStripH - 8 - knobSz) / 2;

        sc.levelKnob.setBounds (slotX (w, 0), ky, knobSz, knobSz);
        sc.pitchKnob.setBounds (slotX (w, 1), ky, knobSz, knobSz);
        sc.sendA.setBounds     (slotX (w, 2), ky, knobSz, knobSz);
        sc.sendB.setBounds     (slotX (w, 3), ky, knobSz, knobSz);
        sc.sendC.setBounds     (slotX (w, 4), ky, knobSz, knobSz);
        sc.sendD.setBounds     (slotX (w, 5), ky, knobSz, knobSz);

        sc.reverseBtn.setBounds  (32, y + kStripH - 22, 36, 17);
        // Stretch bar: horizontal LinearBar, same row as REV, immediately to its right.
        // Width 58 px fills the remaining space before the knob section divider.
        sc.stretchKnob.setBounds (72, y + kStripH - 22, 58, 15);
    }

    (void) knobY;
}

void ChannelStripArea::setSlices (const std::vector<int>& slicePoints,
                                  double sr, int totalSamples)
{
    boundaries.clear();
    sampleRate = sr;

    if (totalSamples > 0)
    {
        boundaries.push_back (0);
        for (int p : slicePoints)
            if (p > 0 && p < totalSamples)
                boundaries.push_back (p);
        boundaries.push_back (totalSamples);
    }

    currentHighlightedSlice = -1;
    hoveredSlice            = -1;
    sliceDisplayOrder.clear();   // natural order; reset any previous scramble display

    const int numSlices = getNumSlices();
    setSize (juce::jmax (1, getWidth()), numSlices * kStripH);

    // Build natural-order controls: visual row i → processor index i
    std::vector<int> naturalOrder ((size_t) numSlices);
    for (int i = 0; i < numSlices; ++i) naturalOrder[(size_t) i] = i;
    buildControls (naturalOrder);
    positionControls();

    if (numSlices > 0) { startTimerHz (30); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    else               { stopTimer(); }

    repaint();
}

void ChannelStripArea::clearSlices()
{
    stopTimer();
    boundaries.clear();
    sliceDisplayOrder.clear();
    currentHighlightedSlice = -1;
    hoveredSlice            = -1;

    for (auto& sc : sliceControls)
    {
        removeChildComponent (&sc->levelKnob);
        removeChildComponent (&sc->pitchKnob);
        removeChildComponent (&sc->reverseBtn);
        removeChildComponent (&sc->stretchKnob);
        removeChildComponent (&sc->sendA);
        removeChildComponent (&sc->sendB);
        removeChildComponent (&sc->sendC);
        removeChildComponent (&sc->sendD);
    }
    sliceControls.clear();

    setSize (juce::jmax (1, getWidth()), 0);
    repaint();
}

int ChannelStripArea::getNumSlices() const
{
    const int n = (int) boundaries.size();
    return (n >= 2) ? (n - 1) : 0;
}

void ChannelStripArea::setDisplayOrder (const std::vector<int>& order)
{
    sliceDisplayOrder = order;

    const int n = getNumSlices();
    if (n == 0) return;

    if (!order.empty())
    {
        buildControls (order);
    }
    else
    {
        // Natural order: visual row i → processor index i
        std::vector<int> nat ((size_t) n);
        for (int i = 0; i < n; ++i) nat[(size_t) i] = i;
        buildControls (nat);
    }

    positionControls();
    repaint();
}

void ChannelStripArea::resized() { positionControls(); }

//------------------------------------------------------------------------------
void ChannelStripArea::timerCallback()
{
    const int numSlices = getNumSlices();
    if (numSlices == 0) return;

    const bool playing = processor.isPlaying.load();
    if (!playing)
    {
        if (currentHighlightedSlice != -1) { currentHighlightedSlice = -1; repaint(); }
        return;
    }

    const int pos = processor.playheadPosition.load();
    int newLight  = -1;
    for (int i = 0; i < numSlices; ++i)
        if (pos >= boundaries[i] && pos < boundaries[i + 1]) { newLight = i; break; }

    if (newLight != currentHighlightedSlice) { currentHighlightedSlice = newLight; repaint(); }
}

//------------------------------------------------------------------------------
void ChannelStripArea::paint (juce::Graphics& g)
{
    const int numSlices = getNumSlices();
    if (numSlices == 0) return;

    const int w = getWidth();
    // No fillAll — component is transparent; each row draws its own background over the image.

    static const char* slotLabels[6] = { "LVL", "PCH", "A", "B", "C", "D" };
    const juce::Colour slotColours[6] =
    {
        juce::Colour (0xffe0e0e0),
        juce::Colour (0xffb0c8ff),
        juce::Colour (0xff4ec9b0),
        juce::Colour (0xfff0c060),
        juce::Colour (0xff90b0ff),
        juce::Colour (0xffff7070)
    };

    const int rightW = w - kInfoW;
    const int slotW  = rightW / 6;

    for (int i = 0; i < numSlices; ++i)
    {
        const int  y        = i * kStripH;
        const bool isActive = (i == currentHighlightedSlice);
        const bool isHover  = (i == hoveredSlice);

        const juce::Colour bg = isActive ? juce::Colour (0xff0a2845)
                              : isHover  ? juce::Colour (0xff1e1e38)
                                         : juce::Colour (0xff161625);
        g.setColour (bg);
        g.fillRect  (0, y, w, kStripH);

        g.setColour (isActive ? juce::Colour (0xff4ec9b0) : juce::Colour (0xff2a4a4a));
        g.fillRect  (0, y, 3, kStripH);

        // When a scramble display order is active, show the natural (source) slice
        // number and its original time range, so the user sees which slice this is.
        const int srcIdx = (!sliceDisplayOrder.empty() && i < (int) sliceDisplayOrder.size())
                           ? sliceDisplayOrder[i] : i;

        g.setColour (isActive ? juce::Colour (0xff4ec9b0) : juce::Colours::white.withAlpha (0.35f));
        g.setFont   (juce::FontOptions (10.0f));
        g.drawText  (juce::String (srcIdx + 1).paddedLeft ('0', 2), 5, y, 20, kStripH,
                     juce::Justification::centredLeft);

        const float cy = (float) y + kStripH * 0.4f;
        juce::Path tri;
        tri.addTriangle (30.f, cy - 5.f, 30.f, cy + 5.f, 40.f, cy);
        g.setColour (isActive ? juce::Colour (0xff4ec9b0) : juce::Colours::white.withAlpha (0.28f));
        g.fillPath  (tri);

        // "STR" label sits just above the horizontal stretch bar (x=72, same row as REV)
        g.setColour (juce::Colour (0xffff9050).withAlpha (isActive ? 0.90f : 0.55f));
        g.setFont   (juce::FontOptions (7.5f));
        g.drawText  ("STR", 72, y + kStripH - 36, 58, 10, juce::Justification::centred);

        // Time range: floats at the top of the info section (clear of REV+STR row)
        if (sampleRate > 0.0 && srcIdx + 1 < (int) boundaries.size())
        {
            const double startSec = boundaries[srcIdx]     / sampleRate;
            const double endSec   = boundaries[srcIdx + 1] / sampleRate;
            const juce::String range = juce::String (startSec, 2) + "s-" + juce::String (endSec, 2) + "s";
            g.setColour (juce::Colours::white.withAlpha (isActive ? 0.85f : 0.50f));
            g.setFont   (juce::FontOptions (9.0f));
            g.drawText  (range, 72, y + 4, kInfoW - 75, kStripH - 30,
                         juce::Justification::centredLeft);
        }

        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawVerticalLine (kInfoW - 1, (float) y, (float)(y + kStripH));

        g.setFont (juce::FontOptions (8.0f));
        for (int sl = 0; sl < 6; ++sl)
        {
            const int sx = kInfoW + sl * slotW;
            g.setColour (slotColours[sl].withAlpha (isActive ? 0.9f : 0.60f));
            g.drawText  (slotLabels[sl], sx, y + 2, slotW, 10, juce::Justification::centred);
        }

        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine (y + kStripH - 1, 0.0f, (float) w);
    }
}

//------------------------------------------------------------------------------
void ChannelStripArea::mouseDown (const juce::MouseEvent& e)
{
    const int numSlices = getNumSlices();
    if (numSlices == 0) return;

    if (e.x >= kInfoW) return;
    const int clicked = e.y / kStripH;
    if (clicked >= 0 && clicked < numSlices)
    {
        const int yInStrip = e.y - clicked * kStripH;
        if (e.x >= 32 && e.x <= 68 && yInStrip >= kStripH - 22) return;
        processor.playSlice (boundaries[clicked], boundaries[clicked + 1]);
    }
}

void ChannelStripArea::mouseMove (const juce::MouseEvent& e)
{
    const int numSlices  = getNumSlices();
    const int nowHovered = (numSlices > 0) ? (e.y / kStripH) : -1;
    const int clamped    = (nowHovered >= 0 && nowHovered < numSlices) ? nowHovered : -1;
    if (clamped != hoveredSlice) { hoveredSlice = clamped; repaint(); }
}

void ChannelStripArea::mouseExit (const juce::MouseEvent&)
{
    if (hoveredSlice != -1) { hoveredSlice = -1; repaint(); }
}


//==============================================================================
// WaveformDisplay
//==============================================================================

WaveformDisplay::WaveformDisplay (Scrampler1AudioProcessor& p)
    : processor (p)
{
    setInterceptsMouseClicks (true, false);
}

WaveformDisplay::~WaveformDisplay() { stopTimer(); }

void WaveformDisplay::fileLoaded()
{
    const int w = (getWidth() > 0) ? getWidth() : kEditorW;
    processor.buildWaveformThumbnail (thumbnailData, w);
    hasFile = true;
    startTimerHz (30);
    repaint();
}

void WaveformDisplay::fileClear()
{
    stopTimer();
    thumbnailData.clear();
    displaySlicePoints.clear();
    hasFile = false;
    repaint();
}

void WaveformDisplay::setSlicePoints (const std::vector<int>& points)
{
    displaySlicePoints = points;
    repaint();
}

void WaveformDisplay::rebuildThumbnailScrambled (const std::vector<int>& naturalBoundaries,
                                                  const std::vector<int>& scrambleOrder)
{
    if (!hasFile) return;
    const int w = (getWidth() > 0) ? getWidth() : kEditorW;
    processor.buildWaveformThumbnailScrambled (thumbnailData, w, naturalBoundaries, scrambleOrder);
    repaint();
}

void WaveformDisplay::timerCallback() { repaint(); }

void WaveformDisplay::resized()
{
    playBtnBounds = juce::Rectangle<int> (5, getHeight() - 27, 26, 22);
    if (hasFile) fileLoaded();
}

void WaveformDisplay::mouseDown (const juce::MouseEvent& e)
{
    if (playBtnBounds.contains (e.getPosition()))
    {
        processor.playRangeEnd.store (-1);
        processor.isLooping.store (true);
        processor.isPlaying.store (!processor.isPlaying.load());
    }
}

void WaveformDisplay::paint (juce::Graphics& g)
{
    const int w = getWidth(), h = getHeight();
    // No fillAll — component is transparent so the background image shows through Box 1.

    if (!hasFile || thumbnailData.empty())
    {
        g.setColour (juce::Colours::white.withAlpha (0.30f));
        g.setFont   (juce::FontOptions (13.0f));
        g.drawFittedText ("Drop a WAV file here  (max 15s)", getLocalBounds(),
                          juce::Justification::centred, 1);
    }
    else
    {
        const float rulerH = 20.0f;
        const float waveH  = (float) h - rulerH;
        const float midY   = waveH * 0.5f;

        g.setColour (juce::Colour (0xff07070f));
        g.fillRect  (0.0f, waveH, (float) w, rulerH);

        const int numBars = (int) thumbnailData.size();
        for (int i = 0; i < numBars && i < w; ++i)
        {
            const float yTop    = midY - thumbnailData[(size_t)i].second * midY;
            const float yBottom = midY - thumbnailData[(size_t)i].first  * midY;
            g.setColour (juce::Colour (0xff4ec9b0).withAlpha (0.80f));
            g.drawLine  ((float) i, yTop, (float) i, yBottom, 1.0f);
        }

        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawHorizontalLine ((int) midY, 0.0f, (float) w);

        const int totalSamples = processor.fileLengthInSamples.load();

        if (!displaySlicePoints.empty() && totalSamples > 0)
        {
            for (int slicePos : displaySlicePoints)
            {
                const float sx = (float) slicePos / (float) totalSamples * (float) w;
                g.setColour (juce::Colour (0xffff9500).withAlpha (0.85f));
                g.drawLine  (sx, 0.0f, sx, waveH, 1.0f);
                juce::Path tri;
                tri.addTriangle (sx, 5.0f, sx - 4.0f, 0.0f, sx + 4.0f, 0.0f);
                g.fillPath (tri);
            }
        }

        const int playPos = processor.playheadPosition.load();
        if (totalSamples > 0)
        {
            const float px = (float) playPos / (float) totalSamples * (float) w;
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.drawLine  (px, 0.0f, px, waveH, 1.5f);
        }
    }

    // ── Play / Pause button ───────────────────────────────────────────────────
    const bool playing = processor.isPlaying.load();
    const juce::Rectangle<float> btnR = playBtnBounds.toFloat();

    g.setColour (juce::Colour (0xff1a1a3a).withAlpha (0.88f));
    g.fillRoundedRectangle (btnR, 3.0f);
    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.drawRoundedRectangle (btnR, 3.0f, 1.0f);

    g.setColour (juce::Colours::white.withAlpha (playing ? 0.90f : 0.65f));
    if (playing)
    {
        const float bw = btnR.getWidth(), bh = btnR.getHeight();
        const float bx = btnR.getX(),     by = btnR.getY();
        const float barW = 3.5f, barH = bh * 0.52f, barY = by + bh * 0.24f;
        g.fillRect (bx + bw * 0.28f, barY, barW, barH);
        g.fillRect (bx + bw * 0.54f, barY, barW, barH);
    }
    else
    {
        const float bw = btnR.getWidth(), bh = btnR.getHeight();
        const float bx = btnR.getX(),     by = btnR.getY();
        juce::Path tri;
        tri.addTriangle (bx + bw * 0.28f, by + bh * 0.18f,
                         bx + bw * 0.28f, by + bh * 0.82f,
                         bx + bw * 0.82f, by + bh * 0.50f);
        g.fillPath (tri);
    }

    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRect  (getLocalBounds());
}


//==============================================================================
// Scrampler1AudioProcessorEditor
//==============================================================================

Scrampler1AudioProcessorEditor::Scrampler1AudioProcessorEditor (Scrampler1AudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p),
      waveformDisplay  (p),
      channelStripArea (p),
      sequencerPanel   (p),
      effectsPanel     (p)
{
    setSize (kEditorW, kBaseH);
    setOpaque (true);              // we always fill every pixel — prevents focus-regain ghost overlay
    setWantsKeyboardFocus (true);

    // Load embedded background image (used for CUT tab only)
    bgImage = juce::ImageCache::getFromMemory (BinaryData::scrmplr_bg2_png,
                                               BinaryData::scrmplr_bg2_pngSize);

    addAndMakeVisible (waveformDisplay);

    // ── Channel strip viewport ────────────────────────────────────────────────
    channelStripViewport.setViewedComponent (&channelStripArea, false);
    channelStripViewport.setScrollBarsShown (true, false);
    channelStripViewport.setScrollBarThickness (8);
    addAndMakeVisible (channelStripViewport);
    channelStripViewport.setVisible (false);

    // ── Effects viewport ──────────────────────────────────────────────────────
    effectsViewport.setViewedComponent (&effectsPanel, false);
    effectsViewport.setScrollBarsShown (true, false);
    effectsViewport.setScrollBarThickness (8);
    addAndMakeVisible (effectsViewport);
    effectsViewport.setVisible (false);

    // ── Sequencer viewport ────────────────────────────────────────────────────
    sequencerViewport.setViewedComponent (&sequencerPanel, false);
    sequencerViewport.setScrollBarsShown (true, false);
    sequencerViewport.setScrollBarThickness (8);
    addAndMakeVisible (sequencerViewport);
    sequencerViewport.setVisible (false);

    // ── Tab buttons ───────────────────────────────────────────────────────────
    auto setupTab = [&] (juce::TextButton& btn, const juce::String& label)
    {
        btn.setName        (label);
        btn.setButtonText  ("");    // image provides the tab label
        btn.setLookAndFeel (&ScramperLAF::get());
        btn.setColour (juce::TextButton::buttonColourId,  juce::Colour (0x00000000));
        btn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff3a80a0));
        // Keep component in the hierarchy (so getBounds() works in mouseDown/paint)
        // but NEVER visible — JUCE must never paint or composite this button.
        // Mouse events go to the editor via normal parent-hit-testing.
        btn.setInterceptsMouseClicks (false, false);
        btn.setWantsKeyboardFocus    (false);
        addChildComponent (btn);   // added but permanently invisible
    };
    setupTab (tabCutBtn, "CUT");
    setupTab (tabFxBtn,  "FX");
    setupTab (tabSeqBtn, "SEQ");
    // onClick handled in editor::mouseDown (buttons pass clicks to parent)

    // ── Slice row ─────────────────────────────────────────────────────────────
    sliceLabel.setText              ("SLICE:", juce::dontSendNotification);
    sliceLabel.setJustificationType (juce::Justification::centredRight);
    sliceLabel.setFont              (juce::FontOptions (10.0f));
    sliceLabel.setColour            (juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible (sliceLabel);

    const auto setupSliceBtn = [this] (juce::TextButton& btn,
                                       const juce::String& label,
                                       SliceMode mode)
    {
        btn.setName        (label);
        btn.setButtonText  (label);
        btn.setLookAndFeel (&ScramperLAF::get());
        btn.setColour (juce::TextButton::buttonColourId,  juce::Colour (0xff2d2d4a));
        btn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        btn.onClick = [this, mode]
        {
            activeSliceMode = mode;
            updateSliceButtonStyles();
            audioProcessor.autoSlice (mode);
            waveformDisplay.fileLoaded();
            waveformDisplay.setSlicePoints (audioProcessor.getSlicePoints());
            // Lock trim; keep state as Sliced (even if re-slicing from Sliced).
            if (workflowState != WorkflowState::Scrambled)
                workflowState = WorkflowState::Sliced;
            updateChannelStrips();
            updateWorkflowButtons();
        };
        addAndMakeVisible (btn);
    };

    // Beat button has custom cycling behaviour: repeated clicks cycle through
    // 1/4 → 1/8 → 1/3 subdivisions.  Other modes just call setupSliceBtn normally.
    sliceBeatButton.setName       ("Beat");
    sliceBeatButton.setButtonText ("Beat");
    sliceBeatButton.setLookAndFeel (&ScramperLAF::get());
    sliceBeatButton.setColour (juce::TextButton::buttonColourId,  juce::Colour (0xff2d2d4a));
    sliceBeatButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    sliceBeatButton.onClick = [this]
    {
        if (activeSliceMode == SliceMode::Beat)
            beatCycleIndex = (beatCycleIndex + 1) % 3;
        else
        {
            beatCycleIndex = 0;
            activeSliceMode = SliceMode::Beat;
        }
        static const char* const labels[] = { "Beat 1/4", "Beat 1/8", "Beat 1/3" };
        sliceBeatButton.setButtonText (labels[beatCycleIndex]);
        updateSliceButtonStyles();
        audioProcessor.autoSlice (SliceMode::Beat, beatCycleIndex);
        waveformDisplay.fileLoaded();
        waveformDisplay.setSlicePoints (audioProcessor.getSlicePoints());
        if (workflowState != WorkflowState::Scrambled)
            workflowState = WorkflowState::Sliced;
        updateChannelStrips();
        updateWorkflowButtons();
    };
    addAndMakeVisible (sliceBeatButton);

    setupSliceBtn (sliceTransientButton, "Transient", SliceMode::Transient);
    setupSliceBtn (sliceRandomButton,    "Random",    SliceMode::Random);

    sliceClearButton.setName        ("Clear");
    sliceClearButton.setButtonText  ("Clear");
    sliceClearButton.setLookAndFeel (&ScramperLAF::get());
    sliceClearButton.setColour (juce::TextButton::buttonColourId,  juce::Colour (0xff2d2d4a));
    sliceClearButton.setColour (juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    sliceClearButton.onClick = [this]
    {
        activeSliceMode = SliceMode::None;
        beatCycleIndex  = 0;
        sliceBeatButton.setButtonText ("Beat");
        updateSliceButtonStyles();
        audioProcessor.clearSlices();
        audioProcessor.resetScrambleOrder();   // also clear any scramble

        workflowState = WorkflowState::SliceReady;
        waveformDisplay.fileLoaded();
        waveformDisplay.setSlicePoints ({});

        updateChannelStrips();
        updateWorkflowButtons();
    };
    addAndMakeVisible (sliceClearButton);

    // ── Scramble / Reset buttons ──────────────────────────────────────────────
    scrambleButton.setName        ("SCRAMBLE");
    scrambleButton.setButtonText  ("");   // image provides the label
    scrambleButton.setLookAndFeel (&ScramperLAF::get());
    scrambleButton.setColour (juce::TextButton::buttonColourId,  juce::Colour (0xff3a1a5a));
    scrambleButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    // Pass mouse events to editor (same reason as tab buttons above — no hover overlays)
    scrambleButton.setInterceptsMouseClicks (false, false);
    scrambleButton.setWantsKeyboardFocus    (false);
    // onClick handled in editor::mouseDown; permanently invisible — never painted.
    addChildComponent (scrambleButton);

    resetOrderButton.setName        ("Reset");
    resetOrderButton.setButtonText  ("Reset Order");
    resetOrderButton.setLookAndFeel (&ScramperLAF::get());
    resetOrderButton.setColour (juce::TextButton::buttonColourId,  juce::Colour (0xff1a1a3a));
    resetOrderButton.setColour (juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    resetOrderButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    resetOrderButton.onClick = [this]
    {
        audioProcessor.resetScrambleOrder();
        resetScrambleVisuals();
        workflowState = WorkflowState::Sliced;   // re-enable slicing
        updateWorkflowButtons();
        repaint();
    };
    addAndMakeVisible (resetOrderButton);
    resetOrderButton.setVisible (false);

    showTab (ActiveTab::Cut);

    // ── Sequencer-change callback ──────────────────────────────────────────────
    // Called every time the user clicks a cell in the SEQ grid.
    // Rebuilds the waveform thumbnail to show audio in the new step-playback order,
    // and reorders channel strips to match.
    sequencerPanel.onSeqChanged = [this]()
    {
        const auto slicePoints  = audioProcessor.getSlicePoints();
        const int  total        = audioProcessor.fileLengthInSamples.load();
        if (slicePoints.empty() || total <= 0) return;

        // Build full boundary list
        std::vector<int> bounds;
        bounds.push_back (0);
        for (int p : slicePoints)
            if (p > 0 && p < total) bounds.push_back (p);
        bounds.push_back (total);

        const int n = (int) bounds.size() - 1;   // number of slices

        // Build per-step content-slice mapping from the sequencer grid.
        // seqSliceForStep[s] = which processor slice plays at step s (-1 = silence).
        std::vector<int> seqOrder ((size_t) n);
        for (int s = 0; s < n; ++s)
        {
            const int sl = audioProcessor.seqSliceForStep[s].load();
            seqOrder[(size_t) s] = (sl >= 0 && sl < n) ? sl : s;   // natural fallback for silent
        }

        waveformDisplay.rebuildThumbnailScrambled (bounds, seqOrder);
        channelStripArea.setDisplayOrder (seqOrder);
    };

}

Scrampler1AudioProcessorEditor::~Scrampler1AudioProcessorEditor()
{
    stopTimer();
}

void Scrampler1AudioProcessorEditor::timerCallback()
{
    // Decay glitch effect over ~12 frames at 60 fps → ~200 ms
    if (glitchAlpha > 0.0f)
    {
        glitchAlpha -= 0.10f;
        if (glitchAlpha <= 0.0f) { glitchAlpha = 0.0f; stopTimer(); }
        ++glitchFrames;
        repaint();
    }
}

//------------------------------------------------------------------------------
bool Scrampler1AudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey)
    {
        audioProcessor.playRangeEnd.store (-1);
        audioProcessor.isLooping.store (true);
        audioProcessor.isPlaying.store (!audioProcessor.isPlaying.load());
        return true;
    }
    return false;
}

//------------------------------------------------------------------------------
// Mouse routing for image-backed buttons (SCRAMBLE / CUT / FX / SEQ).
// Those buttons use setInterceptsMouseClicks(false,false) so ALL their mouse
// events bubble up to the editor.  We dispatch manually — JUCE's Button hover
// and focus machinery never fires, so no opaque overlays can appear.
//------------------------------------------------------------------------------
void Scrampler1AudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    const juce::Point<int> pos = e.getPosition();

    if (scrambleEnabled && scrambleButton.getBounds().contains (pos))
    {
        audioProcessor.scramble();
        applyScrambleVisuals();
        workflowState = WorkflowState::Scrambled;   // lock slice buttons
        updateWorkflowButtons();
        glitchAlpha  = 1.0f;
        glitchFrames = 0;
        startTimerHz (60);
        repaint();
    }
    else if (tabCutBtn.getBounds().contains (pos))  showTab (ActiveTab::Cut);
    else if (tabFxBtn .getBounds().contains (pos))  showTab (ActiveTab::Fx);
    else if (tabSeqBtn.getBounds().contains (pos))  showTab (ActiveTab::Seq);
}

void Scrampler1AudioProcessorEditor::mouseMove (const juce::MouseEvent& e)
{
    const juce::Point<int> pos = e.getPosition();
    const bool overBtn =
        (scrambleEnabled && scrambleButton.getBounds().contains (pos)) ||
        tabCutBtn.getBounds().contains (pos) ||
        tabFxBtn .getBounds().contains (pos) ||
        tabSeqBtn.getBounds().contains (pos);
    setMouseCursor (overBtn ? juce::MouseCursor::PointingHandCursor
                            : juce::MouseCursor::NormalCursor);
}

void Scrampler1AudioProcessorEditor::mouseExit (const juce::MouseEvent&)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

//------------------------------------------------------------------------------
void Scrampler1AudioProcessorEditor::showTab (ActiveTab tab)
{
    activeTab = tab;
    repaint();   // ensure the amber outline redraws immediately for the new active tab

    const bool isCut = (tab == ActiveTab::Cut);
    const bool isFx  = (tab == ActiveTab::Fx);
    const bool isSeq = (tab == ActiveTab::Seq);

    // Slice buttons visible on all tabs — Box 2 area is always present
    sliceLabel          .setVisible (true);
    sliceBeatButton     .setVisible (true);
    sliceTransientButton.setVisible (true);
    sliceRandomButton   .setVisible (true);
    sliceClearButton    .setVisible (true);

    effectsViewport.setVisible (isFx);

    // Enable / disable the sequencer engine
    audioProcessor.seqEnabled.store (isSeq);

    // Tab "active" signal: use alpha > 0 as a flag only — the LAF reads this to draw the outline.
    // The actual colour hue and fill are NOT drawn; only an outline appears in the LAF.
    const juce::Colour activeTabBg   = juce::Colour (0x30000000);   // alpha=0x30 → flag; hue irrelevant
    const juce::Colour inactiveTabBg = juce::Colour (0x00000000);   // fully transparent
    tabCutBtn.setColour (juce::TextButton::buttonColourId, isCut ? activeTabBg : inactiveTabBg);
    tabFxBtn .setColour (juce::TextButton::buttonColourId, isFx  ? activeTabBg : inactiveTabBg);
    tabSeqBtn.setColour (juce::TextButton::buttonColourId, isSeq ? activeTabBg : inactiveTabBg);

    // Delegate strip/seq visibility + window resize
    updateChannelStrips();
}

void Scrampler1AudioProcessorEditor::applyScrambleVisuals()
{
    const std::vector<int> order = audioProcessor.getScrambleOrder();
    if (order.empty()) return;

    // Build full boundary list: 0, interior slice points, totalSamples
    const std::vector<int> slicePoints  = audioProcessor.getSlicePoints();
    const int              totalSamples = audioProcessor.fileLengthInSamples.load();
    if (slicePoints.empty() || totalSamples <= 0) return;

    std::vector<int> bounds;
    bounds.push_back (0);
    for (int p : slicePoints)
        if (p > 0 && p < totalSamples) bounds.push_back (p);
    bounds.push_back (totalSamples);

    channelStripArea.setDisplayOrder (order);
    waveformDisplay.rebuildThumbnailScrambled (bounds, order);
    // Button states are controlled by updateWorkflowButtons(); don't set them here.
}

void Scrampler1AudioProcessorEditor::resetScrambleVisuals()
{
    // Restore natural-order channel strips
    const int n = channelStripArea.getNumSlices();
    std::vector<int> naturalOrder ((size_t) n);
    for (int i = 0; i < n; ++i) naturalOrder[(size_t) i] = i;
    channelStripArea.setDisplayOrder (naturalOrder);

    // Rebuild the linear (non-scrambled) thumbnail
    waveformDisplay.fileLoaded();
    // Button states are controlled by updateWorkflowButtons(); don't set them here.
}

void Scrampler1AudioProcessorEditor::updateChannelStrips()
{
    const auto   slicePoints = audioProcessor.getSlicePoints();
    const double sr          = audioProcessor.fileSampleRate.load();
    const int    total       = audioProcessor.fileLengthInSamples.load();
    const bool   hasSlices   = !slicePoints.empty() && total > 0;

    if (hasSlices)
    {
        channelStripArea.setSlices (slicePoints, sr, total);

        // Immediately apply the current playback order (driven by seqSliceForStep[]).
        // This keeps channel strips in sync with scramble, seq edits, and tab switches.
        // After autoSlice / resetScrambleOrder, seqSliceForStep is natural → no-op.
        // After scramble(), seqSliceForStep reflects the scramble order.
        // After user seq edits, seqSliceForStep reflects the edited order.
        const int n = channelStripArea.getNumSlices();
        if (n > 0)
        {
            std::vector<int> curOrder ((size_t) n);
            for (int s = 0; s < n; ++s)
            {
                const int sl = audioProcessor.seqSliceForStep[s].load();
                curOrder[(size_t) s] = (sl >= 0 && sl < n) ? sl : s;
            }
            channelStripArea.setDisplayOrder (curOrder);

            // Keep the waveform in sync with the same seq order so that
            // switching tabs always shows the current playback arrangement.
            std::vector<int> bounds;
            bounds.push_back (0);
            for (int p : slicePoints)
                if (p > 0 && p < total) bounds.push_back (p);
            bounds.push_back (total);
            waveformDisplay.rebuildThumbnailScrambled (bounds, curOrder);
        }
    }
    else
    {
        channelStripArea.clearSlices();
    }

    const int  numSlices = channelStripArea.getNumSlices();
    const bool isCut     = (activeTab == ActiveTab::Cut);
    const bool isSeq     = (activeTab == ActiveTab::Seq);

    // Keep sequencer panel row-count in sync
    sequencerPanel.updateNumSlices (numSlices);

    // Channel strips: only in CUT tab
    const bool showStrips = hasSlices && numSlices > 0 && isCut;
    channelStripViewport.setVisible (showStrips);

    // SCRAMBLE hit-area: updateWorkflowButtons() is the single source of truth
    // for scrambleEnabled and resetOrderButton visibility.  We set a preliminary
    // value here so it isn't stale if updateWorkflowButtons isn't called yet.
    scrambleEnabled = (hasSlices && numSlices > 0);

    // Sequencer viewport: only in SEQ tab
    sequencerViewport.setVisible (isSeq);

    // Window always kBaseH — no dynamic expansion
    setSize (kEditorW, kBaseH);

    resized();

    // Enforce workflow-state button rules last — overrides any interim setEnabled calls.
    updateWorkflowButtons();
}

void Scrampler1AudioProcessorEditor::updateSliceButtonStyles()
{
    const juce::Colour active   = juce::Colour (0xff3e3e82);
    const juce::Colour inactive = juce::Colour (0xff2d2d4a);
    sliceBeatButton.setColour      (juce::TextButton::buttonColourId,
        activeSliceMode == SliceMode::Beat      ? active : inactive);
    sliceTransientButton.setColour (juce::TextButton::buttonColourId,
        activeSliceMode == SliceMode::Transient ? active : inactive);
    sliceRandomButton.setColour    (juce::TextButton::buttonColourId,
        activeSliceMode == SliceMode::Random    ? active : inactive);

    // When Beat is no longer the active mode, reset its label and cycle index
    // so the next Beat click always starts fresh at 1/4.
    if (activeSliceMode != SliceMode::Beat)
    {
        beatCycleIndex = 0;
        sliceBeatButton.setButtonText ("Beat");
    }
}

//==============================================================================
// updateWorkflowButtons — single source of truth for button enable / disable.
// Called after every user action that changes the workflow state.
//
//  NoFile      → all slice/clear buttons disabled
//  SliceReady  → slice buttons enabled; clear disabled
//  Sliced      → slice buttons enabled (re-slicing allowed); clear enabled;
//                scramble active; Reset Order visible
//  Scrambled   → slice buttons DISABLED (greyed); clear enabled; Reset Order visible
//==============================================================================
void Scrampler1AudioProcessorEditor::updateWorkflowButtons()
{
    const bool hasFile    = (workflowState != WorkflowState::NoFile);
    const bool scrambled  = (workflowState == WorkflowState::Scrambled);
    const bool hasSlices  = (workflowState == WorkflowState::Sliced ||
                             workflowState == WorkflowState::Scrambled);

    // Slice buttons: enabled whenever a file is loaded and we haven't scrambled.
    sliceBeatButton     .setEnabled (hasFile && !scrambled);
    sliceTransientButton.setEnabled (hasFile && !scrambled);
    sliceRandomButton   .setEnabled (hasFile && !scrambled);

    // Clear: only when there are slices to clear (Sliced or Scrambled).
    sliceClearButton.setEnabled (hasSlices);

    // Scramble hit-area: active whenever slices exist — including when already
    // scrambled. Clicking again reshuffles from the original order each time,
    // never re-scrambles an already-scrambled permutation.
    scrambleEnabled = hasSlices;

    // Reset Order: only visible (and meaningful) when scrambled.
    resetOrderButton.setVisible (scrambled);
}

void Scrampler1AudioProcessorEditor::paint (juce::Graphics& g)
{
    const int w = getWidth(), h = getHeight();
    const bool isCut = (activeTab == ActiveTab::Cut);
    const bool isFx  = (activeTab == ActiveTab::Fx);
    const bool isSeq = (activeTab == ActiveTab::Seq);

    // ── Background: always draw the background image on ALL tabs ─────────────
    // The image has all boxes, buttons, and bottom-bar chrome baked in.
    // NEVER use a procedural background — it would hide the image.
    if (bgImage.isValid())
    {
        g.drawImage (bgImage, 0, 0, w, h,
                     0, 0, bgImage.getWidth(), bgImage.getHeight());
    }
    else
    {
        // Safety fallback only — should never happen if BinaryData is built.
        g.fillAll (juce::Colour (0xff0e0d18));
    }

    // On FX / SEQ tabs the content viewport fills Box 3 with its own opaque bg.
    // Add a thin dark fill so any gap between the image box and child panel is clean.
    if (isFx || isSeq)
    {
        g.setColour (juce::Colour (0xd0060612));
        g.fillRect  (kBox3X + 1, kBox3Y + 1, kBox3W - 2, kBox3H - 2);
    }

    // ── Active-tab outline — drawn DIRECTLY in paint(), never via a Button ────
    // Tab buttons are permanently invisible (addChildComponent); JUCE never
    // paints them.  We draw the amber outline ourselves so there is zero risk
    // of any button state machine causing an opaque composite.
    {
        const juce::Rectangle<int> activeBounds =
            (activeTab == ActiveTab::Cut) ? tabCutBtn.getBounds() :
            (activeTab == ActiveTab::Fx)  ? tabFxBtn .getBounds() :
                                            tabSeqBtn.getBounds();
        g.setColour (juce::Colour (0xffffc840));
        g.drawRect  (activeBounds.toFloat().reduced (0.5f), 1.5f);
    }

    (void) isCut;   // used only indirectly via activeTab comparisons above

    // ── SCRAMBLED state indicator ─────────────────────────────────────────────
    if (audioProcessor.getIsScrambled())
    {
        g.setColour (juce::Colour (0xffb070ff).withAlpha (0.90f));
        g.setFont   (juce::FontOptions (8.5f).withStyle ("Bold"));
        g.drawText  ("SCRAMBLED", kBox1X + 8, kBottomBarY + 4, 90, 12,
                     juce::Justification::centredLeft);
    }

    // ── Drag-over highlight on Box 1 ─────────────────────────────────────────
    if (isDraggingOver)
    {
        g.setColour (juce::Colours::cyan.withAlpha (0.18f));
        g.fillRect  (kBox1X + 1, kBox1Y + 1, kBox1W - 2, kBox1H - 2);
        g.setColour (juce::Colours::cyan);
        g.drawRect  (kBox1X, kBox1Y, kBox1W, kBox1H, 2);
    }

    // ── Filename label ────────────────────────────────────────────────────────
    if (loadedFileName.isNotEmpty())
    {
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.setFont   (juce::FontOptions (10.0f));
        g.drawText  (loadedFileName, kBox1X + 4, kBox1Y + 3, kBox1W - 8, 13,
                     juce::Justification::centredLeft, true);
    }

    // ── Glitch overlay — zalgo scattered-text + RGB-split effect ─────────────
    if (glitchAlpha > 0.001f)
    {
        const float a = glitchAlpha;

        // Pool of "corrupted" chars for zalgo fragments
        static const char kGlitchChars[] =
            "!@#$%^&*[]{}|<>~`_=+/\\?;:'\",.0123456789"
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
            "\xc3\xa6\xc3\xb8\xc3\xa5\xc3\x9f";   // a few multi-byte chars for extra chaos
        const int numGlitchChars = (int)(sizeof(kGlitchChars) - 1);

        // Scattered 2-char fragments across Box 1 and Box 3 with zalgo RGB-split
        g.setFont (juce::FontOptions (10.0f).withStyle ("Bold"));
        const int numFrags = 18 + (glitchFrames % 7) * 2;
        for (int i = 0; i < numFrags; ++i)
        {
            // Choose which box to scatter into (bias toward Box 1)
            const bool inBox3 = (glitchRng.nextInt (4) == 0);
            const int bx = inBox3 ? kBox3X : kBox1X;
            const int by = inBox3 ? kBox3Y : kBox1Y;
            const int bw = inBox3 ? kBox3W : kBox1W;
            const int bh = inBox3 ? kBox3H : kBox1H;

            const int cx = bx + glitchRng.nextInt (bw - 16);
            const int cy = by + glitchRng.nextInt (bh - 12);

            const char c1 = kGlitchChars[glitchRng.nextInt (numGlitchChars)];
            const char c2 = kGlitchChars[glitchRng.nextInt (numGlitchChars)];
            const juce::String frag = juce::String::charToString ((juce::juce_wchar)(unsigned char)c1)
                                    + juce::String::charToString ((juce::juce_wchar)(unsigned char)c2);

            // Zalgo: magenta ghost 2px up, cyan ghost 2px down, white on centre
            g.setColour (juce::Colour (0xffff00ff).withAlpha (a * 0.65f));
            g.drawText (frag, cx, cy - 2, 22, 12, juce::Justification::centredLeft, false);

            g.setColour (juce::Colour (0xff00ffff).withAlpha (a * 0.65f));
            g.drawText (frag, cx, cy + 2, 22, 12, juce::Justification::centredLeft, false);

            g.setColour (juce::Colours::white.withAlpha (a * 0.90f));
            g.drawText (frag, cx, cy,     22, 12, juce::Justification::centredLeft, false);
        }

        // ── RGB-split "SCRAMBLE" ghost text centred in Box 1 ─────────────────
        {
            g.setFont (juce::FontOptions (24.0f).withStyle ("Bold Italic"));
            const juce::String label ("SCRAMBLE");
            const int tx = kBox1X + (kBox1W - 110) / 2;
            const int ty = kBox1Y + (kBox1H - 24) / 2;

            g.setColour (juce::Colour (0xffff0000).withAlpha (a * 0.55f));
            g.drawText (label, tx - 4, ty, 120, 24, juce::Justification::centredLeft, false);

            g.setColour (juce::Colour (0xff0000ff).withAlpha (a * 0.55f));
            g.drawText (label, tx + 4, ty, 120, 24, juce::Justification::centredLeft, false);

            g.setColour (juce::Colours::white.withAlpha (a * 0.75f));
            g.drawText (label, tx, ty,     120, 24, juce::Justification::centredLeft, false);
        }

        // ── Light scanline flicker ────────────────────────────────────────────
        g.setColour (juce::Colour (0xff000000).withAlpha (a * 0.14f));
        for (int y = 0; y < h; y += 2)
            g.drawHorizontalLine (y, 0.0f, (float) w);

        // ── White vignette pulse ──────────────────────────────────────────────
        g.setColour (juce::Colours::white.withAlpha (a * 0.06f));
        g.fillAll();
    }
}

void Scrampler1AudioProcessorEditor::resized()
{
    // ── Box 1: Waveform (pixel-perfect to image box) ──────────────────────────
    waveformDisplay.setBounds (kBox1X, kBox1Y, kBox1W, kBox1H);

    // ── Box 2: Slice buttons stacked vertically (pixel-perfect to image box) ──
    // 4 buttons fill the box with small margins (2px h-pad, auto-centered v)
    const int btnW    = kBox2W - 4;              // 131 px — 2 px each side
    const int btnH    = 30;
    const int btnGap  = 5;
    const int totalBH = 4 * btnH + 3 * btnGap;  // 135 px
    const int btnX    = kBox2X + 2;
    const int btnY0   = kBox2Y + (kBox2H - totalBH) / 2;  // vertically centred

    sliceLabel          .setBounds (kBox2X, kBox2Y, kBox2W, 14);
    sliceBeatButton     .setBounds (btnX, btnY0,                      btnW, btnH);
    sliceTransientButton.setBounds (btnX, btnY0 +   (btnH + btnGap),  btnW, btnH);
    sliceRandomButton   .setBounds (btnX, btnY0 + 2*(btnH + btnGap),  btnW, btnH);
    sliceClearButton    .setBounds (btnX, btnY0 + 3*(btnH + btnGap),  btnW, btnH);

    // ── Box 3: Content viewports (pixel-perfect to image box) ─────────────────
    channelStripViewport.setBounds (kBox3X, kBox3Y, kBox3W, kBox3H);
    if (channelStripArea.getWidth() != kBox3W)
        channelStripArea.setSize (kBox3W, channelStripArea.getHeight());

    effectsViewport.setBounds (kBox3X, kBox3Y, kBox3W, kBox3H);
    effectsPanel.setSize (kBox3W, kContentH);      // 264 px panel scrolls in 175 px viewport

    sequencerViewport.setBounds (kBox3X, kBox3Y, kBox3W, kBox3H);
    {
        const int panelH = SequencerPanel::kHeaderH +
                           channelStripArea.getNumSlices() * SequencerPanel::kRowH;
        sequencerPanel.setSize (kBox3W, juce::jmax (kBox3H, panelH));
    }

    // ── Bottom bar: pixel-measured from image ─────────────────────────────────
    // Tab buttons: CUT(413,395,52,43)  FX(478,395,52,43)  SEQ(542,395,52,43)
    tabCutBtn.setBounds (413, 395, 52, 43);
    tabFxBtn .setBounds (478, 395, 52, 43);
    tabSeqBtn.setBounds (542, 395, 52, 43);

    // SCRAMBLE: x=36, y=398, w=254, h=38  (image-measured)
    scrambleButton  .setBounds (36,  398, 254, 38);

    // Reset Order: sits in the gap between SCRAMBLE and tabs (305 gives a few px breathing room)
    resetOrderButton.setBounds (305, 403,  80, 28);
}

//==============================================================================
bool Scrampler1AudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& path : files)
        if (path.endsWithIgnoreCase (".wav")  ||
            path.endsWithIgnoreCase (".aif")  ||
            path.endsWithIgnoreCase (".aiff") ||
            path.endsWithIgnoreCase (".mp3"))
            return true;
    return false;
}

void Scrampler1AudioProcessorEditor::filesDropped (const juce::StringArray& files,
                                                    int /*x*/, int /*y*/)
{
    isDraggingOver = false;
    const juce::File file (files[0]);

    if (!audioProcessor.loadFile (file))
    {
        loadedFileName = "Too long! Trim to under 15s first.";
        repaint();
        return;
    }

    loadedFileName = file.getFileName();
    waveformDisplay.fileLoaded();

    if (activeSliceMode != SliceMode::None)
    {
        const int beatSub = (activeSliceMode == SliceMode::Beat) ? beatCycleIndex : 0;
        audioProcessor.autoSlice (activeSliceMode, beatSub);
        waveformDisplay.setSlicePoints (audioProcessor.getSlicePoints());
        workflowState = WorkflowState::Sliced;
    }
    else
    {
        audioProcessor.clearSlices();
        waveformDisplay.setSlicePoints ({});
        workflowState = WorkflowState::SliceReady;
    }

    updateChannelStrips();
    updateWorkflowButtons();

    audioProcessor.playRangeEnd.store (-1);
    audioProcessor.isLooping.store (true);
    audioProcessor.isPlaying.store (true);

    repaint();
}

void Scrampler1AudioProcessorEditor::fileDragEnter (const juce::StringArray&, int, int)
{
    isDraggingOver = true;
    repaint();
}

void Scrampler1AudioProcessorEditor::fileDragExit (const juce::StringArray&)
{
    isDraggingOver = false;
    repaint();
}
