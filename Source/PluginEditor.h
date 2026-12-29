#pragma once
#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>

class LoboLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override;
};

class LoboEQ4AudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LoboEQ4AudioProcessorEditor(LoboEQ4AudioProcessor&);
    ~LoboEQ4AudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;
    void setBandPanelVisible(bool visible);
    void setAnalyzerMenuVisible(bool visible);
    void loadPreset(int index);
    void drawWolfLogo(juce::Graphics& g, juce::Rectangle<float> bounds);
    void drawGrid(juce::Graphics& g, juce::Rectangle<float> area);
    void drawSpectrum(juce::Graphics& g, juce::Rectangle<float> area);
    void drawEQCurves(juce::Graphics& g, juce::Rectangle<float> area);
    void drawNodeMiniPill(juce::Graphics& g, juce::Rectangle<float> area);
    void drawMeters(juce::Graphics& g, juce::Rectangle<float> area);
    void drawFloatingPill(juce::Graphics& g, juce::Rectangle<float> pill);
    int getPillCenterX() const;

    float freqToX(float freq, juce::Rectangle<float> area) const;
    float xToFreq(float x, juce::Rectangle<float> area) const;
    float dbToY(float db, juce::Rectangle<float> area) const;
    float yToDb(float y, juce::Rectangle<float> area) const;
    void selectBand(int band);

    LoboEQ4AudioProcessor& audioProcessor;
    LoboLookAndFeel loboLnf;
    int selectedBand = 0;
    int draggingBand = -1;
    bool showBandPanel = false;
    bool showDynSection = false;
    bool showAnalyzerMenu = false;
    bool showOutputKnob = false;
    bool showHelpOverlay = false;
    bool isSlotB = false;
    int currentPreset = 0;
    juce::ValueTree stateA, stateB;
    bool hasSignal = false;
    float meterL = 0.0f, meterR = 0.0f, displayMeterDb = -99.0f;
    int meterTextCounter = 0;

    bool specPre = true, specPost = true, specSC = false;
    juce::Rectangle<float> miniSoloRect, miniBypRect, miniDelRect, analyzerBtnRect, outputGainRect;
    juce::Rectangle<float> powerBtnRect;
    bool isMarqueeSelecting = false;
    juce::Point<float> marqueeStart;
    juce::Rectangle<float> marqueeRect;
    std::vector<int> multiSelectedBands;

    juce::TextButton abButton { "A/B" }, copyButton { "Copy" }, prevPresetBtn { "<" }, nextPresetBtn { ">" }, helpButton { "Help" };

    juce::dsp::FFT forwardFFT { LoboEQ4AudioProcessor::fftOrder };
    juce::dsp::FFT lowForwardFFT { LoboEQ4AudioProcessor::lowFftOrder };
    juce::dsp::WindowingFunction<float> lowWindow { size_t(LoboEQ4AudioProcessor::lowFftSize), juce::dsp::WindowingFunction<float>::hann };
    std::array<float, LoboEQ4AudioProcessor::lowFftSize / 2> lowScopeData {};
    juce::dsp::WindowingFunction<float> window { LoboEQ4AudioProcessor::fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, LoboEQ4AudioProcessor::fftSize * 2> fftWork {};
    std::array<float, LoboEQ4AudioProcessor::fftSize / 2> scopeData {}, preScopeData {}, scScopeData {};

    juce::Slider freqSlider, gainSlider, qSlider, dynSlider, atkSlider, relSlider, densitySlider, outputGainSlider;
    juce::Label freqLabel, gainLabel, qLabel, dynLabel, atkLabel, relLabel, densityLabel;
    juce::ComboBox typeBox, slopeBox, phaseBox;
    juce::ComboBox placementBox;
    juce::ToggleButton bypassButton { "BYP" }, scBandButton { "SC" };
    juce::TextButton deleteBandBtn { "X" }, soloBandBtn { "S" };
    juce::TextButton dynToggleBtn { "Dyn" };
    juce::TextButton splitBandBtn { "Split" };
    juce::TextButton specPreBtn { "Pre" }, specPostBtn { "Post" }, specSCBtn { "SC" };
    juce::ComboBox specRangeBox, specResBox, specSpeedBox;
    juce::Slider specTiltSlider;
    juce::Label specRangeLbl, specResLbl, specSpeedLbl, specTiltLbl;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> freqAtt, gainAtt, qAtt, dynAtt, atkAtt, relAtt, densityAtt, outputGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt, slopeAtt, phaseAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> placementAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt, scAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoboEQ4AudioProcessorEditor)
};