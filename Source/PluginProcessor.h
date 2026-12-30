#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>

class LoboEQ4AudioProcessor : public juce::AudioProcessor
{
public:
    LoboEQ4AudioProcessor();
    ~LoboEQ4AudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "LOBO EQ4"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    static constexpr int numBands = 24;
    static constexpr int maxStagesPerBand = 8;
    static constexpr int fftOrder = 12;
    static constexpr int fftSize  = 1 << fftOrder;
    static constexpr int lowFftOrder = 14;
    static constexpr int lowFftSize  = 1 << lowFftOrder;
    static constexpr int linFftOrder = 11;
    static constexpr int linFftSize  = 1 << linFftOrder;
    static constexpr int linHopSize  = linFftSize / 2;
    static constexpr int linHalfFir  = 512;
    static constexpr int linFirLen   = linHalfFir * 2 + 1;
    static constexpr int specFftOrder = 10;
    static constexpr int specFftSize  = 1 << specFftOrder;
    static constexpr int specHopSize  = specFftSize / 4;
    static constexpr int numSpecSlices = 16;

    static int slopeIndexToStages(int idx);

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;

    std::array<float, fftSize> fftData {}, preFftData {}, scFftData {};
    std::atomic<bool> nextFFTBlockReady { false }, nextPreFFTBlockReady { false }, nextSCFFTBlockReady { false };

    std::array<float, lowFftSize> lowFifo {}, lowPreFifo {};
    std::array<float, lowFftSize * 2> lowFftData {}, lowPreFftData {};
    int lowFifoIndex = 0, lowPreFifoIndex = 0;
    int lowWriteIdx = 0, lowPreWriteIdx = 0;
    std::atomic<bool> nextLowFFTBlockReady { false }, nextLowPreFFTBlockReady { false };

    std::atomic<float> outPeakL { 0.0f }, outPeakR { 0.0f };
    std::array<std::atomic<float>, numBands> currentDynOffsetDb {};
    std::array<std::array<std::atomic<float>, numSpecSlices>, numBands> currentSpecSliceDb {};
    std::atomic<int> soloBand { -1 };

    double getCurrentSampleRate() const { return currentSampleRate; }

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateFilters(const juce::AudioBuffer<float>& mainBus, const juce::AudioBuffer<float>* scBus);

    double currentSampleRate = 44100.0;

    std::array<std::array<juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
        juce::dsp::IIR::Coefficients<float>>, maxStagesPerBand>, numBands> filters;
    std::array<juce::dsp::IIR::Filter<float>, numBands> detectorFilters;
    std::array<float, numBands> envState {};
    juce::AudioBuffer<float> detectorBuffer;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outGainSmoothed { 1.0f };
    float autoGainEnv = 1.0f;

    std::array<float, fftSize> fifo {}, preFifo {}, scFifo {};
    int fifoIndex = 0, preFifoIndex = 0, scFifoIndex = 0;

    juce::dsp::FFT linFFT { linFftOrder };
    std::array<std::array<juce::dsp::Complex<float>, linFftSize>, 2> linKernelFreq {};
    std::array<std::array<float, linHopSize>, 2> linInBuf {}, linOutBuf {}, linOverlap {};
    std::array<juce::dsp::Complex<float>, linFftSize> linWorkIn {}, linWorkOut {};
    int linBufPos = 0;
    bool linHasMS = false;
    void updateLinearPhaseKernels();

    juce::dsp::FFT specFFT { specFftOrder };
    std::array<float, specFftSize> specHann {};
    std::array<std::array<float, specFftSize>, 2> specInRing {}, specOutAccum {};
    std::array<std::array<float, specFftSize / 2 + 1>, numBands> specEnv {};
    std::array<juce::dsp::Complex<float>, specFftSize> specWorkIn {}, specWorkOut {};
    int specWritePos = 0, specHopCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoboEQ4AudioProcessor)
};
