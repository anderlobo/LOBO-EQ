#pragma once
#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>

class LoboEQ4AudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LoboEQ4AudioProcessorEditor(LoboEQ4AudioProcessor&);
    ~LoboEQ4AudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void drawWolfLogo(juce::Graphics& g, juce::Rectangle<float> bounds);
    void drawGrid(juce::Graphics& g, juce::Rectangle<float> area);
    void drawSpectrum(juce::Graphics& g, juce::Rectangle<float> area);
    void drawEQCurves(juce::Graphics& g, juce::Rectangle<float> area);
    void drawMeters(juce::Graphics& g, juce::Rectangle<float> area);

    float freqToX(float freq, juce::Rectangle<float> area) const;
    float xToFreq(float x, juce::Rectangle<float> area) const;
    float dbToY(float db, juce::Rectangle<float> area) const;
    float yToDb(float y, juce::Rectangle<float> area) const;
    void selectBand(int band);

    LoboEQ4AudioProcessor& audioProcessor;
    int selectedBand = 0;
    int draggingBand = -1;
    bool hasSignal = false;

    juce::dsp::FFT forwardFFT { LoboEQ4AudioProcessor::fftOrder };
    juce::dsp::WindowingFunction<float> window { LoboEQ4AudioProcessor::fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, LoboEQ4AudioProcessor::fftSize * 2> fftWork {};
    std::array<float, LoboEQ4AudioProcessor::fftSize / 2> scopeData {};

    juce::Slider freqSlider, gainSlider, qSlider;
    juce::Label freqLabel, gainLabel, qLabel;
    juce::ComboBox typeBox;
    juce::ToggleButton activeButton { "ON" };
    juce::TextButton prevBandBtn { "<" }, nextBandBtn { ">" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> freqAtt, gainAtt, qAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> activeAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoboEQ4AudioProcessorEditor)
};