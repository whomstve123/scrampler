/*
  ==============================================================================
    PluginProcessor.h
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <vector>
#include <utility>
#include <array>

//==============================================================================
enum class SliceMode { None, Beat, Transient, Random };

//==============================================================================
class Scrampler1AudioProcessor  : public juce::AudioProcessor
{
public:
    Scrampler1AudioProcessor();
    ~Scrampler1AudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // File loading
    // Files longer than MAX_FILE_SECONDS are rejected — trim externally first.
    static constexpr double MAX_FILE_SECONDS = 15.0;

    bool loadFile (const juce::File& file);

    //==========================================================================
    // Playback controls
    std::atomic<float> level       { 1.0f  };   // kept at 1.0 — per-slice level is used instead
    std::atomic<bool>  isPlaying   { false };
    std::atomic<bool>  isLooping   { true  };
    std::atomic<int>   playRangeEnd { -1   };

    //==========================================================================
    // Display / waveform
    std::atomic<int>    playheadPosition    { 0       };
    std::atomic<double> fileSampleRate      { 44100.0 };
    std::atomic<int>    fileLengthInSamples { 0       };

    void buildWaveformThumbnail (std::vector<std::pair<float, float>>& outData,
                                 int numPoints);

    // Rebuild thumbnail with slices remapped to scrambled playback order.
    // naturalBoundaries must include 0 and totalSamples as endpoints.
    void buildWaveformThumbnailScrambled (std::vector<std::pair<float, float>>& outData,
                                          int numPoints,
                                          const std::vector<int>& naturalBoundaries,
                                          const std::vector<int>& scrambleOrder);

    //==========================================================================
    // Slicing
    // beatSubdivision: 0=1/4 (quarter), 1=1/8 (eighth), 2=1/3 (triplet-third).
    void             autoSlice    (SliceMode mode, int beatSubdivision = 0);
    void             clearSlices  ();
    std::vector<int> getSlicePoints () const;
    void             playSlice (int startSample, int endSample);

    //==========================================================================
    // Per-slice parameters  (index 0..numSlices-1)
    static constexpr int MAX_SLICES = 64;

    std::atomic<float> sendLevel [MAX_SLICES][4];   // A/B/C/D sends  (init 0.0)
    std::atomic<float> sliceLevel[MAX_SLICES];       // output level   (init 1.0)
    std::atomic<float> slicePitch[MAX_SLICES];       // semitones -12..+12 (init 0.0)
    std::atomic<bool>  sliceReverse[MAX_SLICES];     // reverse flag   (init false)
    std::atomic<float> sliceStretch[MAX_SLICES];     // content playback rate 0.25-4.0 (init 1.0)

    //==========================================================================
    // Scramble
    void scramble();            // randomise slice playback order
    void resetScrambleOrder();  // restore chronological order
    bool getIsScrambled() const;
    std::vector<int> getScrambleOrder() const;  // returns copy; empty if not scrambled

    //==========================================================================
    // Step Sequencer  (drum-machine grid: one row per slice, up to MAX_SLICES steps)
    static constexpr int N_STEPS = MAX_SLICES;   // max steps == max slices (64)

    std::atomic<bool>  seqEnabled     { false };   // drives processBlock
    std::atomic<int>   seqCurrentStep { -1    };   // updated once per render block (for UI)
    std::atomic<int>   seqNumSteps    { 0     };   // active step count (= current numSlices)
    std::atomic<int>   seqSliceForStep[N_STEPS];   // -1 = silent, else slice index (0-based)

    // Populate seqSliceForStep from current order (chronological or scrambled).
    // Called automatically from autoSlice(), scramble(), and resetScrambleOrder().
    void initSeqFromSlices();

    //==========================================================================
    // Return-effect parameters

    // A — Reverb
    std::atomic<float> reverbRoomSize { 0.7f };
    std::atomic<float> reverbDamping  { 0.5f };
    std::atomic<float> reverbMix      { 0.3f };
    std::atomic<float> reverbShimmer  { 0.0f };   // spectral shimmer (weird)

    // B — Delay (tape echo)
    std::atomic<float> delayTimeMs   { 375.0f };
    std::atomic<float> delayFeedback { 0.4f   };
    std::atomic<float> delayMix      { 0.3f   };
    std::atomic<float> delayWow      { 0.0f   };  // tape wow/flutter (replaces scatter)

    // C — Chorus (Juno-style)
    std::atomic<float> chorusRate  { 1.0f };
    std::atomic<float> chorusDepth { 0.5f };
    std::atomic<float> chorusMix   { 0.3f };
    std::atomic<float> chorusFlange { 0.0f };  // flanger crossfade (weird)

    // D — Distortion (fuzzy overdrive)
    std::atomic<float> distDrive { 3.0f  };
    std::atomic<float> distTone  { 0.7f  };
    std::atomic<float> distMix   { 0.3f  };
    std::atomic<float> distBits  { 16.0f };   // bit depth / crush (weird)

private:
    //==========================================================================
    // Sample storage
    juce::AudioFormatManager formatManager;
    juce::AudioBuffer<float>  sampleBuffer;
    double                    playbackPosFrac = 0.0;   // fractional position
    juce::CriticalSection     sampleLock;

    //==========================================================================
    // Slice points + scramble order  (both guarded by sliceLock)
    std::vector<int>              slicePoints;
    mutable juce::CriticalSection sliceLock;

    std::vector<int> scrambleOrder;       // shuffled slice indices
    bool             useScrambleOrder = false;

    // Per-block snapshots (audio thread only — no lock after snapshot)
    std::vector<int> renderBoundaries;
    std::vector<int> renderScrambleOrder;
    std::vector<int> renderScrambleBoundaries;   // virtual boundaries for scramble path
    bool             renderUseScramble = false;

    std::vector<int> computeBeatSlices      (const std::vector<float>& data, double sr,
                                              int subdivIndex = 0);
    std::vector<int> computeTransientSlices (const std::vector<float>& data, double sr);
    std::vector<int> computeRandomSlices    (const std::vector<float>& data, double sr);

    //==========================================================================
    // Effect DSP state  (audio thread only)
    double renderSampleRate = 44100.0;

    // A — Reverb
    juce::Reverb             reverb;
    juce::AudioBuffer<float> reverbBuf;

    // B — Delay
    static constexpr int kMaxDelaySamples = 192001;
    std::vector<float> delayBufL, delayBufR;
    int    delayWritePos = 0;
    double wowLfoPhase   = 0.0;   // tape-wow LFO phase (0..1)

    // C — Chorus
    static constexpr int kMaxChorusSamples = 8192;
    std::vector<float> chorusBufL, chorusBufR;
    int    chorusWritePos = 0;
    double chorusLfoPhase = 0.0;

    // D — Distortion
    float distLP_L = 0.0f;
    float distLP_R = 0.0f;

    // Shimmer oscillator (A-weird)
    double shimmerOscPhase = 0.0;

    //==========================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Scrampler1AudioProcessor)
};
