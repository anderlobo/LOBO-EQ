#include "PluginProcessor.h"
#include "PluginEditor.h"

LoboEQ4AudioProcessor::LoboEQ4AudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout LoboEQ4AudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    const std::array<float, numBands> defaultFreqs { 85.0f, 350.0f, 1800.0f, 7500.0f };
    const std::array<float, numBands> defaultGains { 3.5f, 0.0f, 0.0f, 1.5f };

    for (int i = 0; i < numBands; ++i)
    {
        auto prefix = "band" + juce::String(i) + "_";
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            prefix + "freq", "Band " + juce::String(i + 1) + " Freq",
            juce::NormalisableRange<float>(20.0f, 20000.0f, 0.1f, 0.25f), defaultFreqs[i]));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            prefix + "gain", "Band " + juce::String(i + 1) + " Gain",
            juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), defaultGains[i]));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            prefix + "q", "Band " + juce::String(i + 1) + " Q",
            juce::NormalisableRange<float>(0.1f, 12.0f, 0.01f, 0.4f), 1.0f));
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            prefix + "active", "Band " + juce::String(i + 1) + " Active", true));
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            prefix + "type", "Band " + juce::String(i + 1) + " Type",
            juce::StringArray { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut" },
            i == 3 ? 2 : 0));
    }

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "output_gain", "Output Gain",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f));

    return { params.begin(), params.end() };
}

void LoboEQ4AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(samplesPerBlock),
                                   static_cast<juce::uint32>(getTotalNumOutputChannels()) };
    for (auto& f : filters)
        f.prepare(spec);
    updateFilters();
}

void LoboEQ4AudioProcessor::releaseResources() {}

bool LoboEQ4AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void LoboEQ4AudioProcessor::updateFilters()
{
    for (int i = 0; i < numBands; ++i)
    {
        auto prefix = "band" + juce::String(i) + "_";
        float freq = apvts.getRawParameterValue(prefix + "freq")->load();
        float gainDb = apvts.getRawParameterValue(prefix + "gain")->load();
        float q = apvts.getRawParameterValue(prefix + "q")->load();
        int type = static_cast<int>(apvts.getRawParameterValue(prefix + "type")->load());

        float gainLin = juce::Decibels::decibelsToGain(gainDb);
        juce::dsp::IIR::Coefficients<float>::Ptr coeffs;

        switch (type)
        {
            case 1: coeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(currentSampleRate, freq, q, gainLin); break;
            case 2: coeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(currentSampleRate, freq, q, gainLin); break;
            case 3: coeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, freq, q); break;
            case 4: coeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, freq, q); break;
            default: coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, freq, q, gainLin); break;
        }
        *filters[i].state = *coeffs;
    }
}

void LoboEQ4AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    updateFilters();

    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> context(block);

    for (int i = 0; i < numBands; ++i)
    {
        if (apvts.getRawParameterValue("band" + juce::String(i) + "_active")->load() > 0.5f)
            filters[i].process(context);
    }

    float outGain = juce::Decibels::decibelsToGain(apvts.getRawParameterValue("output_gain")->load());
    buffer.applyGain(outGain);

    outPeakL.store(buffer.getMagnitude(0, 0, buffer.getNumSamples()));
    outPeakR.store(buffer.getNumChannels() > 1 ? buffer.getMagnitude(1, 0, buffer.getNumSamples()) : outPeakL.load());

    const auto* ch0 = buffer.getReadPointer(0);
    for (int i = 0; i < buffer.getNumSamples(); ++i)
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