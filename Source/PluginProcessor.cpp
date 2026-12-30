#include "PluginProcessor.h"
#include "PluginEditor.h"

LoboEQ4AudioProcessor::LoboEQ4AudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)
                     .withInput("Sidechain", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, &undoManager, "Parameters", createParameterLayout())
{
    pGlobalBypass = apvts.getRawParameterValue("global_bypass");
    pAutoGain     = apvts.getRawParameterValue("auto_gain");
    pOutGain      = apvts.getRawParameterValue("output_gain");
    pPhaseMode    = apvts.getRawParameterValue("phase_mode");
    for (int i = 0; i < numBands; ++i)
    {
        auto p = "band" + juce::String(i) + "_";
        bp[size_t(i)].created   = apvts.getRawParameterValue(p + "created");
        bp[size_t(i)].bypassed  = apvts.getRawParameterValue(p + "bypassed");
        bp[size_t(i)].sc        = apvts.getRawParameterValue(p + "sc");
        bp[size_t(i)].freq      = apvts.getRawParameterValue(p + "freq");
        bp[size_t(i)].gain      = apvts.getRawParameterValue(p + "gain");
        bp[size_t(i)].q         = apvts.getRawParameterValue(p + "q");
        bp[size_t(i)].dyn       = apvts.getRawParameterValue(p + "dyn");
        bp[size_t(i)].atk       = apvts.getRawParameterValue(p + "atk");
        bp[size_t(i)].rel       = apvts.getRawParameterValue(p + "rel");
        bp[size_t(i)].density   = apvts.getRawParameterValue(p + "density");
        bp[size_t(i)].type      = apvts.getRawParameterValue(p + "type");
        bp[size_t(i)].slope     = apvts.getRawParameterValue(p + "slope");
        bp[size_t(i)].placement = apvts.getRawParameterValue(p + "placement");
    }
}

int LoboEQ4AudioProcessor::slopeIndexToStages(int idx)
{
    static constexpr int stages[7] = { 1, 1, 2, 3, 4, 6, 8 };
    return stages[juce::jlimit(0, 6, idx)];
}

juce::AudioProcessorValueTreeState::ParameterLayout LoboEQ4AudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "output_gain", "Output Gain",
        juce::NormalisableRange<float>(-96.0f, 24.0f, 0.1f, 2.5f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        "global_bypass", "Global Bypass", false));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        "auto_gain", "Auto Gain", false));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "phase_mode", "Phase Mode",
        juce::StringArray{ "Zero Latency", "Natural Phase", "Linear Phase" }, 0));

    for (int i = 0; i < numBands; ++i)
    {
        auto p = "band" + juce::String(i) + "_";
        layout.add(std::make_unique<juce::AudioParameterBool>(p + "created",  "B" + juce::String(i + 1) + " Created", false));
        layout.add(std::make_unique<juce::AudioParameterBool>(p + "bypassed", "B" + juce::String(i + 1) + " Bypass", false));
        layout.add(std::make_unique<juce::AudioParameterBool>(p + "sc",       "B" + juce::String(i + 1) + " SC", false));

        layout.add(std::make_unique<juce::AudioParameterFloat>(
            p + "freq", "B" + juce::String(i + 1) + " Freq",
            juce::NormalisableRange<float>(10.0f, 20000.0f, 0.1f, 0.25f), 1000.0f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            p + "gain", "B" + juce::String(i + 1) + " Gain",
            juce::NormalisableRange<float>(-30.0f, 30.0f, 0.05f), 0.0f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            p + "q", "B" + juce::String(i + 1) + " Q",
            juce::NormalisableRange<float>(0.1f, 18.0f, 0.01f, 0.4f), 0.75f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            p + "dyn", "B" + juce::String(i + 1) + " Dyn",
            juce::NormalisableRange<float>(-30.0f, 30.0f, 0.05f), 0.0f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            p + "atk", "B" + juce::String(i + 1) + " Atk",
            juce::NormalisableRange<float>(0.0f, 200.0f, 0.05f, 0.4f), 5.0f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            p + "rel", "B" + juce::String(i + 1) + " Rel",
            juce::NormalisableRange<float>(5.0f, 1000.0f, 1.0f, 0.4f), 80.0f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            p + "density", "B" + juce::String(i + 1) + " Density",
            juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 0.0f));

        layout.add(std::make_unique<juce::AudioParameterChoice>(
            p + "type", "B" + juce::String(i + 1) + " Type",
            juce::StringArray{ "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass", "Tilt Shelf", "All Pass" }, 0));
        layout.add(std::make_unique<juce::AudioParameterChoice>(
            p + "slope", "B" + juce::String(i + 1) + " Slope",
            juce::StringArray{ "6 dB/oct", "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct", "72 dB/oct", "96 dB/oct" }, 1));
        layout.add(std::make_unique<juce::AudioParameterChoice>(
            p + "placement", "B" + juce::String(i + 1) + " Placement",
            juce::StringArray{ "Stereo", "Mid", "Side", "Left", "Right" }, 0));
    }

    return layout;
}

bool LoboEQ4AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainOutputChannelSet() == layouts.getMainInputChannelSet();
}

void LoboEQ4AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    activeFilterSampleRate = currentSampleRate;

    juce::dsp::ProcessSpec spec { currentSampleRate * 2.0, juce::uint32(juce::jmax(64, samplesPerBlock) * 2), 2 };
    for (int i = 0; i < numBands; ++i)
    {
        for (int s = 0; s < int(filters[i].size()); ++s)
            filters[i][size_t(s)].prepare(spec);
        detectorFilters[i].prepare({ currentSampleRate, juce::uint32(juce::jmax(64, samplesPerBlock)), 1 });
        envState[i] = 0.0f;
        currentDynOffsetDb[i].store(0.0f);
    }

    oversampler.initProcessing(size_t(juce::jmax(64, samplesPerBlock)));
    oversampler.reset();
    detectorBuffer.setSize(1, juce::jmax(64, samplesPerBlock));
    outGainSmoothed.reset(currentSampleRate, 0.02);
    autoGainEnv = 1.0f;
    linBufPos = 0;
    for (int c = 0; c < 2; ++c)
    {
        linInBuf[size_t(c)].fill(0.0f);
        linOutBuf[size_t(c)].fill(0.0f);
        linOverlap[size_t(c)].fill(0.0f);
        specInRing[size_t(c)].fill(0.0f);
        specOutAccum[size_t(c)].fill(0.0f);
    }
    specWritePos = 0;
    specHopCounter = 0;
    for (int n = 0; n < specFftSize; ++n)
        specHann[size_t(n)] = 0.5f * (1.0f - std::cos(2.0f * juce::MathConstants<float>::pi * float(n) / float(specFftSize)));
    for (int b = 0; b < numBands; ++b)
        specEnv[size_t(b)].fill(0.0f);
    linKernelDirty = true;
    updateLinearPhaseKernels(true);
}

void LoboEQ4AudioProcessor::updateLinearPhaseKernels(bool force)
{
    bool changed = force || linKernelDirty;
    bool newHasMS = false;
    for (int b = 0; b < numBands; ++b)
    {
        const auto& B = bp[size_t(b)];
        bool cr = B.created->load() > 0.5f;
        bool by = B.bypassed->load() > 0.5f;
        float bf = B.freq->load();
        float bg = B.gain->load() + currentDynOffsetDb[b].load();
        float bq = B.q->load();
        int t    = static_cast<int>(B.type->load());
        int sl   = static_cast<int>(B.slope->load());
        int pl   = static_cast<int>(B.placement->load());
        if (cr && !by && (pl == 1 || pl == 2)) newHasMS = true;
        auto& S = prevLinSnap[size_t(b)];
        if (S.cr != cr || S.by != by || S.t != t || S.s != sl || S.pl != pl ||
            std::abs(S.f - bf) > 0.05f || std::abs(S.g - bg) > 0.03f || std::abs(S.q - bq) > 0.005f)
        {
            changed = true;
            S = { bf, bg, bq, 0.0f, t, sl, pl, cr, by };
        }
    }
    if (!changed) return;
    linKernelDirty = false;
    linHasMS = newHasMS;

    for (int ch = 0; ch < 2; ++ch)
    {
        linWorkIn.fill({ 0.0f, 0.0f });
        for (int k = 0; k <= linFftSize / 2; ++k)
        {
            float freq = juce::jmax(10.0f, float(k) * float(currentSampleRate) / float(linFftSize));
            double mag = 1.0;
            for (int b = 0; b < numBands; ++b)
            {
                const auto& S = prevLinSnap[size_t(b)];
                if (!S.cr || S.by) continue;
                bool applies = (S.pl == 0) || (linHasMS ? ((ch == 0 && S.pl == 1) || (ch == 1 && S.pl == 2))
                                                        : ((ch == 0 && S.pl == 3) || (ch == 1 && S.pl == 4)));
                if (!applies) continue;

                float bf = juce::jmin(S.f, float(currentSampleRate) * 0.45f);
                float bg = juce::jlimit(-30.0f, 30.0f, S.g);
                float bq = S.q;
                int type = S.t, slopeIdx = S.s;
                int numStages = (type == 7) ? 2 : slopeIndexToStages(slopeIdx);

                if (type == 3 || type == 4)
                {
                    if (slopeIdx == 0)
                    {
                        auto c = (type == 3)
                            ? juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(currentSampleRate, bf)
                            : juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass(currentSampleRate, bf);
                        mag *= c->getMagnitudeForFrequency(freq, currentSampleRate);
                    }
                    else
                    {
                        for (int s = 0; s < numStages; ++s)
                        {
                            float bwQ = (s == 0 && numStages == 1) ? bq : 0.5f / std::cos((2.0f * float(s) + 1.0f) * juce::MathConstants<float>::pi / (4.0f * float(numStages)));
                            auto c = (type == 3)
                                ? juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, bf, bwQ)
                                : juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, bf, bwQ);
                            mag *= c->getMagnitudeForFrequency(freq, currentSampleRate);
                        }
                    }
                }
                else if (type == 7)
                {
                    float tq = juce::jlimit(0.25f, 1.5f, bq * 0.65f);
                    auto cLo = juce::dsp::IIR::Coefficients<float>::makeLowShelf(currentSampleRate, bf, tq, juce::Decibels::decibelsToGain(-bg * 0.5f));
                    auto cHi = juce::dsp::IIR::Coefficients<float>::makeHighShelf(currentSampleRate, bf, tq, juce::Decibels::decibelsToGain(bg * 0.5f));
                    mag *= cLo->getMagnitudeForFrequency(freq, currentSampleRate) * cHi->getMagnitudeForFrequency(freq, currentSampleRate);
                }
                else if (type != 8)
                {
                    float gLin = juce::Decibels::decibelsToGain(bg / float(numStages));
                    float bellQ = (type == 0 && numStages > 1) ? juce::jmax(0.1f, bq / std::pow(float(numStages), 0.35f)) : bq;
                    juce::dsp::IIR::Coefficients<float>::Ptr c;
                    switch (type)
                    {
                        case 1: c = juce::dsp::IIR::Coefficients<float>::makeLowShelf(currentSampleRate, bf, bq, gLin); break;
                        case 2: c = juce::dsp::IIR::Coefficients<float>::makeHighShelf(currentSampleRate, bf, bq, gLin); break;
                        case 5: c = juce::dsp::IIR::Coefficients<float>::makeNotch(currentSampleRate, bf, bq); break;
                        case 6: c = juce::dsp::IIR::Coefficients<float>::makeBandPass(currentSampleRate, bf, bq); break;
                        default: c = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, bf, bellQ, gLin); break;
                    }
                    mag *= std::pow(c->getMagnitudeForFrequency(freq, currentSampleRate), double(numStages));
                }
            }
            linWorkIn[size_t(k)] = { float(mag), 0.0f };
            if (k > 0 && k < linFftSize / 2)
                linWorkIn[size_t(linFftSize - k)] = { float(mag), 0.0f };
        }

        linFFT.perform(linWorkIn.data(), linWorkOut.data(), true);
        linWorkIn.fill({ 0.0f, 0.0f });
        for (int n = 0; n < linFirLen; ++n)
        {
            int srcIdx = (n - linHalfFir + linFftSize) & (linFftSize - 1);
            float w = 0.5f * (1.0f - std::cos(2.0f * juce::MathConstants<float>::pi * float(n) / float(linFirLen - 1)));
            linWorkIn[size_t(n)] = { linWorkOut[size_t(srcIdx)].real() * w, 0.0f };
        }
        linFFT.perform(linWorkIn.data(), linKernelFreq[size_t(ch)].data(), false);
    }
}

void LoboEQ4AudioProcessor::releaseResources() {}

void LoboEQ4AudioProcessor::updateFilters(const juce::AudioBuffer<float>& mainBus, const juce::AudioBuffer<float>* scBus)
{
    int numSamples = mainBus.getNumSamples();
    bool scValid = (scBus != nullptr && scBus->getNumChannels() > 0 && scBus->getNumSamples() >= numSamples);

    for (int i = 0; i < numBands; ++i)
    {
        const auto& B = bp[size_t(i)];
        bool created  = B.created->load() > 0.5f;
        bool bypassed = B.bypassed->load() > 0.5f;

        if (!created || bypassed)
        {
            currentDynOffsetDb[i].store(0.0f);
            continue;
        }

        float freq     = B.freq->load();
        float safeFreq = juce::jmin(freq, float(activeFilterSampleRate) * 0.45f);
        float gainDb   = B.gain->load();
        float q        = B.q->load();
        float dynRange = B.dyn->load();
        float atkMs    = B.atk->load();
        float relMs    = B.rel->load();
        float density  = B.density->load();
        bool useSC     = B.sc->load() > 0.5f;
        int type       = static_cast<int>(B.type->load());
        int slopeIdx   = static_cast<int>(B.slope->load());
        int numStages  = (type == 7) ? 2 : slopeIndexToStages(slopeIdx);

        float atkC = std::exp(-1.0f / float(currentSampleRate * (atkMs * 0.001f)));
        float relC = std::exp(-1.0f / float(currentSampleRate * (relMs * 0.001f)));
        bool usingExternalSC = (useSC && scValid);
        const auto& detSrc = usingExternalSC ? *scBus : mainBus;

        float dynOffset = 0.0f;
        bool isSpectralMode = (density > 1.0f && type == 0);
        if (std::abs(dynRange) > 0.05f && !isSpectralMode)
        {
            auto* detW = detectorBuffer.getWritePointer(0);
            const auto* dL = detSrc.getReadPointer(0);
            if (detSrc.getNumChannels() > 1)
            {
                const auto* dR = detSrc.getReadPointer(1);
                for (int s = 0; s < numSamples; ++s)
                    detW[s] = (dL[s] + dR[s]) * 0.5f;
            }
            else
            {
                std::copy(dL, dL + numSamples, detW);
            }

            if (!usingExternalSC)
            {
                float detQ = juce::jlimit(0.5f, 16.0f, q * 1.5f);
                *detectorFilters[i].coefficients = *juce::dsp::IIR::Coefficients<float>::makeBandPass(
                    currentSampleRate, safeFreq, detQ);
                juce::dsp::AudioBlock<float> detBlock(detectorBuffer.getArrayOfWritePointers(), 1, size_t(numSamples));
                juce::dsp::ProcessContextReplacing<float> detCtx(detBlock);
                detectorFilters[i].process(detCtx);
            }

            const float* detData = detectorBuffer.getReadPointer(0);
            float env = envState[i];
            float effAtkC = (usingExternalSC && atkMs <= 0.05f) ? 0.0f
                          : (usingExternalSC ? std::exp(-1.0f / float(currentSampleRate * (atkMs * 0.0001f))) : atkC);
            if (usingExternalSC && atkMs <= 1.5f)
                env = juce::jmax(env, detectorBuffer.getMagnitude(0, 0, numSamples));
            for (int s = 0; s < numSamples; ++s)
            {
                float rect = std::abs(detData[s]);
                env = (rect > env) ? (env * effAtkC + rect * (1.0f - effAtkC))
                                   : (env * relC + rect * (1.0f - relC));
            }
            envState[i] = env;

            float envDb = juce::Decibels::gainToDecibels(env, -60.0f);
            float baseThresh = usingExternalSC ? -48.0f : -30.0f;
            float threshDb = baseThresh - (density * 0.18f);
            float spanDb = usingExternalSC ? 14.0f : juce::jmax(10.0f, 24.0f - (density * 0.12f));
            float over = juce::jlimit(0.0f, 1.0f, (envDb - threshDb) / spanDb);
            dynOffset = dynRange * over;
        }
        else
        {
            envState[i] = 0.0f;
        }

        currentDynOffsetDb[i].store(dynOffset);

        float totalGainDb = juce::jlimit(-30.0f, 30.0f, gainDb + dynOffset);
        float stageGainLin = juce::Decibels::decibelsToGain(totalGainDb / float(numStages));
        float bellQ = (type == 0 && numStages > 1) ? juce::jmax(0.1f, q / std::pow(float(numStages), 0.35f)) : q;

        float modFreq = safeFreq;
        if (type == 3) modFreq = juce::jlimit(10.0f, float(activeFilterSampleRate) * 0.45f, safeFreq * std::pow(2.0f, -dynOffset / 6.0f));
        if (type == 4) modFreq = juce::jlimit(10.0f, float(activeFilterSampleRate) * 0.45f, safeFreq * std::pow(2.0f,  dynOffset / 6.0f));

        if (soloBand.load() == i)
        {
            auto coeffs = juce::dsp::IIR::Coefficients<float>::makeBandPass(activeFilterSampleRate, safeFreq, juce::jmax(0.5f, q));
            for (int s = 0; s < numStages; ++s)
                *filters[i][size_t(s)].state = *coeffs;
        }
        else if (type == 3 || type == 4)
        {
            if (slopeIdx == 0)
            {
                auto c = (type == 3)
                    ? juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(activeFilterSampleRate, modFreq)
                    : juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass(activeFilterSampleRate, modFreq);
                *filters[i][0].state = *c;
            }
            else
            {
                for (int s = 0; s < numStages; ++s)
                {
                    float bwQ = (s == 0 && numStages == 1) ? q : 0.5f / std::cos((2.0f * float(s) + 1.0f) * juce::MathConstants<float>::pi / (4.0f * float(numStages)));
                    auto stageCoeffs = (type == 3)
                        ? juce::dsp::IIR::Coefficients<float>::makeHighPass(activeFilterSampleRate, modFreq, bwQ)
                        : juce::dsp::IIR::Coefficients<float>::makeLowPass(activeFilterSampleRate, modFreq, bwQ);
                    *filters[i][size_t(s)].state = *stageCoeffs;
                }
            }
        }
        else if (type == 7)
        {
            float halfLinPos = juce::Decibels::decibelsToGain(totalGainDb * 0.5f);
            float halfLinNeg = juce::Decibels::decibelsToGain(-totalGainDb * 0.5f);
            float tiltQ = juce::jlimit(0.25f, 1.5f, q * 0.65f);
            *filters[i][0].state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf(activeFilterSampleRate, safeFreq, tiltQ, halfLinNeg);
            *filters[i][1].state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf(activeFilterSampleRate, safeFreq, tiltQ, halfLinPos);
        }
        else
        {
            juce::dsp::IIR::Coefficients<float>::Ptr coeffs;
            switch (type)
            {
                case 1: coeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(activeFilterSampleRate, safeFreq, q, stageGainLin); break;
                case 2: coeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(activeFilterSampleRate, safeFreq, q, stageGainLin); break;
                case 5: coeffs = juce::dsp::IIR::Coefficients<float>::makeNotch(activeFilterSampleRate, safeFreq, q); break;
                case 6: coeffs = juce::dsp::IIR::Coefficients<float>::makeBandPass(activeFilterSampleRate, safeFreq, q); break;
                case 8: coeffs = juce::dsp::IIR::Coefficients<float>::makeAllPass(activeFilterSampleRate, safeFreq, q); break;
                default: coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(activeFilterSampleRate, safeFreq, bellQ, stageGainLin); break;
            }
            for (int s = 0; s < numStages; ++s)
                *filters[i][size_t(s)].state = *coeffs;
        }
    }
}

void LoboEQ4AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (pGlobalBypass->load() > 0.5f)
        return;

    auto mainBus = getBusBuffer(buffer, true, 0);
    if (mainBus.getNumChannels() == 0 || mainBus.getNumSamples() == 0)
        return;

    int totalSamples = mainBus.getNumSamples();
    bool isStereo = mainBus.getNumChannels() > 1;
    const auto* preL = mainBus.getReadPointer(0);
    const auto* preR = isStereo ? mainBus.getReadPointer(1) : preL;
    float preRmsSq = 0.0f;
    for (int i = 0; i < totalSamples; ++i)
    {
        float mono = (preL[i] + preR[i]) * 0.5f;
        preRmsSq += mono * mono;
        preFifo[preFifoIndex++] = mono;
        if (preFifoIndex == fftSize)
        {
            if (!nextPreFFTBlockReady.load())
            {
                std::copy(preFifo.begin(), preFifo.end(), preFftData.begin());
                nextPreFFTBlockReady.store(true);
            }
            preFifoIndex = 0;
        }

        lowPreFifo[size_t(lowPreWriteIdx)] = mono;
        lowPreWriteIdx = (lowPreWriteIdx + 1) & (lowFftSize - 1);
        if (++lowPreFifoIndex >= 2048)
        {
            if (!nextLowPreFFTBlockReady.load())
            {
                int firstPart = lowFftSize - lowPreWriteIdx;
                std::copy(lowPreFifo.begin() + lowPreWriteIdx, lowPreFifo.end(), lowPreFftData.begin());
                std::copy(lowPreFifo.begin(), lowPreFifo.begin() + lowPreWriteIdx, lowPreFftData.begin() + firstPart);
                nextLowPreFFTBlockReady.store(true);
            }
            lowPreFifoIndex = 0;
        }
    }

    juce::AudioBuffer<float> scBus;
    const juce::AudioBuffer<float>* scPtr = nullptr;
    if (getBusCount(true) > 1 && getBus(true, 1)->isEnabled() && getTotalNumInputChannels() > 2)
    {
        scBus = getBusBuffer(buffer, true, 1);
        if (scBus.getNumChannels() > 0 && scBus.getNumSamples() > 0)
        {
            scPtr = &scBus;
            const auto* scL = scBus.getReadPointer(0);
            const auto* scR = scBus.getNumChannels() > 1 ? scBus.getReadPointer(1) : scL;
            for (int i = 0; i < scBus.getNumSamples(); ++i)
            {
                scFifo[scFifoIndex++] = (scL[i] + scR[i]) * 0.5f;
                if (scFifoIndex == fftSize)
                {
                    if (!nextSCFFTBlockReady.load())
                    {
                        std::copy(scFifo.begin(), scFifo.end(), scFftData.begin());
                        nextSCFFTBlockReady.store(true);
                    }
                    scFifoIndex = 0;
                }
            }
        }
    }

    bool anySpectralActive = false;
    for (int b = 0; b < numBands; ++b)
    {
        const auto& B = bp[size_t(b)];
        if (B.created->load() > 0.5f && B.bypassed->load() < 0.5f &&
            static_cast<int>(B.type->load()) == 0 &&
            B.density->load() > 1.0f && std::abs(B.dyn->load()) > 0.05f)
        {
            anySpectralActive = true;
            break;
        }
    }

    int phaseMode = static_cast<int>(pPhaseMode->load());
    int baseLat = (phaseMode == 2 ? (linHopSize + linHalfFir) : (phaseMode == 1 ? int(oversampler.getLatencyInSamples()) : 0));
    setLatencySamples(baseLat + (anySpectralActive ? (specFftSize - specHopSize) : 0));

    if (phaseMode == 2 && soloBand.load() < 0)
    {
        activeFilterSampleRate = currentSampleRate;
        updateFilters(mainBus, scPtr);
        updateLinearPhaseKernels(false);

        auto* wL = mainBus.getWritePointer(0);
        auto* wR = isStereo ? mainBus.getWritePointer(1) : nullptr;
        for (int i = 0; i < totalSamples; ++i)
        {
            float in0 = wL[i];
            float in1 = wR ? wR[i] : in0;
            if (linHasMS && wR)
            {
                float m = (in0 + in1) * 0.5f;
                float s = (in0 - in1) * 0.5f;
                in0 = m; in1 = s;
            }
            linInBuf[0][size_t(linBufPos)] = in0;
            linInBuf[1][size_t(linBufPos)] = in1;

            float o0 = linOutBuf[0][size_t(linBufPos)];
            float o1 = linOutBuf[1][size_t(linBufPos)];
            if (linHasMS && wR)
            {
                wL[i] = o0 + o1;
                wR[i] = o0 - o1;
            }
            else
            {
                wL[i] = o0;
                if (wR) wR[i] = o1;
            }

            if (++linBufPos >= linHopSize)
            {
                linBufPos = 0;
                for (int c = 0; c < (wR ? 2 : 1); ++c)
                {
                    linWorkIn.fill({ 0.0f, 0.0f });
                    for (int n = 0; n < linHopSize; ++n)
                        linWorkIn[size_t(n)] = { linInBuf[size_t(c)][size_t(n)], 0.0f };
                    linFFT.perform(linWorkIn.data(), linWorkOut.data(), false);
                    for (int k = 0; k < linFftSize; ++k)
                        linWorkOut[size_t(k)] *= linKernelFreq[size_t(c)][size_t(k)];
                    linFFT.perform(linWorkOut.data(), linWorkIn.data(), true);
                    for (int n = 0; n < linHopSize; ++n)
                    {
                        linOutBuf[size_t(c)][size_t(n)] = linWorkIn[size_t(n)].real() + linOverlap[size_t(c)][size_t(n)];
                        linOverlap[size_t(c)][size_t(n)] = linWorkIn[size_t(n + linHopSize)].real();
                    }
                }
            }
        }
    }
    else if (phaseMode == 1)
    {
        activeFilterSampleRate = currentSampleRate * 2.0;
        updateFilters(mainBus, scPtr);
        juce::dsp::AudioBlock<float> fullBlock(mainBus);
        auto osBlock = oversampler.processSamplesUp(fullBlock);
        juce::dsp::ProcessContextReplacing<float> osCtx(osBlock);
        int solo = soloBand.load();
        if (solo >= 0 && solo < numBands)
        {
            filters[solo][0].process(osCtx);
        }
        else
        {
            int osN = int(osBlock.getNumSamples());
            for (int i = 0; i < numBands; ++i)
            {
                const auto& B = bp[size_t(i)];
                if (B.created->load() > 0.5f && B.bypassed->load() < 0.5f)
                {
                    int type = static_cast<int>(B.type->load());
                    int slopeIdx = static_cast<int>(B.slope->load());
                    int numStages = (type == 7) ? 2 : slopeIndexToStages(slopeIdx);
                    int place = static_cast<int>(B.placement->load());
                    if (place == 0 || osBlock.getNumChannels() < 2)
                    {
                        for (int s = 0; s < numStages; ++s)
                            filters[i][size_t(s)].process(osCtx);
                    }
                    else if (place == 1 || place == 2)
                    {
                        auto* l = osBlock.getChannelPointer(0);
                        auto* r = osBlock.getChannelPointer(1);
                        for (int k = 0; k < osN; ++k) { float m = (l[k] + r[k]) * 0.5f, s = (l[k] - r[k]) * 0.5f; l[k] = m; r[k] = s; }
                        auto chBlock = osBlock.getSingleChannelBlock(size_t(place == 1 ? 0 : 1));
                        juce::dsp::ProcessContextReplacing<float> chCtx(chBlock);
                        for (int s = 0; s < numStages; ++s) filters[i][size_t(s)].process(chCtx);
                        for (int k = 0; k < osN; ++k) { float m = l[k], s = r[k]; l[k] = m + s; r[k] = m - s; }
                    }
                    else
                    {
                        auto chBlock = osBlock.getSingleChannelBlock(size_t(place == 3 ? 0 : 1));
                        juce::dsp::ProcessContextReplacing<float> chCtx(chBlock);
                        for (int s = 0; s < numStages; ++s) filters[i][size_t(s)].process(chCtx);
                    }
                }
            }
        }
        oversampler.processSamplesDown(fullBlock);
    }
    else
    {
        activeFilterSampleRate = currentSampleRate;
        constexpr int subSize = 16;
        for (int offset = 0; offset < totalSamples; offset += subSize)
        {
            int chunk = juce::jmin(subSize, totalSamples - offset);
            juce::AudioBuffer<float> mainSub(mainBus.getArrayOfWritePointers(), mainBus.getNumChannels(), offset, chunk);
            juce::AudioBuffer<float> scSub;
            const juce::AudioBuffer<float>* scSubPtr = nullptr;
            if (scPtr != nullptr)
            {
                scSub.setDataToReferTo(scBus.getArrayOfWritePointers(), scBus.getNumChannels(), offset, chunk);
                scSubPtr = &scSub;
            }

            updateFilters(mainSub, scSubPtr);

            juce::dsp::AudioBlock<float> block(mainSub);
            juce::dsp::ProcessContextReplacing<float> context(block);

            int solo = soloBand.load();
            if (solo >= 0 && solo < numBands)
            {
                filters[solo][0].process(context);
            }
            else
            {
                for (int i = 0; i < numBands; ++i)
                {
                    const auto& B = bp[size_t(i)];
                    if (B.created->load() > 0.5f && B.bypassed->load() < 0.5f)
                    {
                        int type = static_cast<int>(B.type->load());
                        int slopeIdx = static_cast<int>(B.slope->load());
                        int numStages = (type == 7) ? 2 : slopeIndexToStages(slopeIdx);
                        int place = static_cast<int>(B.placement->load());
                        if (place == 0 || mainSub.getNumChannels() < 2)
                        {
                            for (int s = 0; s < numStages; ++s)
                                filters[i][size_t(s)].process(context);
                        }
                        else if (place == 1 || place == 2)
                        {
                            auto* l = mainSub.getWritePointer(0);
                            auto* r = mainSub.getWritePointer(1);
                            for (int k = 0; k < chunk; ++k)
                            {
                                float m = (l[k] + r[k]) * 0.5f;
                                float s = (l[k] - r[k]) * 0.5f;
                                l[k] = m; r[k] = s;
                            }
                            int ch = (place == 1) ? 0 : 1;
                            auto chBlock = block.getSingleChannelBlock(size_t(ch));
                            juce::dsp::ProcessContextReplacing<float> chCtx(chBlock);
                            for (int s = 0; s < numStages; ++s)
                                filters[i][size_t(s)].process(chCtx);
                            for (int k = 0; k < chunk; ++k)
                            {
                                float m = l[k], s = r[k];
                                l[k] = m + s; r[k] = m - s;
                            }
                        }
                        else
                        {
                            int ch = (place == 3) ? 0 : 1;
                            auto chBlock = block.getSingleChannelBlock(size_t(ch));
                            juce::dsp::ProcessContextReplacing<float> chCtx(chBlock);
                            for (int s = 0; s < numStages; ++s)
                                filters[i][size_t(s)].process(chCtx);
                        }
                    }
                }
            }
        }
    }

    if (anySpectralActive && soloBand.load() < 0)
    {
        auto* wL = mainBus.getWritePointer(0);
        auto* wR = isStereo ? mainBus.getWritePointer(1) : nullptr;
        for (int i = 0; i < totalSamples; ++i)
        {
            specInRing[0][size_t(specWritePos)] = wL[i];
            if (wR) specInRing[1][size_t(specWritePos)] = wR[i];

            wL[i] = specOutAccum[0][size_t(specWritePos)];
            specOutAccum[0][size_t(specWritePos)] = 0.0f;
            if (wR)
            {
                wR[i] = specOutAccum[1][size_t(specWritePos)];
                specOutAccum[1][size_t(specWritePos)] = 0.0f;
            }

            specWritePos = (specWritePos + 1) & (specFftSize - 1);
            if (++specHopCounter >= specHopSize)
            {
                specHopCounter = 0;
                struct ActiveSpec { int idx, place; float bf, dyn, thresh, aC, rC, bwOct; };
                std::array<ActiveSpec, numBands> activeList {};
                int numActiveSpec = 0;
                float hopRate = float(currentSampleRate) / float(specHopSize);
                for (int b = 0; b < numBands; ++b)
                {
                    for (int sl = 0; sl < numSpecSlices; ++sl)
                        currentSpecSliceDb[size_t(b)][size_t(sl)].store(0.0f);
                    const auto& B = bp[size_t(b)];
                    if (B.created->load() < 0.5f || B.bypassed->load() > 0.5f) continue;
                    if (static_cast<int>(B.type->load()) != 0) continue;
                    float dynR = B.dyn->load();
                    float dens = B.density->load();
                    if (std::abs(dynR) <= 0.05f || dens <= 1.0f) continue;
                    ActiveSpec a;
                    a.idx = b;
                    a.place = static_cast<int>(B.placement->load());
                    a.bf = juce::jmax(10.0f, B.freq->load());
                    a.dyn = dynR;
                    a.thresh = -36.0f - (dens * 0.22f);
                    a.aC = std::exp(-1.0f / juce::jmax(1.0f, hopRate * B.atk->load() * 0.001f));
                    a.rC = std::exp(-1.0f / juce::jmax(1.0f, hopRate * B.rel->load() * 0.001f));
                    a.bwOct = 1.4f / juce::jmax(0.25f, B.q->load());
                    activeList[size_t(numActiveSpec++)] = a;
                }

                for (int c = 0; c < (wR ? 2 : 1); ++c)
                {
                    for (int n = 0; n < specFftSize; ++n)
                    {
                        int rIdx = (specWritePos + n) & (specFftSize - 1);
                        specWorkIn[size_t(n)] = { specInRing[size_t(c)][size_t(rIdx)] * specHann[size_t(n)], 0.0f };
                    }
                    specFFT.perform(specWorkIn.data(), specWorkOut.data(), false);

                    for (int k = 1; k < specFftSize / 2; ++k)
                    {
                        float freq = float(k) * float(currentSampleRate) / float(specFftSize);
                        float binMag = std::abs(specWorkOut[size_t(k)]) * 2.0f / float(specFftSize);
                        float totalBinDb = 0.0f;

                        for (int ai = 0; ai < numActiveSpec; ++ai)
                        {
                            const auto& A = activeList[size_t(ai)];
                            if ((c == 0 && A.place == 4) || (c == 1 && A.place == 3)) continue;

                            float octDist = std::log2(juce::jmax(10.0f, freq) / A.bf);
                            float normHalf = octDist / (A.bwOct * 0.5f);
                            if (std::abs(normHalf) > 2.8f) continue;
                            float weight = std::exp(-0.5f * normHalf * normHalf);
                            if (weight < 0.02f) continue;

                            float& env = specEnv[size_t(A.idx)][size_t(k)];
                            if (c == 0)
                                env = (binMag > env) ? (env * A.aC + binMag * (1.0f - A.aC)) : (env * A.rC + binMag * (1.0f - A.rC));

                            float envDb = juce::Decibels::gainToDecibels(env, -80.0f);
                            float over = juce::jlimit(0.0f, 1.0f, (envDb - A.thresh) / 18.0f);
                            float binGainDb = A.dyn * over * weight;
                            totalBinDb += binGainDb;

                            if (c == 0)
                            {
                                int sl = juce::jlimit(0, numSpecSlices - 1, int(((octDist / A.bwOct) + 0.5f) * float(numSpecSlices)));
                                float prev = currentSpecSliceDb[size_t(A.idx)][size_t(sl)].load();
                                if (std::abs(binGainDb) > std::abs(prev))
                                    currentSpecSliceDb[size_t(A.idx)][size_t(sl)].store(binGainDb);
                            }
                        }

                        if (std::abs(totalBinDb) > 0.01f)
                        {
                            float gLin = juce::Decibels::decibelsToGain(juce::jlimit(-30.0f, 30.0f, totalBinDb));
                            specWorkOut[size_t(k)] *= gLin;
                            specWorkOut[size_t(specFftSize - k)] *= gLin;
                        }
                    }

                    specFFT.perform(specWorkOut.data(), specWorkIn.data(), true);
                    for (int n = 0; n < specFftSize; ++n)
                    {
                        int wIdx = (specWritePos + n) & (specFftSize - 1);
                        specOutAccum[size_t(c)][size_t(wIdx)] += specWorkIn[size_t(n)].real() * specHann[size_t(n)] * (2.0f / 3.0f);
                    }
                }
            }
        }
    }

    bool autoGainOn = pAutoGain->load() > 0.5f;
    if (autoGainOn && preRmsSq > 1e-8f)
    {
        float postRmsSq = 0.0f;
        const auto* postL = mainBus.getReadPointer(0);
        const auto* postR = isStereo ? mainBus.getReadPointer(1) : postL;
        for (int i = 0; i < totalSamples; ++i)
        {
            float m = (postL[i] + postR[i]) * 0.5f;
            postRmsSq += m * m;
        }
        float ratio = (postRmsSq > 1e-8f) ? juce::jlimit(0.25f, 4.0f, std::sqrt(preRmsSq / postRmsSq)) : 1.0f;
        autoGainEnv = autoGainEnv * 0.92f + ratio * 0.08f;
    }
    else
    {
        autoGainEnv = autoGainEnv * 0.92f + 0.08f;
    }

    float outDb = pOutGain->load();
    float targetOutGain = ((outDb <= -95.0f) ? 0.0f : juce::Decibels::decibelsToGain(outDb)) * (autoGainOn ? autoGainEnv : 1.0f);
    outGainSmoothed.setTargetValue(targetOutGain);
    outGainSmoothed.applyGain(mainBus, totalSamples);

    outPeakL.store(mainBus.getMagnitude(0, 0, totalSamples));
    outPeakR.store(isStereo ? mainBus.getMagnitude(1, 0, totalSamples) : outPeakL.load());

    const auto* chL = mainBus.getReadPointer(0);
    const auto* chR = isStereo ? mainBus.getReadPointer(1) : chL;
    for (int i = 0; i < totalSamples; ++i)
    {
        float mono = (chL[i] + chR[i]) * 0.5f;
        fifo[fifoIndex++] = mono;
        if (fifoIndex == fftSize)
        {
            if (!nextFFTBlockReady.load())
            {
                std::copy(fifo.begin(), fifo.end(), fftData.begin());
                nextFFTBlockReady.store(true);
            }
            fifoIndex = 0;
        }

        lowFifo[size_t(lowWriteIdx)] = mono;
        lowWriteIdx = (lowWriteIdx + 1) & (lowFftSize - 1);
        if (++lowFifoIndex >= 2048)
        {
            if (!nextLowFFTBlockReady.load())
            {
                int firstPart = lowFftSize - lowWriteIdx;
                std::copy(lowFifo.begin() + lowWriteIdx, lowFifo.end(), lowFftData.begin());
                std::copy(lowFifo.begin(), lowFifo.begin() + lowWriteIdx, lowFftData.begin() + firstPart);
                nextLowFFTBlockReady.store(true);
            }
            lowFifoIndex = 0;
        }
    }
}

void LoboEQ4AudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void LoboEQ4AudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessorEditor* LoboEQ4AudioProcessor::createEditor()
{
    return new LoboEQ4AudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LoboEQ4AudioProcessor();
}
