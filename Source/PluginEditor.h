#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>
#include "PluginProcessor.h"

class LoboLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override;
};

class LoboEQ4AudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit LoboEQ4AudioProcessorEditor(LoboEQ4AudioProcessor&);
    ~LoboEQ4AudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    void timerCallback() override;
    void selectBand(int band);
    void setBandPanelVisible(bool visible);
    void loadPreset(int index);

    float freqToX(float freq, juce::Rectangle<float> area) const;
    float xToFreq(float x, juce::Rectangle<float> area) const;
    float dbToY(float db, juce::Rectangle<float> area) const;
    float yToDb(float y, juce::Rectangle<float> area) const;

    void drawGrid(juce::Graphics& g, juce::Rectangle<float> area);
    void drawSpectrum(juce::Graphics& g, juce::Rectangle<float> area);
    void drawEQCurves(juce::Graphics& g, juce::Rectangle<float> area);
    void drawNodeMiniPill(juce::Graphics& g, juce::Rectangle<float> area);
    void drawMeters(juce::Graphics& g, juce::Rectangle<float> area);

    LoboEQ4AudioProcessor& audioProcessor;
    LoboLookAndFeel lnf;

    juce::dsp::FFT forwardFFT { LoboEQ4AudioProcessor::fftOrder };
    juce::dsp::WindowingFunction<float> window { size_t(LoboEQ4AudioProcessor::fftSize), juce::dsp::WindowingFunction<float>::hann };
    std::array<float, LoboEQ4AudioProcessor::fftSize / 2> scopeData {}, preScopeData {}, scScopeData {};

    juce::dsp::FFT lowForwardFFT { LoboEQ4AudioProcessor::lowFftOrder };
    juce::dsp::WindowingFunction<float> lowWindow { size_t(LoboEQ4AudioProcessor::lowFftSize), juce::dsp::WindowingFunction<float>::hann };
    std::array<float, LoboEQ4AudioProcessor::lowFftSize / 2> lowScopeData {}, lowPreScopeData {};

    bool hasSignal = false;
    float meterL = 0.0f, meterR = 0.0f;
    float displayMeterDb = -99.0f;
    int meterTextCounter = 0;
    double lastTimerMs = 0.0;

    int selectedBand = 0;
    int draggingBand = -1;
    bool showBandPanel = false;
    bool showDynSection = false;
    bool abIsB = false;
    juce::ValueTree stateA, stateB;
    float viewRangeDb = 12.0f;

    bool specPre = true, specPost = true, specSC = false, specCollision = true;
    bool showAnalyzerPopup = false;

    std::array<juce::Colour, LoboEQ4AudioProcessor::numBands> bandColours;

    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" };
    juce::TextButton abButton { "A/B" }, copyButton { "Copy" };
    juce::TextButton prevPresetBtn { "<" }, nextPresetBtn { ">" }, sketchButton { "Sketch" }, helpButton { "Help" };
    juce::ComboBox presetBox, phaseBox;

    juce::ToggleButton autoGainBtn { "Auto" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> phaseAtt;

    juce::ComboBox specResBox, specSpeedBox, specRangeBox;
    juce::Slider specTiltSlider;
    juce::ToggleButton specPreBtn { "Pre" }, specPostBtn { "Post" }, specSCBtn { "SC" }, specColBtn { "Col" };

    juce::Slider freqSlider, gainSlider, qSlider, dynSlider, atkSlider, relSlider, densitySlider;
    juce::ComboBox typeBox, slopeBox, placementBox;
    juce::ToggleButton bypassButton { "BYP" }, scBandButton { "SC" };
    juce::TextButton soloBandBtn { "S" }, deleteBandBtn { "X" };
    juce::TextButton dynToggleBtn { "Dyn" };
    juce::TextButton splitBandBtn { "Split" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> freqAtt, gainAtt, qAtt, dynAtt, atkAtt, relAtt, densityAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt, slopeAtt, placementAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt, scBandAtt;

    juce::Rectangle<float> analyzerBtnRect, outGainRect, helpBtnRect, powerBtnRect, rangeBadgeRect;
    juce::Rectangle<float> miniSoloRect, miniBypRect, miniDelRect, bandPanelPillRect;

    bool isMarqueeSelecting = false;
    bool draggingOutGain = false;
    float outGainDragStartY = 0.0f, outGainDragStartDb = 0.0f;
    bool sketchMode = false, isSketching = false;
    std::vector<juce::Point<float>> sketchPoints;
    std::array<float, LoboEQ4AudioProcessor::SharedSpectrumHub::numBins> collisionBins {};
    juce::Point<float> marqueeStart;
    juce::Rectangle<float> marqueeRect;
    std::vector<int> multiSelectedBands;

    bool grabActive = false;
    float grabFreq = 0.0f, grabDb = -90.0f;
    juce::Point<float> lastMousePos { -1.0f, -1.0f };
    double hoverStartMs = 0.0;
    std::array<float, LoboEQ4AudioProcessor::fftSize / 2> grabScopeData {};
    std::array<float, LoboEQ4AudioProcessor::lowFftSize / 2> grabLowScopeData {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoboEQ4AudioProcessorEditor)
};
