/*
  ==============================================================================
    PluginProcessor.cpp
  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
Scrampler1AudioProcessor::Scrampler1AudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       )
#endif
{
    formatManager.registerBasicFormats();

    for (int i = 0; i < MAX_SLICES; ++i)
    {
        for (int e = 0; e < 4; ++e)
            sendLevel[i][e].store (0.0f);

        sliceLevel  [i].store (1.0f);
        slicePitch  [i].store (0.0f);
        sliceReverse[i].store (false);
        sliceStretch[i].store (1.0f);
    }

    for (int s = 0; s < N_STEPS; ++s)
        seqSliceForStep[s].store (-1);
    seqNumSteps.store (0);
}

Scrampler1AudioProcessor::~Scrampler1AudioProcessor() {}

//==============================================================================
const juce::String Scrampler1AudioProcessor::getName() const { return JucePlugin_Name; }

bool Scrampler1AudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool Scrampler1AudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool Scrampler1AudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double Scrampler1AudioProcessor::getTailLengthSeconds() const { return 2.0; }

int Scrampler1AudioProcessor::getNumPrograms()                              { return 1; }
int Scrampler1AudioProcessor::getCurrentProgram()                           { return 0; }
void Scrampler1AudioProcessor::setCurrentProgram (int)                      {}
const juce::String Scrampler1AudioProcessor::getProgramName (int)           { return {}; }
void Scrampler1AudioProcessor::changeProgramName (int, const juce::String&) {}

//==============================================================================
void Scrampler1AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    renderSampleRate = sampleRate;
    playbackPosFrac  = 0.0;

    reverb.reset();
    reverbBuf.setSize (2, samplesPerBlock);

    delayBufL.assign (kMaxDelaySamples, 0.0f);
    delayBufR.assign (kMaxDelaySamples, 0.0f);
    delayWritePos = 0;
    wowLfoPhase   = 0.0;

    chorusBufL.assign (kMaxChorusSamples, 0.0f);
    chorusBufR.assign (kMaxChorusSamples, 0.0f);
    chorusWritePos = 0;
    chorusLfoPhase = 0.0;

    distLP_L = 0.0f;
    distLP_R = 0.0f;

    shimmerOscPhase = 0.0;
}

void Scrampler1AudioProcessor::releaseResources() {}

#ifndef JucePlugin_PreferredChannelConfigurations
bool Scrampler1AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif
    return true;
  #endif
}
#endif

//==============================================================================
void Scrampler1AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                             juce::MidiBuffer& /*midiMessages*/)
{
    juce::ScopedNoDenormals noDenormals;

    const bool playing          = isPlaying.load();
    const int  numSamplesToFill = buffer.getNumSamples();
    const int  numOutChannels   = getTotalNumOutputChannels();

    // ── Snapshot slice boundaries + scramble order under brief sliceLock ──────
    {
        juce::ScopedLock lk (sliceLock);
        const int total = fileLengthInSamples.load();
        renderBoundaries.clear();
        if (!slicePoints.empty() && total > 0)
        {
            renderBoundaries.push_back (0);
            for (int p : slicePoints)
                if (p > 0 && p < total)
                    renderBoundaries.push_back (p);
            renderBoundaries.push_back (total);
        }
        renderUseScramble   = useScrambleOrder;
        renderScrambleOrder = scrambleOrder;   // copy while locked

        // Build scramble-specific virtual boundaries.
        // Each virtual slot i gets length = real slice length of scrambleOrder[i].
        // This guarantees a 1:1 read mapping with no rate adjustment: the virtual
        // offset within slot i maps directly into the real content, so there are
        // no silence pockets (from a short real slice in a long virtual slot) and
        // no pitch/speed artifacts (from a non-unity content rate).
        renderScrambleBoundaries.clear();
        if (renderUseScramble && !renderScrambleOrder.empty() && renderBoundaries.size() >= 2)
        {
            renderScrambleBoundaries.push_back (0);
            for (int ri : renderScrambleOrder)
            {
                const int len = (ri >= 0 && ri + 1 < (int) renderBoundaries.size())
                                ? (renderBoundaries[ri + 1] - renderBoundaries[ri])
                                : 0;
                renderScrambleBoundaries.push_back (renderScrambleBoundaries.back() + len);
            }
        }
    }

    // ── Snapshot sequencer ────────────────────────────────────────────────────
    const bool seqOn     = seqEnabled.load();
    const int  seqNSteps = seqOn ? juce::jmax (0, seqNumSteps.load()) : 0;
    int renderSeqSlices[N_STEPS];
    for (int s = 0; s < N_STEPS; ++s)
        renderSeqSlices[s] = (seqOn && s < seqNSteps) ? seqSliceForStep[s].load() : -1;

    // ── Main audio lock ───────────────────────────────────────────────────────
    juce::ScopedLock lock (sampleLock);

    if (!playing || sampleBuffer.getNumSamples() == 0)
    {
        buffer.clear();
        return;
    }

    const int    sampleBufLen   = sampleBuffer.getNumSamples();
    const int    rangeEnd       = playRangeEnd.load();
    const bool   isLoopMode     = isLooping.load() && (rangeEnd < 0);
    const double effectiveEndD  = (rangeEnd >= 0) ? (double) rangeEnd : (double) sampleBufLen;

    // ── Effect param snapshot ─────────────────────────────────────────────────
    {
        juce::Reverb::Parameters rp;
        rp.roomSize   = juce::jlimit (0.0f, 1.0f, reverbRoomSize.load());
        rp.damping    = juce::jlimit (0.0f, 1.0f, reverbDamping.load());
        rp.wetLevel   = 1.0f;
        rp.dryLevel   = 0.0f;
        rp.width      = 1.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);
    }

    reverbBuf.setSize (2, numSamplesToFill, false, true, true);

    const float rMix        = juce::jlimit (0.0f, 1.0f,  reverbMix.load());
    const float shimmerAmt  = juce::jlimit (0.0f, 1.0f,  reverbShimmer.load());

    const float delTimeSec  = juce::jlimit (0.01f, 2.0f,  delayTimeMs.load() / 1000.0f);
    const float delFB       = juce::jlimit (0.0f,  0.95f, delayFeedback.load());
    const float delMix      = juce::jlimit (0.0f,  1.0f,  delayMix.load());
    const float wowAmt      = juce::jlimit (0.0f,  1.0f,  delayWow.load());

    const float chRate      = juce::jlimit (0.1f, 8.0f, chorusRate.load());
    const float chDepth     = juce::jlimit (0.0f, 1.0f, chorusDepth.load());
    const float chMix       = juce::jlimit (0.0f, 1.0f, chorusMix.load());
    const float flangeAmt   = juce::jlimit (0.0f, 1.0f, chorusFlange.load());

    const float dDrive      = juce::jlimit (1.0f, 20.0f, distDrive.load());
    const float dTone       = juce::jlimit (0.01f, 1.0f, distTone.load());
    const float dMix        = juce::jlimit (0.0f,  1.0f, distMix.load());
    const float bitsVal     = juce::jlimit (1.0f, 16.0f, distBits.load());

    const int baseDelaySamp = juce::jlimit (1, (int) delayBufL.size() - 1,
                                             (int) (delTimeSec * renderSampleRate));

    const double chMaxDS = 0.025 * renderSampleRate;
    const double flMaxDS = 0.005 * renderSampleRate;
    const double effMaxD = chMaxDS + flangeAmt * (flMaxDS - chMaxDS);
    const float  flFB    = flangeAmt * 0.65f;
    const double lfoInc  = (double) chRate / renderSampleRate;

    const float distCutoff    = dTone * 0.90f + 0.05f;
    const float normFactor    = 1.0f / std::tanh (dDrive);
    const float crushSteps    = std::pow (2.0f, bitsVal - 1.0f);
    const float crushInvSteps = 1.0f / crushSteps;
    const bool  doCrush       = (bitsVal < 15.5f);

    const double wowLfoInc = 0.5 / renderSampleRate;  // 0.5 Hz wow oscillator

    // ── Source pointers ───────────────────────────────────────────────────────
    const int    srcCh  = sampleBuffer.getNumChannels();
    const float* srcL   = sampleBuffer.getReadPointer (0);
    const float* srcR   = (srcCh >= 2) ? sampleBuffer.getReadPointer (1) : srcL;

    float* outL = buffer.getWritePointer (0);
    float* outR = (numOutChannels >= 2) ? buffer.getWritePointer (1) : buffer.getWritePointer (0);
    float* revL = reverbBuf.getWritePointer (0);
    float* revR = reverbBuf.getWritePointer (1);

    // ── Slice boundary helpers ────────────────────────────────────────────────
    const int numRB     = (int) renderBoundaries.size();
    const int numSlices = (numRB >= 2) ? (numRB - 1) : 0;
    const int numSRB    = (int) renderScrambleBoundaries.size();

    // Search original boundaries (used by sequencer path and unscrambled normal path).
    auto findVirtualSlice = [&] (int virtPosInt) -> int
    {
        for (int si = 0; si + 1 < numRB; ++si)
            if (virtPosInt >= renderBoundaries[si] && virtPosInt < renderBoundaries[si + 1])
                return si;
        return -1;
    };

    // Search scramble virtual boundaries (used by scramble path only).
    // The scramble boundaries are built so slot i has exactly the length of the
    // real content (scrambleOrder[i]), making the virtual→real mapping 1:1.
    auto findScrambledSlice = [&] (int virtPosInt) -> int
    {
        for (int si = 0; si + 1 < numSRB; ++si)
            if (virtPosInt >= renderScrambleBoundaries[si] && virtPosInt < renderScrambleBoundaries[si + 1])
                return si;
        return -1;
    };

    // ── Update seqCurrentStep once per block ──────────────────────────────────
    // Step boundaries = actual slice boundaries (one-shot per slice, no equal division).
    if (seqOn && numSlices > 0 && sampleBufLen > 0 && seqNSteps > 0)
    {
        const int step = findVirtualSlice ((int) playbackPosFrac);
        if (step >= 0 && step < seqNSteps)
            seqCurrentStep.store (step);
    }

    // Short linear fade applied at the start/end of every virtual slice to prevent
    // clicks at slice boundaries.  3 ms is imperceptible as a volume change but
    // long enough to completely suppress discontinuity transients.
    const double kFadeSamps = 0.003 * renderSampleRate;

    // ── Per-sample loop ───────────────────────────────────────────────────────
    double frac    = playbackPosFrac;
    bool   stopped = false;

    for (int i = 0; i < numSamplesToFill; ++i)
    {
        // Wrap / stop check
        double virtD = frac;
        if (isLoopMode)
        {
            while (virtD >= (double) sampleBufLen) virtD -= (double) sampleBufLen;
        }
        else if (virtD >= effectiveEndD)
        {
            for (int j = i; j < numSamplesToFill; ++j)
            {
                outL[j] = outR[j] = 0.0f;
                revL[j] = revR[j] = 0.0f;
            }
            stopped = true;
            break;
        }

        const int   virtInt  = (int) virtD;
        const float fracPart = (float) (virtD - (double) virtInt);

        // Per-sample variables (set in whichever path runs)
        float dryL       = 0.0f, dryR = 0.0f;
        float pitchStLoc = 0.0f;
        float sA = 0.f, sB = 0.f, sC = 0.f, sD = 0.f;
        bool  silentStep = false;

        // ── Branch: sequencer path or normal/scramble path ────────────────────
        if (seqOn && numSlices > 0 && seqNSteps > 0)
        {
            // Use actual slice boundaries for step timing: each step lasts exactly
            // as long as the corresponding slice — no fixed rhythmic grid, one-shot.
            const int step = findVirtualSlice (virtInt);

            if (step < 0 || step >= seqNSteps)
            {
                silentStep = true;
            }
            else
            {
                const int sliceIdx = renderSeqSlices[step];

                if (sliceIdx < 0 || sliceIdx >= numSlices)
                {
                    silentStep = true;
                }
                else
                {
                    const int sic = juce::jmin (sliceIdx, MAX_SLICES - 1);

                    const float sliceLvlS = sliceLevel  [sic].load();
                    pitchStLoc            = slicePitch  [sic].load();
                    sA = sendLevel[sic][0].load();
                    sB = sendLevel[sic][1].load();
                    sC = sendLevel[sic][2].load();
                    sD = sendLevel[sic][3].load();
                    const bool  revS     = sliceReverse[sic].load();
                    const float stretchS = juce::jlimit (0.5f, 2.0f, sliceStretch[sic].load());

                    // Fractional offset within the virtual step, stretched by rate.
                    // stretchS > 1 → content exhausted early → silence for remainder.
                    // stretchS < 1 → content truncated at virtual step boundary.
                    const int    sliceStart  = renderBoundaries[sliceIdx];
                    const int    sliceEnd    = renderBoundaries[sliceIdx + 1];
                    const int    sliceLen    = juce::jmax (1, sliceEnd - sliceStart);
                    const double virtOffD    = virtD - (double) renderBoundaries[step];
                    const double contentD    = virtOffD * (double) stretchS;
                    const int    contentOff  = (int) contentD;
                    const float  cFracS      = (float) (contentD - (double) contentOff);

                    if (contentOff >= sliceLen)
                    {
                        dryL = dryR = 0.0f;   // stretched past content end → silence
                    }
                    else
                    {
                        int readPos;
                        if (revS) readPos = juce::jmax (0, sliceEnd - 1 - contentOff);
                        else      readPos = sliceStart + contentOff;
                        readPos = juce::jlimit (0, sampleBufLen - 1, readPos);

                        const int p1 = revS ? juce::jmax (0, readPos - 1)
                                            : juce::jmin (sampleBufLen - 1, readPos + 1);

                        dryL = (srcL[readPos] + cFracS * (srcL[p1] - srcL[readPos])) * sliceLvlS;
                        dryR = (srcR[readPos] + cFracS * (srcR[p1] - srcR[readPos])) * sliceLvlS;
                    }

                    // Anti-click: gentle fade in/out at every slice boundary.
                    const int   stepLen  = renderBoundaries[step + 1] - renderBoundaries[step];
                    const float fadeInG  = (float) juce::jmin (1.0, virtOffD / kFadeSamps);
                    const float fadeOutG = (float) juce::jmin (1.0, ((double) stepLen - virtOffD) / kFadeSamps);
                    dryL *= fadeInG * fadeOutG;
                    dryR *= fadeInG * fadeOutG;
                }
            }
        }
        else
        {
            // Normal / scramble path
            // In scramble mode, use scramble virtual boundaries so each virtual
            // slot i has exactly the length of its real content (scrambleOrder[i]).
            // This makes the offset mapping 1:1 — no rate adjustment, no silence.
            const bool useScr  = renderUseScramble && numSRB >= 2;
            const int  virtSl  = useScr ? findScrambledSlice (virtInt)
                                        : findVirtualSlice   (virtInt);
            float sliceLvl = 1.0f;

            if (virtSl >= 0 && virtSl < MAX_SLICES)
            {
                sliceLvl   = sliceLevel [virtSl].load();
                pitchStLoc = slicePitch [virtSl].load();
                sA         = sendLevel  [virtSl][0].load();
                sB         = sendLevel  [virtSl][1].load();
                sC         = sendLevel  [virtSl][2].load();
                sD         = sendLevel  [virtSl][3].load();
            }

            // Determine real slice index (accounting for scramble)
            int realIdx = (virtSl >= 0) ? virtSl : 0;
            if (virtSl >= 0 && useScr && virtSl < (int) renderScrambleOrder.size())
            {
                const int si = renderScrambleOrder[virtSl];
                if (si >= 0 && si < numSlices) realIdx = si;
            }
            const int  safeReal = juce::jlimit (0, MAX_SLICES - 1, realIdx);
            const bool revFlag  = (virtSl >= 0 && numSlices > 0) ? sliceReverse[safeReal].load() : false;
            const float stretchR = (virtSl >= 0 && numSlices > 0)
                                   ? juce::jlimit (0.5f, 2.0f, sliceStretch[safeReal].load())
                                   : 1.0f;

            if (virtSl < 0 || numSlices == 0)
            {
                // No slices: direct linear read (original behaviour)
                const int p0 = juce::jlimit (0, sampleBufLen - 1, virtInt);
                const int p1 = juce::jmin (sampleBufLen - 1, p0 + 1);
                dryL = (srcL[p0] + fracPart * (srcL[p1] - srcL[p0])) * level.load() * sliceLvl;
                dryR = (srcR[p0] + fracPart * (srcR[p1] - srcR[p0])) * level.load() * sliceLvl;
            }
            else
            {
                const int realStart = renderBoundaries[realIdx];
                const int realEnd   = renderBoundaries[realIdx + 1] - 1;
                const int realLen   = juce::jmax (1, realEnd - realStart + 1);

                // Virtual slot boundaries: scramble path uses scramble virtual
                // boundaries so that virtOffD is always within [0, realLen) at
                // stretchR=1 — no rate fudge, no silence, no pitch drift.
                const double virtSlotStart = useScr ? (double) renderScrambleBoundaries[virtSl]
                                                    : (double) renderBoundaries[virtSl];
                const int    virtSlLen     = useScr ? (renderScrambleBoundaries[virtSl + 1]
                                                       - renderScrambleBoundaries[virtSl])
                                                    : (renderBoundaries[virtSl + 1]
                                                       - renderBoundaries[virtSl]);

                const double virtOffD   = virtD - virtSlotStart;
                const double contentD   = virtOffD * (double) stretchR;
                const int    contentOff = (int) contentD;
                const float  cFrac      = (float) (contentD - (double) contentOff);

                if (contentOff >= realLen)
                {
                    dryL = dryR = 0.0f;   // user stretchR > 1 → intentional early silence
                }
                else
                {
                    int p0, p1;
                    if (revFlag)
                    {
                        p0 = juce::jlimit (0, sampleBufLen - 1, realEnd - contentOff);
                        p1 = juce::jmax (0, p0 - 1);
                    }
                    else
                    {
                        p0 = juce::jlimit (0, sampleBufLen - 1, realStart + contentOff);
                        p1 = juce::jmin (sampleBufLen - 1, p0 + 1);
                    }
                    dryL = (srcL[p0] + cFrac * (srcL[p1] - srcL[p0])) * level.load() * sliceLvl;
                    dryR = (srcR[p0] + cFrac * (srcR[p1] - srcR[p0])) * level.load() * sliceLvl;
                }

                // Anti-click: gentle fade in/out at every slice boundary.
                const float fadeInG   = (float) juce::jmin (1.0, virtOffD / kFadeSamps);
                const float fadeOutG  = (float) juce::jmin (1.0, ((double) virtSlLen - virtOffD) / kFadeSamps);
                dryL *= fadeInG * fadeOutG;
                dryR *= fadeInG * fadeOutG;
            }
        }

        // ── Silent step: output silence, keep LFOs running ────────────────────
        if (silentStep)
        {
            outL[i] = outR[i] = 0.0f;
            revL[i] = revR[i] = 0.0f;

            wowLfoPhase += wowLfoInc;
            if (wowLfoPhase >= 1.0) wowLfoPhase -= 1.0;

            chorusLfoPhase += lfoInc;
            if (chorusLfoPhase >= 1.0) chorusLfoPhase -= 1.0;

            frac += 1.0;
            continue;
        }

        outL[i] = dryL;
        outR[i] = dryR;

        // ── B: Tape delay with wow/flutter ────────────────────────────────────
        {
            const float inL = dryL * sB;
            const float inR = dryR * sB;

            double wowMod = std::sin (wowLfoPhase * juce::MathConstants<double>::twoPi);
            wowLfoPhase += wowLfoInc;
            if (wowLfoPhase >= 1.0) wowLfoPhase -= 1.0;

            float wowDepth = wowAmt * 0.20f;
            int   effDelay = juce::jlimit (1, (int) delayBufL.size() - 1,
                                           (int) (baseDelaySamp * (1.0f + wowDepth * (float) wowMod)));

            int rPos = delayWritePos - effDelay;
            if (rPos < 0) rPos += (int) delayBufL.size();

            const float dOutL = delayBufL[(size_t) rPos];
            const float dOutR = delayBufR[(size_t) rPos];

            delayBufL[(size_t) delayWritePos] = inL + dOutL * delFB;
            delayBufR[(size_t) delayWritePos] = inR + dOutR * delFB;
            if (++delayWritePos >= (int) delayBufL.size()) delayWritePos = 0;

            outL[i] += dOutL * delMix;
            outR[i] += dOutR * delMix;
        }

        // ── C: Chorus / Flanger ───────────────────────────────────────────────
        {
            const float inL = dryL * sC;
            const float inR = dryR * sC;

            double lfoVal  = std::sin (chorusLfoPhase * juce::MathConstants<double>::twoPi);
            double modSamp = chDepth * effMaxD * 0.5 * (1.0 + lfoVal);

            double readFr = (double) chorusWritePos - 1.0 - modSamp;
            const int sz  = (int) chorusBufL.size();
            int r0 = (int) std::floor (readFr);
            r0 = ((r0 % sz) + sz) % sz;
            const int   r1 = (r0 + 1) % sz;
            const float fr = (float) (readFr - std::floor (readFr));

            const float cOutL = chorusBufL[(size_t)r0] + fr * (chorusBufL[(size_t)r1] - chorusBufL[(size_t)r0]);
            const float cOutR = chorusBufR[(size_t)r0] + fr * (chorusBufR[(size_t)r1] - chorusBufR[(size_t)r0]);

            chorusBufL[(size_t) chorusWritePos] = inL + cOutL * flFB;
            chorusBufR[(size_t) chorusWritePos] = inR + cOutR * flFB;
            if (++chorusWritePos >= sz) chorusWritePos = 0;

            chorusLfoPhase += lfoInc;
            if (chorusLfoPhase >= 1.0) chorusLfoPhase -= 1.0;

            outL[i] += cOutL * chMix;
            outR[i] += cOutR * chMix;
        }

        // ── D: Bit-crush → Fuzzy overdrive ────────────────────────────────────
        if (sD > 0.001f)
        {
            float dInL = dryL * sD;
            float dInR = dryR * sD;

            if (doCrush)
            {
                dInL = std::round (dInL * crushSteps) * crushInvSteps;
                dInR = std::round (dInR * crushSteps) * crushInvSteps;
            }

            float dsL = std::tanh (dDrive * dInL) * normFactor;
            float dsR = std::tanh (dDrive * dInR) * normFactor;

            distLP_L += distCutoff * (dsL - distLP_L);
            distLP_R += distCutoff * (dsR - distLP_R);

            outL[i] += distLP_L * dMix;
            outR[i] += distLP_R * dMix;
        }

        // Reverb send accumulation
        revL[i] = dryL * sA;
        revR[i] = dryR * sA;

        // Advance fractional position by pitch ratio
        const float pitchRatio = std::pow (2.0f, pitchStLoc / 12.0f);
        frac += (double) pitchRatio;
    }

    // ── Batch reverb + shimmer ────────────────────────────────────────────────
    {
        float sendAAvg = 0.0f;
        for (int i = 0; i < numSamplesToFill; ++i)
            sendAAvg += (std::abs (revL[i]) + std::abs (revR[i]));

        if (sendAAvg > 0.0001f)
        {
            reverb.processStereo (revL, revR, numSamplesToFill);

            if (shimmerAmt > 0.001f)
            {
                const double shimFreq = 120.0 + shimmerAmt * 400.0;
                const double shimInc  = shimFreq / renderSampleRate;
                const float  blend    = shimmerAmt * 0.75f;

                for (int i = 0; i < numSamplesToFill; ++i)
                {
                    shimmerOscPhase += shimInc;
                    if (shimmerOscPhase >= 1.0) shimmerOscPhase -= 1.0;
                    const float carrier = (float) std::sin (shimmerOscPhase * juce::MathConstants<double>::twoPi);
                    revL[i] = revL[i] * (1.0f - blend) + revL[i] * carrier * blend;
                    revR[i] = revR[i] * (1.0f - blend) + revR[i] * carrier * blend;
                }
            }

            for (int i = 0; i < numSamplesToFill; ++i)
            {
                outL[i] += revL[i] * rMix;
                outR[i] += revR[i] * rMix;
            }
        }
    }

    // ── Advance / wrap / stop cursor ──────────────────────────────────────────
    if (stopped)
    {
        playbackPosFrac = 0.0;
        isPlaying.store (false);
        if (rangeEnd >= 0) playRangeEnd.store (-1);
    }
    else
    {
        if (isLoopMode)
        {
            while (frac >= (double) sampleBufLen) frac -= (double) sampleBufLen;
        }
        else if (frac >= effectiveEndD)
        {
            playbackPosFrac = 0.0;
            isPlaying.store (false);
            if (rangeEnd >= 0) playRangeEnd.store (-1);
            playheadPosition.store (0);
            return;
        }
        playbackPosFrac = frac;

        // Update current sequencer step at end of block
        if (seqOn && numSlices > 0 && sampleBufLen > 0 && seqNSteps > 0)
        {
            const int step = findVirtualSlice ((int) playbackPosFrac);
            if (step >= 0 && step < seqNSteps)
                seqCurrentStep.store (step);
        }
    }

    playheadPosition.store ((int) playbackPosFrac);
}

//==============================================================================
bool Scrampler1AudioProcessor::loadFile (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr) return false;

    const double durationSeconds = (double) reader->lengthInSamples / reader->sampleRate;
    if (durationSeconds > MAX_FILE_SECONDS) return false;   // too long — trim externally first

    juce::AudioBuffer<float> buf ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&buf, 0, (int) reader->lengthInSamples, 0, true, true);

    fileSampleRate.store (reader->sampleRate);

    {
        juce::ScopedLock lock (sampleLock);
        sampleBuffer    = std::move (buf);
        playbackPosFrac = 0.0;
    }

    fileLengthInSamples.store ((int) reader->lengthInSamples);
    playRangeEnd.store    (-1);
    playheadPosition.store (0);
    return true;
}

//==============================================================================
void Scrampler1AudioProcessor::playSlice (int startSample, int endSample)
{
    const int total = fileLengthInSamples.load();
    startSample = juce::jlimit (0, juce::jmax (0, total - 1), startSample);
    endSample   = juce::jlimit (startSample + 1, total,       endSample);

    {
        juce::ScopedLock lock (sampleLock);
        playbackPosFrac = (double) startSample;
    }

    playRangeEnd.store (endSample);
    isLooping.store (false);
    isPlaying.store (true);
    playheadPosition.store (startSample);
}

//==============================================================================
void Scrampler1AudioProcessor::buildWaveformThumbnail (
    std::vector<std::pair<float, float>>& outData, int numPoints)
{
    outData.clear();
    juce::ScopedLock lock (sampleLock);

    const int totalSamples = sampleBuffer.getNumSamples();
    if (totalSamples == 0 || numPoints <= 0) return;

    outData.reserve ((size_t) numPoints);
    const float* data = sampleBuffer.getReadPointer (0);
    const double samplesPerPoint = (double) totalSamples / (double) numPoints;

    for (int point = 0; point < numPoints; ++point)
    {
        const int startS = (int) (point       * samplesPerPoint);
        const int endS   = juce::jmin ((int) ((point + 1) * samplesPerPoint), totalSamples);

        float minVal =  1.0f, maxVal = -1.0f;
        for (int s = startS; s < endS; ++s)
        {
            if (data[s] < minVal) minVal = data[s];
            if (data[s] > maxVal) maxVal = data[s];
        }
        if (minVal > maxVal) { minVal = 0.0f; maxVal = 0.0f; }
        outData.push_back ({ minVal, maxVal });
    }
}

//==============================================================================
// Slicing API
//==============================================================================
void Scrampler1AudioProcessor::autoSlice (SliceMode mode, int beatSubdivision)
{
    std::vector<float> monoData;
    double sr = 44100.0;
    {
        juce::ScopedLock lock (sampleLock);
        const int n = sampleBuffer.getNumSamples();
        sr = fileSampleRate.load();
        if (n > 0 && sampleBuffer.getNumChannels() > 0)
        {
            const float* ptr = sampleBuffer.getReadPointer (0);
            monoData.assign (ptr, ptr + n);
        }
    }
    if (monoData.empty()) return;

    std::vector<int> newSlices;
    switch (mode)
    {
        case SliceMode::Beat:      newSlices = computeBeatSlices      (monoData, sr, beatSubdivision); break;
        case SliceMode::Transient: newSlices = computeTransientSlices (monoData, sr); break;
        case SliceMode::Random:    newSlices = computeRandomSlices    (monoData, sr); break;
        default: break;
    }

    {
        juce::ScopedLock lock (sliceLock);
        slicePoints       = std::move (newSlices);
        useScrambleOrder  = false;   // reset scramble on re-slice
        scrambleOrder.clear();
    }

    // Initialise the step grid to reflect the new chronological order
    initSeqFromSlices();
}

void Scrampler1AudioProcessor::clearSlices()
{
    {
        juce::ScopedLock lock (sliceLock);
        slicePoints.clear();
        useScrambleOrder = false;
        scrambleOrder.clear();
    }

    for (int s = 0; s < N_STEPS; ++s)
        seqSliceForStep[s].store (-1);
    seqCurrentStep.store (-1);
    seqNumSteps.store (0);
}

std::vector<int> Scrampler1AudioProcessor::getSlicePoints() const
{
    juce::ScopedLock lock (sliceLock);
    return slicePoints;
}

//==============================================================================
// Sequencer API
//==============================================================================
void Scrampler1AudioProcessor::initSeqFromSlices()
{
    juce::ScopedLock lk (sliceLock);
    const int n = (int) slicePoints.size() + 1;   // number of slices = markers + 1

    for (int s = 0; s < N_STEPS; ++s)
    {
        if (s < n)
        {
            // Carry over scramble order if active, otherwise use chronological
            if (useScrambleOrder && s < (int) scrambleOrder.size())
                seqSliceForStep[s].store (scrambleOrder[(size_t) s]);
            else
                seqSliceForStep[s].store (s);
        }
        else
        {
            seqSliceForStep[s].store (-1);
        }
    }

    seqNumSteps.store (n);
}

//==============================================================================
// Scramble API
//==============================================================================
void Scrampler1AudioProcessor::scramble()
{
    {
        juce::ScopedLock lk (sliceLock);

        const int n = (int) slicePoints.size() + 1;
        if (n < 2) return;

        scrambleOrder.resize ((size_t) n);
        for (int i = 0; i < n; ++i) scrambleOrder[i] = i;

        juce::Random rng;
        for (int i = n - 1; i > 0; --i)
        {
            const int j = rng.nextInt (i + 1);
            std::swap (scrambleOrder[(size_t) i], scrambleOrder[(size_t) j]);
        }

        useScrambleOrder = true;
    }

    // Propagate new order into the sequencer grid
    initSeqFromSlices();
}

void Scrampler1AudioProcessor::resetScrambleOrder()
{
    {
        juce::ScopedLock lk (sliceLock);
        scrambleOrder.clear();
        useScrambleOrder = false;
    }

    // Restore chronological order in the sequencer grid
    initSeqFromSlices();
}

bool Scrampler1AudioProcessor::getIsScrambled() const
{
    juce::ScopedLock lk (sliceLock);
    return useScrambleOrder;
}

std::vector<int> Scrampler1AudioProcessor::getScrambleOrder() const
{
    juce::ScopedLock lk (sliceLock);
    if (!useScrambleOrder || scrambleOrder.empty()) return {};
    return scrambleOrder;
}

//==============================================================================
// Waveform thumbnail with scramble-order remapping applied.
// For each pixel, we find which virtual step it falls in, then read audio data
// from the CONTENT slice (scrambleOrder[step]) so the waveform visually
// shows what the audio engine actually plays in each segment.
void Scrampler1AudioProcessor::buildWaveformThumbnailScrambled (
    std::vector<std::pair<float,float>>& outData, int numPoints,
    const std::vector<int>& bounds, const std::vector<int>& scramOrder)
{
    outData.clear();

    juce::ScopedLock lock (sampleLock);
    const int total = sampleBuffer.getNumSamples();
    if (total == 0 || numPoints <= 0 || (int) bounds.size() < 2) return;

    const float* src  = sampleBuffer.getReadPointer (0);
    const int    numB = (int) bounds.size();

    // Build scramble virtual boundaries — each slot i has length = real slice length
    // of scramOrder[i].  This is the same computation as processBlock uses, so the
    // waveform pixel mapping matches audio playback exactly (no clamping artifacts).
    std::vector<int> scramBounds;
    scramBounds.reserve (scramOrder.size() + 1);
    scramBounds.push_back (0);
    for (int ri : scramOrder)
    {
        const int len = (ri >= 0 && ri + 1 < numB) ? (bounds[ri + 1] - bounds[ri]) : 0;
        scramBounds.push_back (scramBounds.back() + len);
    }
    const int numSB = (int) scramBounds.size();

    const double spp = (double) total / (double) numPoints;   // samples per pixel

    // Linear search in scramble virtual boundaries for the slot containing sample s.
    auto findStep = [&] (int s) -> int
    {
        for (int si = 0; si + 1 < numSB; ++si)
            if (s >= scramBounds[si] && s < scramBounds[si + 1])
                return si;
        return -1;
    };

    outData.reserve ((size_t) numPoints);

    for (int px = 0; px < numPoints; ++px)
    {
        const int s0 = (int) (px * spp);
        const int s1 = juce::jmin ((int) ((px + 1) * spp), total);
        float lo = 1.0f, hi = -1.0f;

        for (int s = s0; s < s1; ++s)
        {
            int  readS      = s;
            bool silentSamp = false;
            const int step  = findStep (s);

            if (step >= 0 && step < (int) scramOrder.size())
            {
                const int ci = scramOrder[step];
                if (ci < 0)
                {
                    silentSamp = true;   // -1 = sequencer silent step
                }
                else if (ci + 1 < numB)
                {
                    // 1:1 mapping: offset within scramble virtual slot → real content.
                    // scramBounds ensures off is always within [0, realLen), matching
                    // the audio engine's read mapping exactly.
                    const int off  = s - scramBounds[step];
                    const int rLen = juce::jmax (1, bounds[ci + 1] - bounds[ci]);
                    readS = bounds[ci] + juce::jmin (off, rLen - 1);
                }
            }

            if (!silentSamp)
            {
                readS = juce::jlimit (0, total - 1, readS);
                const float v = src[readS];
                lo = juce::jmin (lo, v);
                hi = juce::jmax (hi, v);
            }
        }

        if (lo > hi) lo = hi = 0.0f;
        outData.push_back ({ lo, hi });
    }
}

//==============================================================================
// Beat slice algorithm
//==============================================================================
std::vector<int> Scrampler1AudioProcessor::computeBeatSlices (
    const std::vector<float>& data, double sr, int subdivIndex)
{
    const int totalSamples = (int) data.size();
    if (totalSamples < (int) (sr * 0.3)) return {};

    // ── Onset detection function (half-wave rectified energy derivative) ──────
    const int hopSize = juce::jmax (1, (int) (sr * 0.010));   // 10 ms hop
    const int winSize = hopSize * 2;

    std::vector<float> energy;
    energy.reserve ((size_t) (totalSamples / hopSize + 1));
    for (int i = 0; i + winSize <= totalSamples; i += hopSize)
    {
        float sum = 0.0f;
        for (int j = 0; j < winSize; ++j)
            sum += data[(size_t)(i + j)] * data[(size_t)(i + j)];
        energy.push_back (std::sqrt (sum / (float) winSize));
    }

    const int numFrames = (int) energy.size();
    if (numFrames < 4) return {};

    std::vector<float> odf (numFrames, 0.0f);
    for (int i = 1; i < numFrames; ++i)
        odf[i] = juce::jmax (0.0f, energy[i] - energy[i - 1]);

    // ── Beat-count detection via direct evaluation of musical candidates ───────
    // A free-form lag search across BPM 60-180 frequently mis-detects 3 beats
    // instead of 4 (or 6 instead of 8) on short clips, because with only a
    // handful of beat cycles the autocorrelation has high variance and can latch
    // onto a harmonic or sub-harmonic of the true period.
    //
    // Instead: test a discrete set of musically valid beat counts and pick the
    // one whose implied quarter-note period gives the strongest *normalised*
    // autocorrelation in the ODF.  Normalising by the number of valid pairs
    // removes the unnormalised-sum bias toward shorter lags.
    static const int kCounts[]  = { 2, 3, 4, 6, 8, 12, 16 };
    static const int kNumCounts = 7;

    int   bestN     = 4;          // sensible default
    float bestScore = -1.0f;

    for (int ci = 0; ci < kNumCounts; ++ci)
    {
        const int N = kCounts[ci];

        // Period in frames for N equal divisions of the whole clip
        const int lag = juce::jmax (1, (int) std::round (
                            (double) totalSamples / ((double) N * (double) hopSize)));
        if (lag >= numFrames) continue;

        // Normalised autocorrelation at this lag (average per valid pair)
        float corr  = 0.0f;
        int   pairs = 0;
        for (int i = 0; i + lag < numFrames; ++i)
        {
            corr += odf[i] * odf[i + lag];
            ++pairs;
        }
        const float score = (pairs > 0) ? (corr / (float) pairs) : 0.0f;
        if (score > bestScore) { bestScore = score; bestN = N; }
    }

    // ── Subdivision ───────────────────────────────────────────────────────────
    //   subdivIndex 0 → 1/4  (one slice per beat,   total = bestN)
    //   subdivIndex 1 → 1/8  (two slices per beat,  total = bestN * 2)
    //   subdivIndex 2 → 1/3  (three slices per beat, total = bestN * 3)
    const int multiplier     = (subdivIndex == 1) ? 2
                             : (subdivIndex == 2) ? 3
                             : 1;
    const int totalDivisions = bestN * multiplier;
    const int slicePeriod    = juce::jmax (1, totalSamples / totalDivisions);

    std::vector<int> markers;
    // Start from slicePeriod (not 0) — boundary 0 is always implicit;
    // including it would inflate slicePoints.size() and create a phantom slice
    // in the scramble order, causing moments of silence during scrambled playback.
    for (int pos = slicePeriod; pos < totalSamples; pos += slicePeriod)
        markers.push_back (pos);
    return markers;
}

//==============================================================================
// Transient slice algorithm
//==============================================================================
std::vector<int> Scrampler1AudioProcessor::computeTransientSlices (
    const std::vector<float>& data, double sr)
{
    const int totalSamples = (int) data.size();
    if (totalSamples == 0) return {};

    const int winSize = 512, hopSize = 256;
    std::vector<float> energy;
    energy.reserve ((size_t)(totalSamples / hopSize + 1));
    for (int i = 0; i + winSize <= totalSamples; i += hopSize)
    {
        float sum = 0.0f;
        for (int j = 0; j < winSize; ++j)
            sum += data[(size_t)(i + j)] * data[(size_t)(i + j)];
        energy.push_back (std::sqrt (sum / (float) winSize));
    }

    const int numFrames = (int) energy.size();
    if (numFrames < 3) return {};

    std::vector<float> odf (numFrames, 0.0f);
    for (int i = 1; i < numFrames; ++i)
        odf[i] = juce::jmax (0.0f, energy[i] - energy[i - 1]);

    const int   halfCtx      = 25;
    const int   minGapFrames = juce::jmax (1, (int)(sr * 0.10 / hopSize));  // 100 ms min gap
    const float noiseFloor   = 0.003f;   // raised: ignore low-energy regions

    std::vector<int> markers;
    int lastMarkerFrame = -minGapFrames;

    for (int i = 1; i < numFrames - 1; ++i)
    {
        const int lo = juce::jmax (0, i - halfCtx);
        const int hi = juce::jmin (numFrames, i + halfCtx);
        const int cnt = hi - lo;

        float mean = 0.0f;
        for (int k = lo; k < hi; ++k) mean += odf[k];
        mean /= (float) cnt;

        float var = 0.0f;
        for (int k = lo; k < hi; ++k) { float d = odf[k] - mean; var += d * d; }
        var /= (float) cnt;

        // Multiplier raised to 3.5 — only the sharpest transients register.
        const float threshold = juce::jmax (noiseFloor, mean + 3.5f * std::sqrt (var));

        if (odf[i] > threshold && odf[i] > odf[i-1] && odf[i] > odf[i+1] &&
            (i - lastMarkerFrame) >= minGapFrames)
        {
            // Never push 0 — boundary 0 is always implicit; including it inflates
            // slicePoints.size() and creates a phantom scramble slot → silence.
            const int markerSamp = juce::jmax (0, (i - 1) * hopSize);
            if (markerSamp > 0)
                markers.push_back (markerSamp);
            lastMarkerFrame = i;
        }
    }
    return markers;
}

//==============================================================================
// Random slice algorithm
//==============================================================================
std::vector<int> Scrampler1AudioProcessor::computeRandomSlices (
    const std::vector<float>& data, double sr)
{
    const int totalSamples = (int) data.size();
    if (totalSamples == 0 || sr <= 0.0) return {};

    juce::Random rng;
    // Target: ~6 slices per 2 s of audio, with genuinely varied cut points.
    // Interval range 200-600 ms -> average 400 ms -> ~5 cuts / 2 s -> ~6 slices.
    // Wide range ensures slices feel random, not evenly spaced.
    const int minStep = juce::jmax (1,          (int)(sr * 0.20));   // 200 ms floor
    const int maxStep = juce::jmax (minStep + 1, (int)(sr * 0.60));   // 600 ms ceiling
    const int range   = maxStep - minStep;

    std::vector<int> markers;
    int pos = 0;
    while (pos < totalSamples)
    {
        pos += minStep + rng.nextInt (range);   // random step in [200 ms, 600 ms)
        if (pos > 0 && pos < totalSamples)
            markers.push_back (pos);
    }
    return markers;
}

//==============================================================================
bool Scrampler1AudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* Scrampler1AudioProcessor::createEditor()
{
    return new Scrampler1AudioProcessorEditor (*this);
}

void Scrampler1AudioProcessor::getStateInformation (juce::MemoryBlock&) {}
void Scrampler1AudioProcessor::setStateInformation (const void*, int) {}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Scrampler1AudioProcessor();
}
