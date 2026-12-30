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

    const juce::String getName() const override { return "LOBO EQ+"; }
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

    struct SharedSpectrumHub
    {
        static constexpr int maxInstances = 16;
        static constexpr int numBins = 64;
        struct Slot
        {
            std::atomic<void*> owner { nullptr };
            std::atomic<double> lastSeenMs { 0.0 };
            std::array<std::atomic<float>, numBins> bins {};
        };
        std::array<Slot, maxInstances> slots {};
    };
    juce::SharedResourcePointer<SharedSpectrumHub> sharedSpectrum;

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;

    // Buffer circular para el analizador: el editor lee la ventana mas reciente en cada cuadro
    struct AnalyzerRing
    {
        static constexpr int size = 1 << 15;
        std::array<std::atomic<float>, size> data {};
        std::atomic<juce::uint32> written { 0 };
        void push(float x) noexcept
        {
            const auto w = written.load(std::memory_order_relaxed);
            data[w & (size - 1)].store(x, std::memory_order_relaxed);
            written.store(w + 1, std::memory_order_release);
        }
        void copyLatest(float* dst, int n) const noexcept
        {
            const auto start = written.load(std::memory_order_acquire) - juce::uint32(n);
            for (int i = 0; i < n; ++i)
                dst[i] = data[(start + juce::uint32(i)) & (size - 1)].load(std::memory_order_relaxed);
        }
    };
    AnalyzerRing preRing, postRing, scRing;

    std::atomic<float> outPeakL { 0.0f }, outPeakR { 0.0f };
    std::array<std::atomic<float>, numBands> currentDynOffsetDb {};
    std::array<std::array<std::atomic<float>, numSpecSlices>, numBands> currentSpecSliceDb {};
    std::atomic<int> soloBand { -1 };

    double getCurrentSampleRate() const { return currentSampleRate; }

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateFilters(const juce::AudioBuffer<float>& mainBus, const juce::AudioBuffer<float>* scBus);

    double currentSampleRate = 44100.0;
    double activeFilterSampleRate = 44100.0;
    juce::dsp::Oversampling<float> oversampler { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR };

    std::array<std::array<juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
        juce::dsp::IIR::Coefficients<float>>, maxStagesPerBand>, numBands> filters;
    std::array<juce::dsp::IIR::Filter<float>, numBands> detectorFilters;
    std::array<float, numBands> envState {};
    juce::AudioBuffer<float> detectorBuffer;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outGainSmoothed { 1.0f };
    float autoGainEnv = 1.0f;


    juce::dsp::FFT linFFT { linFftOrder };
    std::array<std::array<juce::dsp::Complex<float>, linFftSize>, 2> linKernelFreq {};
    std::array<std::array<float, linHopSize>, 2> linInBuf {}, linOutBuf {}, linOverlap {};
    std::array<juce::dsp::Complex<float>, linFftSize> linWorkIn {}, linWorkOut {};
    int linBufPos = 0;
    bool linHasMS = false;
    bool linKernelDirty = true;
    struct BandParamPtrs
    {
        std::atomic<float>* created = nullptr;
        std::atomic<float>* bypassed = nullptr;
        std::atomic<float>* sc = nullptr;
        std::atomic<float>* freq = nullptr;
        std::atomic<float>* gain = nullptr;
        std::atomic<float>* q = nullptr;
        std::atomic<float>* dyn = nullptr;
        std::atomic<float>* atk = nullptr;
        std::atomic<float>* rel = nullptr;
        std::atomic<float>* density = nullptr;
        std::atomic<float>* type = nullptr;
        std::atomic<float>* slope = nullptr;
        std::atomic<float>* placement = nullptr;
    };
    std::array<BandParamPtrs, numBands> bp {};
    std::atomic<float>* pGlobalBypass = nullptr;
    std::atomic<float>* pAutoGain = nullptr;
    std::atomic<float>* pOutGain = nullptr;
    std::atomic<float>* pPhaseMode = nullptr;
    struct BandSnap { float f=0, g=0, q=0, d=0; int t=0, s=0, pl=0; bool cr=false, by=false; };
    std::array<BandSnap, numBands> prevLinSnap {};
    void updateLinearPhaseKernels(bool force);

    juce::dsp::FFT specFFT { specFftOrder };
    std::array<float, specFftSize> specHann {};
    std::array<std::array<float, specFftSize>, 2> specInRing {}, specOutAccum {};
    std::array<std::array<float, specFftSize / 2 + 1>, numBands> specEnv {};
    std::array<juce::dsp::Complex<float>, specFftSize> specWorkIn {}, specWorkOut {};
    int specWritePos = 0, specHopCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoboEQ4AudioProcessor)
};
