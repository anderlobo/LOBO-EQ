#include "PluginProcessor.h"
#include "PluginEditor.h"

LoboEQ4AudioProcessor::LoboEQ4AudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)
                     .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
}

int LoboEQ4AudioProcessor::slopeIndexToStages(int idx)
{
    static constexpr std::array<int, 6> stages { 1, 2, 3, 4, 6, 8 };
    return stages[size_t(juce::jlimit(0, 5, idx))];
}

juce::AudioProcessorValueTreeState::ParameterLayout LoboEQ4AudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    for (int i = 0; i < numBands; ++i)
    {
        auto prefix = "band" + juce::String(i) + "_";
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            prefix + "freq", "Band " + juce::String(i + 1) + " Freq",
            juce::NormalisableRange<float>(10.0f, 20000.0f, 0.1f, 0.25f), 1000.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            prefix + "gain", "Band " + juce::String(i + 1) + " Gain",
            juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            prefix + "q", "Band " + juce::String(i + 1) + " Q",
            juce::NormalisableRange<float>(0.1f, 12.0f, 0.01f, 0.4f), 0.75f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            prefix + "dyn", "Band " + juce::String(i + 1) + " Dyn",
            juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            prefix + "atk", "Band " + juce::String(i + 1) + " Attack",
            juce::NormalisableRange<float>(0.1f, 200.0f, 0.1f, 0.35f), 5.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            prefix + "rel", "Band " + juce::String(i + 1) + " Release",
            juce::NormalisableRange<float>(0.5f, 1000.0f, 0.5f, 0.35f), 80.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            prefix + "density", "Band " + juce::String(i + 1) + " Spectral Density",
            juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            prefix + "sc", "Band " + juce::String(i + 1) + " Sidechain", false));
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            prefix + "created", "Band " + juce::String(i + 1) + " Created", false));
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            prefix + "bypassed", "Band " + juce::String(i + 1) + " Bypassed", false));
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            prefix + "type", "Band " + juce::String(i + 1) + " Type",
            juce::StringArray { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut" }, 0));
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            prefix + "slope", "Band " + juce::String(i + 1) + " Slope",
            juce::StringArray { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct", "72 dB/oct", "96 dB/oct" }, 0));
    }

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "output_gain", "Output Gain",
        juce::NormalisableRange<float>(-96.0f, 36.0f, 0.1f, 2.0f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "phase_mode", "Phase Mode",
        juce::StringArray { "Zero Latency", "Natural Phase", "Linear Phase" }, 1));

    return { params.begin(), params.end() };
}

void LoboEQ4AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(samplesPerBlock),
                                   static_cast<juce::uint32>(getTotalNumOutputChannels()) };
    for (auto& bandFilters : filters)
        for (auto& f : bandFilters)
            f.prepare(spec);
    for (auto& sfBand : specFilters)
        for (auto& sf : sfBand)
            sf.prepare(spec);

    juce::dsp::ProcessSpec monoSpec { sampleRate, static_cast<juce::uint32>(samplesPerBlock), 1 };
    for (auto& df : detectorFilters)
        df.prepare(monoSpec);
    for (auto& sdfBand : specDetFilters)
        for (auto& sdf : sdfBand)
            sdf.prepare(monoSpec);

    detectorBuffer.setSize(1, samplesPerBlock);
    envState.fill(0.0f);
    smoothedDyn.fill(0.0f);
    for (auto& arr : specEnvState) arr.fill(0.0f);
    for (auto& arr : specSmoothedDyn) arr.fill(0.0f);
}

void LoboEQ4AudioProcessor::releaseResources() {}

bool LoboEQ4AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return true;
}

void LoboEQ4AudioProcessor::updateFilters(const juce::AudioBuffer<float>& mainBus, const juce::AudioBuffer<float>* scBus)
{
    int numSamples = mainBus.getNumSamples();
    if (numSamples <= 0 || mainBus.getNumChannels() == 0) return;

    if (detectorBuffer.getNumSamples() < numSamples)
        detectorBuffer.setSize(1, numSamples, false, false, true);

    bool scValid = (scBus != nullptr && scBus->getNumChannels() > 0 && scBus->getNumSamples() >= numSamples);
    int solo = soloBand.load();

    for (int i = 0; i < numBands; ++i)
    {
        auto prefix = "band" + juce::String(i) + "_";
        bool created = apvts.getRawParameterValue(prefix + "created")->load() > 0.5f;
        if (!created && solo != i) continue;

        float freq = apvts.getRawParameterValue(prefix + "freq")->load();
        float safeFreq = juce::jmin(freq, float(currentSampleRate) * 0.45f);
        float gainDb = apvts.getRawParameterValue(prefix + "gain")->load();
        float q = apvts.getRawParameterValue(prefix + "q")->load();
        float dynRange = apvts.getRawParameterValue(prefix + "dyn")->load();
        float atkMs = apvts.getRawParameterValue(prefix + "atk")->load();
        float relMs = apvts.getRawParameterValue(prefix + "rel")->load();
        float density = apvts.getRawParameterValue(prefix + "density")->load();
        bool useSC = apvts.getRawParameterValue(prefix + "sc")->load() > 0.5f;
        int type = static_cast<int>(apvts.getRawParameterValue(prefix + "type")->load());
        int slopeIdx = static_cast<int>(apvts.getRawParameterValue(prefix + "slope")->load());
        int numStages = slopeIndexToStages(slopeIdx);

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
            float effAtkC = usingExternalSC ? std::exp(-1.0f / float(currentSampleRate * juce::jmax(0.00005f, atkMs * 0.0001f))) : atkC;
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
            if (density > 5.0f)
            {
                float sliceQ = juce::jlimit(6.0f, 32.0f, 6.0f + density * 0.24f);
                float halfSpanOct = 0.65f / juce::jmax(0.4f, q);
                for (int sl = 0; sl < numSpecSlices; ++sl)
                {
                    float normPos = (float(sl) / float(numSpecSlices - 1)) * 2.0f - 1.0f;
                    float fSlice = juce::jlimit(20.0f, float(currentSampleRate) * 0.45f,
                                                safeFreq * std::pow(2.0f, normPos * halfSpanOct));
                    detectorBuffer.copyFrom(0, 0, detSrc, 0, 0, numSamples);
                    *specDetFilters[i][size_t(sl)].coefficients = *juce::dsp::IIR::Coefficients<float>::makeBandPass(
                        currentSampleRate, fSlice, sliceQ);

                    const float* sData = detectorBuffer.getReadPointer(0);
                    float sEnv = specEnvState[i][size_t(sl)];
                    for (int s = 0; s < numSamples; ++s)
                    {
                        float rect = std::abs(sData[s]);
                        sEnv = (rect > sEnv) ? (sEnv * atkC + rect * (1.0f - atkC))
                                             : (sEnv * relC + rect * (1.0f - relC));
                    }
                    specEnvState[i][size_t(sl)] = sEnv;

                    float sDb = juce::Decibels::gainToDecibels(sEnv, -60.0f);
                    float sOver = juce::jlimit(0.0f, 1.0f, (sDb - threshDb) / spanDb);
                    float targetSlice = dynRange * sOver * (density * 0.01f);
                    specSmoothedDyn[i][size_t(sl)] += (targetSlice - specSmoothedDyn[i][size_t(sl)]) * 0.25f;
                    currentSpecSliceDb[i][size_t(sl)].store(specSmoothedDyn[i][size_t(sl)]);

                    float sGainLin = juce::Decibels::decibelsToGain(juce::jlimit(-24.0f, 24.0f, specSmoothedDyn[i][size_t(sl)]));
                    *specFilters[i][size_t(sl)].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(
                        currentSampleRate, fSlice, sliceQ, sGainLin);
                }
            }
        }
        smoothedDyn[i] += (dynOffset - smoothedDyn[i]) * 0.25f;
        currentDynOffsetDb[i].store(smoothedDyn[i]);

        float mainDyn = (density > 5.0f) ? smoothedDyn[i] * (1.0f - density * 0.007f) : smoothedDyn[i];
        float totalGainDb = juce::jlimit(-24.0f, 24.0f, gainDb + mainDyn);
        float stageGainLin = juce::Decibels::decibelsToGain(totalGainDb / float(numStages));
        float cutQ = (numStages > 1) ? 0.7071f : q;

        juce::dsp::IIR::Coefficients<float>::Ptr coeffs;
        if (solo == i)
        {
            coeffs = juce::dsp::IIR::Coefficients<float>::makeBandPass(currentSampleRate, safeFreq, juce::jmax(0.1f, q));
            *filters[i][0].state = *coeffs;
        }
        else
        {
            switch (type)
            {
                case 1: coeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(currentSampleRate, safeFreq, q, stageGainLin); break;
                case 2: coeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(currentSampleRate, safeFreq, q, stageGainLin); break;
                case 3: coeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, safeFreq, cutQ); break;
                case 4: coeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, safeFreq, cutQ); break;
                default: coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, safeFreq, q, stageGainLin); break;
            }
            for (int s = 0; s < numStages; ++s)
                *filters[i][size_t(s)].state = *coeffs;
        }
    }
}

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
    setLatencySamples(phaseMode == 2 ? fftSize / 2 : (phaseMode == 1 ? 4 : 0));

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
                    for (int s = 0; s < numStages; ++s)
                        filters[i][size_t(s)].process(context);

                    float dynRange = apvts.getRawParameterValue(prefix + "dyn")->load();
                    float density  = apvts.getRawParameterValue(prefix + "density")->load();
                    if (std::abs(dynRange) > 0.05f && density > 5.0f)
                    {
                        for (int sl = 0; sl < numSpecSlices; ++sl)
                            specFilters[i][size_t(sl)].process(context);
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
    }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LoboEQ4AudioProcessor();
}