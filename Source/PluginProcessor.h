#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>

class LoboEQ4AudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numBands = 12;
    static constexpr int maxSlopeStages = 8;
    static constexpr int numSpecSlices = 8;
    static constexpr int fftOrder = 12;
    static constexpr int fftSize  = 1 << fftOrder;
    static constexpr int lowFftOrder = 14;
    static constexpr int lowFftSize  = 1 << lowFftOrder;

    LoboEQ4AudioProcessor();
    ~LoboEQ4AudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    double getCurrentSampleRate() const { return currentSampleRate; }
    static int slopeIndexToStages(int idx);

    juce::AudioProcessorValueTreeState apvts;

    std::array<float, fftSize> fftData {}, preFftData {}, scFftData {};
    std::atomic<bool> nextFFTBlockReady { false }, nextPreFFTBlockReady { false }, nextSCFFTBlockReady { false };
    std::array<float, lowFftSize> lowFifo {};
    std::array<float, lowFftSize * 2> lowFftData {};
    int lowFifoIndex = 0;
    int lowWriteIdx = 0;
    std::atomic<bool> nextLowFFTBlockReady { false };
    std::atomic<float> outPeakL { 0.0f }, outPeakR { 0.0f };
    std::array<std::atomic<float>, numBands> currentDynOffsetDb {};
    std::array<std::array<std::atomic<float>, numSpecSlices>, numBands> currentSpecSliceDb {};
    std::atomic<int> soloBand { -1 };
    std::atomic<bool> globalBypass { false };
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateFilters(const juce::AudioBuffer<float>& mainBus, const juce::AudioBuffer<float>* scBus);

    using Filter = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>>;
    std::array<std::array<Filter, maxSlopeStages>, numBands> filters;
    std::array<std::array<Filter, numSpecSlices>, numBands> specFilters;
    std::array<juce::dsp::IIR::Filter<float>, numBands> detectorFilters;
    std::array<std::array<juce::dsp::IIR::Filter<float>, numSpecSlices>, numBands> specDetFilters;
    juce::AudioBuffer<float> detectorBuffer;
    std::array<float, numBands> envState {};
    std::array<float, numBands> smoothedDyn {};
    std::array<std::array<float, numSpecSlices>, numBands> specEnvState {};
    std::array<std::array<float, numSpecSlices>, numBands> specSmoothedDyn {};

    std::array<float, fftSize> fifo {}, preFifo {}, scFifo {};
    int fifoIndex = 0, preFifoIndex = 0, scFifoIndex = 0;
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoboEQ4AudioProcessor)
};