#include "PluginProcessor.h"
#include "PluginEditor.h"

LoboEQ4AudioProcessor::LoboEQ4AudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)
                     .withInput("Sidechain", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
}

int LoboEQ4AudioProcessor::slopeIndexToStages(int idx)
{
    static constexpr int stages[6] = { 1, 2, 3, 4, 6, 8 };
    return stages[juce::jlimit(0, 5, idx)];
}

juce::AudioProcessorValueTreeState::ParameterLayout LoboEQ4AudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "output_gain", "Output Gain",
        juce::NormalisableRange<float>(-96.0f, 24.0f, 0.1f, 2.5f), 0.0f));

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
            juce::NormalisableRange<float>(-15.0f, 15.0f, 0.05f), 0.0f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            p + "q", "B" + juce::String(i + 1) + " Q",
            juce::NormalisableRange<float>(0.1f, 18.0f, 0.01f, 0.4f), 0.75f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            p + "dyn", "B" + juce::String(i + 1) + " Dyn",
            juce::NormalisableRange<float>(-15.0f, 15.0f, 0.05f), 0.0f));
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
            juce::StringArray{ "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut" }, 0));
        layout.add(std::make_unique<juce::AudioParameterChoice>(
            p + "slope", "B" + juce::String(i + 1) + " Slope",
            juce::StringArray{ "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct", "72 dB/oct", "96 dB/oct" }, 0));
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

    juce::dsp::ProcessSpec spec { currentSampleRate, juce::uint32(samplesPerBlock), 2 };
    for (int i = 0; i < numBands; ++i)
    {
        for (int s = 0; s < int(filters[i].size()); ++s)
            filters[i][size_t(s)].prepare(spec);
        detectorFilters[i].prepare({ currentSampleRate, juce::uint32(samplesPerBlock), 1 });
        envState[i] = 0.0f;
        currentDynOffsetDb[i].store(0.0f);
    }

    detectorBuffer.setSize(1, samplesPerBlock);
}

void LoboEQ4AudioProcessor::releaseResources() {}

void LoboEQ4AudioProcessor::updateFilters(const juce::AudioBuffer<float>& mainBus, const juce::AudioBuffer<float>* scBus)
{
    int numSamples = mainBus.getNumSamples();
    bool scValid = (scBus != nullptr && scBus->getNumChannels() > 0 && scBus->getNumSamples() >= numSamples);

    for (int i = 0; i < numBands; ++i)
    {
        auto prefix = "band" + juce::String(i) + "_";
        bool created  = apvts.getRawParameterValue(prefix + "created")->load() > 0.5f;
        bool bypassed = apvts.getRawParameterValue(prefix + "bypassed")->load() > 0.5f;

        if (!created || bypassed)
        {
            currentDynOffsetDb[i].store(0.0f);
            continue;
        }

        float freq     = apvts.getRawParameterValue(prefix + "freq")->load();
        float safeFreq = juce::jmin(freq, float(currentSampleRate) * 0.45f);
        float gainDb   = apvts.getRawParameterValue(prefix + "gain")->load();
        float q        = apvts.getRawParameterValue(prefix + "q")->load();
        float dynRange = apvts.getRawParameterValue(prefix + "dyn")->load();
        float atkMs    = apvts.getRawParameterValue(prefix + "atk")->load();
        float relMs    = apvts.getRawParameterValue(prefix + "rel")->load();
        float density  = apvts.getRawParameterValue(prefix + "density")->load();
        bool useSC     = apvts.getRawParameterValue(prefix + "sc")->load() > 0.5f;
        int type       = static_cast<int>(apvts.getRawParameterValue(prefix + "type")->load());
        int slopeIdx   = static_cast<int>(apvts.getRawParameterValue(prefix + "slope")->load());
        int numStages  = slopeIndexToStages(slopeIdx);

        float atkC = std::exp(-1.0f / float(currentSampleRate * (atkMs * 0.001f)));
        float relC = std::exp(-1.0f / float(currentSampleRate * (relMs * 0.001f)));
        bool usingExternalSC = (useSC && scValid);
        const auto& detSrc = usingExternalSC ? *scBus : mainBus;

        float dynOffset = 0.0f;
        if (std::abs(dynRange) > 0.05f)
        {
            detectorBuffer.copyFrom(0, 0, detSrc, 0, 0, numSamples);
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

        float totalGainDb = juce::jlimit(-24.0f, 24.0f, gainDb + dynOffset);
        float stageGainLin = juce::Decibels::decibelsToGain(totalGainDb / float(numStages));
        float cutQ = (numStages > 1) ? 0.7071f : q;
        float bellQ = (type == 0 && numStages > 1) ? juce::jmax(0.1f, q / std::pow(float(numStages), 0.35f)) : q;

        float modFreq = safeFreq;
        if (type == 3) modFreq = juce::jlimit(10.0f, float(currentSampleRate) * 0.45f, safeFreq * std::pow(2.0f, -dynOffset / 6.0f));
        if (type == 4) modFreq = juce::jlimit(10.0f, float(currentSampleRate) * 0.45f, safeFreq * std::pow(2.0f,  dynOffset / 6.0f));

        juce::dsp::IIR::Coefficients<float>::Ptr coeffs;
        if (soloBand.load() == i)
        {
            coeffs = juce::dsp::IIR::Coefficients<float>::makeBandPass(currentSampleRate, safeFreq, juce::jmax(0.5f, q));
        }
        else
        {
            switch (type)
            {
                case 1: coeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(currentSampleRate, safeFreq, q, stageGainLin); break;
                case 2: coeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(currentSampleRate, safeFreq, q, stageGainLin); break;
                case 3: coeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, modFreq, cutQ); break;
                case 4: coeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, modFreq, cutQ); break;
                default: coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, safeFreq, bellQ, stageGainLin); break;
            }
        }

        if ((type == 3 || type == 4) && soloBand.load() != i)
        {
            for (int s = 0; s < numStages; ++s)
            {
                float bwQ = 0.5f / std::cos((2.0f * float(s) + 1.0f) * juce::MathConstants<float>::pi / (4.0f * float(numStages)));
                if (s == 0 && numStages == 1) bwQ = q;
                auto stageCoeffs = (type == 3)
                    ? juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, modFreq, bwQ)
                    : juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, modFreq, bwQ);
                *filters[i][size_t(s)].state = *stageCoeffs;
            }
        }
        else
        {
            for (int s = 0; s < numStages; ++s)
                *filters[i][size_t(s)].state = *coeffs;
        }}

void LoboEQ4AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (globalBypass.load())
        return;

    auto mainBus = getBusBuffer(buffer, true, 0);
    if (mainBus.getNumChannels() == 0 || mainBus.getNumSamples() == 0)
        return;

    const auto* preCh0 = mainBus.getReadPointer(0);
    for (int i = 0; i < mainBus.getNumSamples(); ++i)
    {
        preFifo[preFifoIndex++] = preCh0[i];
        if (preFifoIndex == fftSize)
        {
            if (!nextPreFFTBlockReady.load())
            {
                std::copy(preFifo.begin(), preFifo.end(), preFftData.begin());
                nextPreFFTBlockReady.store(true);
            }
            preFifoIndex = 0;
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
            const auto* scCh0 = scBus.getReadPointer(0);
            for (int i = 0; i < scBus.getNumSamples(); ++i)
            {
                scFifo[scFifoIndex++] = scCh0[i];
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

    int phaseMode = static_cast<int>(apvts.getRawParameterValue("phase_mode")->load());
    setLatencySamples(0);
    int totalSamples = mainBus.getNumSamples();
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
                auto prefix = "band" + juce::String(i) + "_";
                bool created = apvts.getRawParameterValue(prefix + "created")->load() > 0.5f;
                bool bypassed = apvts.getRawParameterValue(prefix + "bypassed")->load() > 0.5f;
                if (created && !bypassed)
                {
                    int slopeIdx = static_cast<int>(apvts.getRawParameterValue(prefix + "slope")->load());
                    int numStages = slopeIndexToStages(slopeIdx);
                    int place = static_cast<int>(apvts.getRawParameterValue(prefix + "placement")->load());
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

    float outDb = apvts.getRawParameterValue("output_gain")->load();
    float outGain = (outDb <= -95.0f) ? 0.0f : juce::Decibels::decibelsToGain(outDb);
    mainBus.applyGain(outGain);

    outPeakL.store(mainBus.getMagnitude(0, 0, mainBus.getNumSamples()));
    outPeakR.store(mainBus.getNumChannels() > 1 ? mainBus.getMagnitude(1, 0, mainBus.getNumSamples()) : outPeakL.load());

    const auto* ch0 = mainBus.getReadPointer(0);
    for (int i = 0; i < mainBus.getNumSamples(); ++i)
    {
        fifo[fifoIndex++] = ch0[i];
        if (fifoIndex == fftSize)
        {
            if (!nextFFTBlockReady.load())
            {
                std::copy(fifo.begin(), fifo.end(), fftData.begin());
                nextFFTBlockReady.store(true);
            }
            fifoIndex = 0;
        }

        lowFifo[size_t(lowWriteIdx)] = ch0[i];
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
        }   }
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