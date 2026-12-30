#include "PluginEditor.h"
#include <cmath>

namespace
{
    const std::array<juce::Colour, 12> bandColours {
        juce::Colour(0xffeab308), juce::Colour(0xffc026d3), juce::Colour(0xff38bdf8), juce::Colour(0xff10b981),
        juce::Colour(0xfff97316), juce::Colour(0xffec4899), juce::Colour(0xff6366f1), juce::Colour(0xff14b8a6),
        juce::Colour(0xfffacc15), juce::Colour(0xffa855f7), juce::Colour(0xff0ea5e9), juce::Colour(0xff22c55e)
    };
    const std::array<const char*, 5> presetNames {
        "Presets", "Vocal Clarity", "Warm Master", "Sub Cut & Air", "De-Harsh"
    };
}

void LoboLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                       juce::Slider& slider)
{
    auto bounds = juce::Rectangle<float>(float(x), float(y), float(width), float(height)).reduced(6.0f);
    float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) / 2.0f;
    auto centre = bounds.getCentre();
    float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    juce::Path bgArc;
    bgArc.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(juce::Colour(0xff2a2d38));
    g.strokePath(bgArc, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path valArc;
    float startA = (slider.getMinimum() < 0.0) ? (rotaryStartAngle + rotaryEndAngle) * 0.5f : rotaryStartAngle;
    if (std::abs(angle - startA) > 0.01f)
        valArc.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, juce::jmin(startA, angle), juce::jmax(startA, angle), true);
    g.setColour(slider.findColour(juce::Slider::rotarySliderFillColourId));
    g.strokePath(valArc, juce::PathStrokeType(2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    float innerR = radius - 5.0f;
    juce::ColourGradient grad(juce::Colour(0xff2d303b), centre.x, centre.y - innerR,
                              juce::Colour(0xff181a20), centre.x, centre.y + innerR, false);
    g.setGradientFill(grad);
    g.fillEllipse(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f);

    g.setColour(juce::Colours::white.withAlpha(0.12f));
    g.drawEllipse(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f, 1.0f);

    juce::Path p;
    p.addRoundedRectangle(-1.2f, -innerR + 2.0f, 2.4f, innerR * 0.45f, 1.0f);
    p.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
    g.setColour(juce::Colours::white.withAlpha(0.9f));
    g.fillPath(p);
}

LoboEQ4AudioProcessorEditor::LoboEQ4AudioProcessorEditor(LoboEQ4AudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setLookAndFeel(&loboLnf);
    setResizable(true, true);
    setResizeLimits(820, 500, 1600, 1000);
    setSize(1060, 640);

    stateA = audioProcessor.apvts.copyState();
    stateB = audioProcessor.apvts.copyState();

    auto setupTopBtn = [this](juce::TextButton& b)
    {
        b.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff232630));
        b.setColour(juce::TextButton::textColourOffId, juce::Colours::white.withAlpha(0.85f));
        addAndMakeVisible(b);
    };
    setupTopBtn(abButton);
    setupTopBtn(copyButton);
    setupTopBtn(prevPresetBtn);
    setupTopBtn(nextPresetBtn);
    setupTopBtn(helpButton);

    abButton.onClick = [this]
    {
        if (isSlotB) { stateB = audioProcessor.apvts.copyState(); audioProcessor.apvts.replaceState(stateA); }
        else         { stateA = audioProcessor.apvts.copyState(); audioProcessor.apvts.replaceState(stateB); }
        isSlotB = !isSlotB;
        abButton.setButtonText(isSlotB ? "B" : "A");
        repaint();
    };
    copyButton.onClick = [this]
    {
        if (isSlotB) stateA = audioProcessor.apvts.copyState();
        else         stateB = audioProcessor.apvts.copyState();
    };
    prevPresetBtn.onClick = [this] { loadPreset((currentPreset + 4) % 5); };
    nextPresetBtn.onClick = [this] { loadPreset((currentPreset + 1) % 5); };
    helpButton.onClick    = [this] { showHelpOverlay = !showHelpOverlay; repaint(); };

    auto setupKnob = [](juce::Slider& s, juce::Label& l, const juce::String& text, const juce::String& suffix)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 52, 14);
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white.withAlpha(0.85f));
        s.setTextValueSuffix(suffix);
        s.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffeab308));
        l.setText(text, juce::dontSendNotification);
        l.setJustificationType(juce::Justification::centred);
        l.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        l.setColour(juce::Label::textColourId, juce::Colour(0xff9ca3af));
    };

    setupKnob(freqSlider, freqLabel, "FREQ", " Hz");
    setupKnob(gainSlider, gainLabel, "GAIN", " dB");
    setupKnob(qSlider, qLabel, "Q", "");
    setupKnob(dynSlider, dynLabel, "DYN", " dB");
    setupKnob(atkSlider, atkLabel, "ATK", " ms");
    setupKnob(relSlider, relLabel, "REL", " ms");
    setupKnob(densitySlider, densityLabel, "DENSITY", "%");

    gainSlider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffef4444));
    qSlider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff6b7280));
    dynSlider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff38bdf8));
    atkSlider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff38bdf8));
    relSlider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff38bdf8));
    densitySlider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff38bdf8));

    addAndMakeVisible(freqSlider); addAndMakeVisible(freqLabel);
    addAndMakeVisible(gainSlider); addAndMakeVisible(gainLabel);
    addAndMakeVisible(qSlider);    addAndMakeVisible(qLabel);
    addAndMakeVisible(dynSlider);  addAndMakeVisible(dynLabel);
    addAndMakeVisible(atkSlider);  addAndMakeVisible(atkLabel);
    addAndMakeVisible(relSlider);  addAndMakeVisible(relLabel);
    addAndMakeVisible(densitySlider); addAndMakeVisible(densityLabel);

    outputGainSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    outputGainSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 14);
    outputGainSlider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    outputGainSlider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffeab308));
    outputGainSlider.setTextValueSuffix(" dB");
    addChildComponent(outputGainSlider);
    outputGainAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "output_gain", outputGainSlider);

    typeBox.addItemList({ "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut" }, 1);
    typeBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff232630));
    typeBox.setColour(juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha(0.1f));
    addAndMakeVisible(typeBox);
    placementBox.addItemList({ "Stereo", "Mid", "Side", "Left", "Right" }, 1);
    placementBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff232630));
    placementBox.setColour(juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha(0.1f));
    addAndMakeVisible(placementBox);
    slopeBox.addItemList({ "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct", "72 dB/oct", "96 dB/oct" }, 1);
    slopeBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff232630));
    slopeBox.setColour(juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha(0.1f));
    addAndMakeVisible(slopeBox);

    phaseBox.addItemList({ "Zero Latency", "Natural Phase", "Linear Phase" }, 1);
    phaseBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff1b1d24));
    phaseBox.setColour(juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha(0.1f));
    addAndMakeVisible(phaseBox);
    phaseAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.apvts, "phase_mode", phaseBox);

    addAndMakeVisible(bypassButton);
    addAndMakeVisible(scBandButton);
    addAndMakeVisible(deleteBandBtn);
    addAndMakeVisible(soloBandBtn);

    dynToggleBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff232630));
    dynToggleBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xff38bdf8));
    dynToggleBtn.onClick = [this]
    {
        showDynSection = !showDynSection;
        setBandPanelVisible(showBandPanel);
        resized();
        repaint();
    };
    addAndMakeVisible(dynToggleBtn);
    splitBandBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff232630));
    splitBandBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white.withAlpha(0.85f));
    splitBandBtn.onClick = [this]
    {
        auto srcP = "band" + juce::String(selectedBand) + "_";
        if (auto* p = audioProcessor.apvts.getParameter(srcP + "placement")) p->setValueNotifyingHost(p->convertTo0to1(1.0f)); // Mid
        for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
        {
            auto dstP = "band" + juce::String(b) + "_";
            if (audioProcessor.apvts.getRawParameterValue(dstP + "created")->load() < 0.5f)
            {
                for (auto* key : { "freq", "gain", "q", "type", "slope", "dyn", "atk", "rel", "density" })
                    if (auto* dp = audioProcessor.apvts.getParameter(dstP + key))
                        dp->setValueNotifyingHost(audioProcessor.apvts.getParameter(srcP + key)->getValue());
                if (auto* dp = audioProcessor.apvts.getParameter(dstP + "placement")) dp->setValueNotifyingHost(dp->convertTo0to1(2.0f)); // Side
                if (auto* dp = audioProcessor.apvts.getParameter(dstP + "bypassed"))  dp->setValueNotifyingHost(0.0f);
                if (auto* dp = audioProcessor.apvts.getParameter(dstP + "created"))   dp->setValueNotifyingHost(1.0f);
                break;
            }
        }
        repaint();
    };
    addAndMakeVisible(splitBandBtn);
    auto setupSpecBtn = [this](juce::TextButton& b, bool& state)
    {
        b.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff232630));
        b.setColour(juce::TextButton::textColourOffId, juce::Colours::white.withAlpha(0.85f));
        b.onClick = [this, &state] { state = !state; repaint(); };
        addChildComponent(b);
    };
    setupSpecBtn(specPreBtn, specPre);
    setupSpecBtn(specPostBtn, specPost);
    setupSpecBtn(specSCBtn, specSC);

    auto setupSpecLbl = [this](juce::Label& l, const juce::String& txt)
    {
        l.setText(txt, juce::dontSendNotification);
        l.setColour(juce::Label::textColourId, juce::Colour(0xff9ca3af));
        l.setFont(juce::FontOptions(11.5f));
        addChildComponent(l);
    };
    setupSpecLbl(specRangeLbl, "Range:");
    setupSpecLbl(specResLbl,   "Resolution:");
    setupSpecLbl(specSpeedLbl, "Speed:");
    setupSpecLbl(specTiltLbl,  "Tilt:");

    specRangeBox.addItemList({ "60 dB", "90 dB", "120 dB" }, 1);
    specRangeBox.setSelectedId(2, juce::dontSendNotification);
    specRangeBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff232630));
    addChildComponent(specRangeBox);

    specResBox.addItemList({ "Low", "Medium", "High", "Maximum" }, 1);
    specResBox.setSelectedId(4, juce::dontSendNotification);
    specResBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff232630));
    addChildComponent(specResBox);

    specSpeedBox.addItemList({ "Low", "Medium", "High" }, 1);
    specSpeedBox.setSelectedId(2, juce::dontSendNotification);
    specSpeedBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff232630));
    addChildComponent(specSpeedBox);

    specTiltSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    specTiltSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 18);
    specTiltSlider.setRange(-6.0, 6.0, 0.5);
    specTiltSlider.setValue(0.0, juce::dontSendNotification);
    specTiltSlider.setTextValueSuffix(" dB/oct");
    specTiltSlider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addChildComponent(specTiltSlider);

    deleteBandBtn.onClick = [this]
    {
        auto prefix = "band" + juce::String(selectedBand) + "_";
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "created"))  p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "bypassed")) p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "sc"))       p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "gain"))     p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "q"))        p->setValueNotifyingHost(p->convertTo0to1(0.75f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "dyn"))      p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "atk"))      p->setValueNotifyingHost(p->convertTo0to1(5.0f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "rel"))      p->setValueNotifyingHost(p->convertTo0to1(80.0f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "density"))  p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "type"))     p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "slope"))    p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "placement")) p->setValueNotifyingHost(0.0f);
        if (audioProcessor.soloBand.load() == selectedBand)
            audioProcessor.soloBand.store(-1);
        setBandPanelVisible(false);
        repaint();
    };

    soloBandBtn.onClick = [this]
    {
        int cur = audioProcessor.soloBand.load();
        audioProcessor.soloBand.store(cur == selectedBand ? -1 : selectedBand);
        repaint();
    };

    selectBand(0);
    setBandPanelVisible(false);
    setAnalyzerMenuVisible(false);
    startTimerHz(60);
}

LoboEQ4AudioProcessorEditor::~LoboEQ4AudioProcessorEditor()
{
    audioProcessor.soloBand.store(-1);
    setLookAndFeel(nullptr);
}

void LoboEQ4AudioProcessorEditor::loadPreset(int index)
{
    currentPreset = index;
    for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
    {
        auto prefix = "band" + juce::String(b) + "_";
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "created"))  p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "bypassed")) p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "dyn"))      p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "density"))  p->setValueNotifyingHost(0.0f);
    }

    auto setBand = [&](int b, float freq, float gain, float q, int type, float dyn = 0.0f, float density = 0.0f)
    {
        auto prefix = "band" + juce::String(b) + "_";
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "freq"))    p->setValueNotifyingHost(p->convertTo0to1(freq));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "gain"))    p->setValueNotifyingHost(p->convertTo0to1(gain));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "q"))       p->setValueNotifyingHost(p->convertTo0to1(q));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "type"))    p->setValueNotifyingHost(p->convertTo0to1(float(type)));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "dyn"))     p->setValueNotifyingHost(p->convertTo0to1(dyn));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "density")) p->setValueNotifyingHost(p->convertTo0to1(density));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "placement")) p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "dyn"))       p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "slope"))     p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "created")) p->setValueNotifyingHost(1.0f);
    };

    if (index == 1)
    {
        setBand(0, 90.0f, 0.0f, 0.75f, 3);
        setBand(1, 260.0f, -2.5f, 1.4f, 0, -2.0f, 35.0f);
        setBand(2, 3200.0f, 2.0f, 1.1f, 0);
        setBand(3, 10000.0f, 2.5f, 0.7f, 2);
    }
    else if (index == 2)
    {
        setBand(0, 30.0f, 0.0f, 0.75f, 3);
        setBand(1, 110.0f, 1.5f, 0.7f, 1);
        setBand(2, 3500.0f, -1.2f, 1.2f, 0, -1.5f, 40.0f);
        setBand(3, 12000.0f, 1.5f, 0.7f, 2);
    }
    else if (index == 3)
    {
        setBand(0, 35.0f, 0.0f, 0.75f, 3);
        setBand(1, 14000.0f, 3.0f, 0.7f, 2);
    }
    else if (index == 4)
    {
        setBand(0, 2800.0f, -1.0f, 2.2f, 0, -5.0f, 80.0f);
        setBand(1, 5500.0f, -1.0f, 2.5f, 0, -5.0f, 80.0f);
    }

    setBandPanelVisible(false);
    repaint();
}

void LoboEQ4AudioProcessorEditor::setBandPanelVisible(bool visible)
{
    showBandPanel = visible;
    freqSlider.setVisible(visible); freqLabel.setVisible(visible);
    gainSlider.setVisible(visible); gainLabel.setVisible(visible);
    qSlider.setVisible(visible);    qLabel.setVisible(visible);

    bool dynVis = visible && showDynSection;
    dynSlider.setVisible(dynVis);  dynLabel.setVisible(dynVis);
    atkSlider.setVisible(dynVis);  atkLabel.setVisible(dynVis);
    relSlider.setVisible(dynVis);  relLabel.setVisible(dynVis);
    densitySlider.setVisible(dynVis); densityLabel.setVisible(dynVis);
    dynToggleBtn.setVisible(visible);

    typeBox.setVisible(visible);
    slopeBox.setVisible(visible);
    placementBox.setVisible(visible);
    splitBandBtn.setVisible(visible);
    bypassButton.setVisible(visible);
    scBandButton.setVisible(visible);
    deleteBandBtn.setVisible(visible);
    soloBandBtn.setVisible(visible);
}

void LoboEQ4AudioProcessorEditor::setAnalyzerMenuVisible(bool visible)
{
    showAnalyzerMenu = visible;
    specPreBtn.setVisible(visible);  specPostBtn.setVisible(visible); specSCBtn.setVisible(visible);
    specRangeBox.setVisible(visible); specResBox.setVisible(visible); specSpeedBox.setVisible(visible);
    specTiltSlider.setVisible(visible);
    specRangeLbl.setVisible(visible); specResLbl.setVisible(visible); specSpeedLbl.setVisible(visible); specTiltLbl.setVisible(visible);
}

void LoboEQ4AudioProcessorEditor::selectBand(int band)
{
    selectedBand = juce::jlimit(0, LoboEQ4AudioProcessor::numBands - 1, band);
    auto prefix = "band" + juce::String(selectedBand) + "_";

    freqAtt.reset(); gainAtt.reset(); qAtt.reset(); dynAtt.reset(); atkAtt.reset(); relAtt.reset(); densityAtt.reset();
    typeAtt.reset(); slopeAtt.reset(); placementAtt.reset(); bypassAtt.reset(); scAtt.reset();

    freqAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "freq", freqSlider);
    gainAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "gain", gainSlider);
    qAtt       = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "q", qSlider);
    dynAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "dyn", dynSlider);
    atkAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "atk", atkSlider);
    relAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "rel", relSlider);
    densityAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "density", densitySlider);
    typeAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.apvts, prefix + "type", typeBox);
    slopeAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.apvts, prefix + "slope", slopeBox);
    placementAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.apvts, prefix + "placement", placementBox);
    bypassAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts, prefix + "bypassed", bypassButton);
    scAtt      = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts, prefix + "sc", scBandButton);

    freqSlider.setColour(juce::Slider::rotarySliderFillColourId, bandColours[selectedBand]);
    resized();
    repaint();
}

void LoboEQ4AudioProcessorEditor::timerCallback()
{
    float rawL = juce::jlimit(0.0f, 1.5f, audioProcessor.outPeakL.load());
    float rawR = juce::jlimit(0.0f, 1.5f, audioProcessor.outPeakR.load());
    meterL = (rawL > meterL) ? rawL : meterL * 0.965f;
    meterR = (rawR > meterR) ? rawR : meterR * 0.965f;

    if (++meterTextCounter >= 6)
    {
        meterTextCounter = 0;
        displayMeterDb = juce::Decibels::gainToDecibels(juce::jmax(meterL, meterR), -99.0f);
    }

    int rangeId = specRangeBox.getSelectedId();
    float floorDb = (rangeId == 1) ? -60.0f : -120.0f;
    int speedId = specSpeedBox.getSelectedId();
    float decay = (speedId == 1) ? 0.96f : (speedId == 3 ? 0.72f : 0.86f);

    auto processFFT = [&](std::array<float, LoboEQ4AudioProcessor::fftSize>& src,
                          std::array<float, LoboEQ4AudioProcessor::fftSize / 2>& dst)
    {
        std::fill(fftWork.begin(), fftWork.end(), 0.0f);
        std::copy(src.begin(), src.end(), fftWork.begin());
        window.multiplyWithWindowingTable(fftWork.data(), LoboEQ4AudioProcessor::fftSize);
        forwardFFT.performFrequencyOnlyForwardTransform(fftWork.data());

        float maxVal = 0.0f;
        for (size_t i = 0; i < dst.size(); ++i)
        {
            float db = juce::Decibels::gainToDecibels(fftWork[i] * 2.0f / float(LoboEQ4AudioProcessor::fftSize), floorDb);
            float norm = juce::jlimit(0.0f, 1.0f, juce::jmap(db, floorDb, 0.0f, 0.0f, 1.0f));
            dst[i] = (norm > dst[i]) ? (dst[i] * 0.25f + norm * 0.75f) : (dst[i] * decay);
            maxVal = juce::jmax(maxVal, dst[i]);
        }
        return maxVal > 0.005f;
    };

    if (audioProcessor.nextPreFFTBlockReady.load())
    {
        if (processFFT(audioProcessor.preFftData, preScopeData)) hasSignal = true;
        audioProcessor.nextPreFFTBlockReady.store(false);
    }
    if (audioProcessor.nextSCFFTBlockReady.load())
    {
        if (processFFT(audioProcessor.scFftData, scScopeData)) hasSignal = true;
        audioProcessor.nextSCFFTBlockReady.store(false);
    }
    if (audioProcessor.nextFFTBlockReady.load())
    {
        hasSignal = processFFT(audioProcessor.fftData, scopeData);
        audioProcessor.nextFFTBlockReady.store(false);
    }
    if (audioProcessor.nextLowFFTBlockReady.load())
    {
        std::array<float, LoboEQ4AudioProcessor::lowFftSize * 2> lowWork {};
        std::copy(audioProcessor.lowFftData.begin(), audioProcessor.lowFftData.begin() + LoboEQ4AudioProcessor::lowFftSize, lowWork.begin());
        audioProcessor.nextLowFFTBlockReady.store(false);
        lowWindow.multiplyWithWindowingTable(lowWork.data(), size_t(LoboEQ4AudioProcessor::lowFftSize));
        lowForwardFFT.performFrequencyOnlyForwardTransform(lowWork.data());
        for (int i = 0; i < LoboEQ4AudioProcessor::lowFftSize / 2; ++i)
        {
            float db = juce::Decibels::gainToDecibels(lowWork[size_t(i)] * 2.0f / float(LoboEQ4AudioProcessor::lowFftSize), floorDb);
            float norm = juce::jlimit(0.0f, 1.0f, juce::jmap(db, floorDb, 0.0f, 0.0f, 1.0f));
            lowScopeData[size_t(i)] = (norm > lowScopeData[size_t(i)]) ? (lowScopeData[size_t(i)] * 0.25f + norm * 0.75f) : (lowScopeData[size_t(i)] * decay);
        }
    }
    repaint();
}

float LoboEQ4AudioProcessorEditor::freqToX(float freq, juce::Rectangle<float> area) const
{
    float norm = (std::log10(juce::jlimit(10.0f, 20000.0f, freq)) - std::log10(10.0f)) / (std::log10(20000.0f) - std::log10(10.0f));
    return area.getX() + norm * area.getWidth();
}

float LoboEQ4AudioProcessorEditor::xToFreq(float x, juce::Rectangle<float> area) const
{
    float norm = juce::jlimit(0.0f, 1.0f, (x - area.getX()) / area.getWidth());
    return 10.0f * std::pow(2000.0f, norm);
}

float LoboEQ4AudioProcessorEditor::dbToY(float db, juce::Rectangle<float> area) const
{
    return juce::jmap(juce::jlimit(-15.0f, 15.0f, db), 15.0f, -15.0f, area.getY(), area.getBottom());
}

float LoboEQ4AudioProcessorEditor::yToDb(float y, juce::Rectangle<float> area) const
{
    return juce::jmap(juce::jlimit(area.getY(), area.getBottom(), y), area.getY(), area.getBottom(), 15.0f, -15.0f);
}

void LoboEQ4AudioProcessorEditor::drawWolfLogo(juce::Graphics& g, juce::Rectangle<float> b)
{
    juce::Path p;
    p.startNewSubPath(b.getCentreX(), b.getBottom());
    p.lineTo(b.getX() + 4, b.getCentreY());
    p.lineTo(b.getX() + 2, b.getY() + 2);
    p.lineTo(b.getCentreX() - 4, b.getY() + 8);
    p.lineTo(b.getCentreX() + 4, b.getY() + 8);
    p.lineTo(b.getRight() - 2, b.getY() + 2);
    p.lineTo(b.getRight() - 4, b.getCentreY());
    p.closeSubPath();
    g.setColour(juce::Colours::white.withAlpha(0.9f));
    g.strokePath(p, juce::PathStrokeType(1.3f));
}

void LoboEQ4AudioProcessorEditor::drawGrid(juce::Graphics& g, juce::Rectangle<float> area)
{
    const std::array<float, 11> freqs { 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    const std::array<const char*, 11> labels { "10", "20", "50", "100", "200", "500", "1k", "2k", "5k", "10k", "20k" };

    g.setFont(juce::FontOptions(11.0f));
    for (size_t i = 0; i < freqs.size(); ++i)
    {
        float x = freqToX(freqs[i], area);
        g.setColour(juce::Colours::white.withAlpha(0.05f));
        g.drawVerticalLine(int(x), area.getY(), area.getBottom());
        g.setColour(juce::Colour(0xff9ca3af));
        g.drawText(labels[i], i == 0 ? int(x + 2) : int(x - 16), int(area.getBottom() - 50), 32, 16,
                   i == 0 ? juce::Justification::left : juce::Justification::centred);
    }

    for (int db = -12; db <= 12; db += 3)
    {
        float y = dbToY(float(db), area);
        g.setColour(db == 0 ? juce::Colour(0xffeab308).withAlpha(0.75f) : juce::Colours::white.withAlpha(0.05f));
        g.drawHorizontalLine(int(y), area.getX(), area.getRight());
        if (db != 0)
        {
            g.setColour(juce::Colour(0xffeab308).withAlpha(0.8f));
            g.drawText((db > 0 ? "+" : "") + juce::String(db), int(area.getRight() - 62), int(y - 8), 28, 16, juce::Justification::right);
        }
    }
}

void LoboEQ4AudioProcessorEditor::drawSpectrum(juce::Graphics& g, juce::Rectangle<float> area)
{
    if (!hasSignal || audioProcessor.globalBypass.load() || (!specPre && !specPost && !specSC)) return;

    float tilt = float(specTiltSlider.getValue());
    double sr = audioProcessor.getCurrentSampleRate();
    float stepPx = (specResBox.getSelectedId() == 1) ? 5.0f : (specResBox.getSelectedId() == 2 ? 3.5f : 2.0f);

    auto sampleSmooth = [&](const std::array<float, LoboEQ4AudioProcessor::fftSize / 2>& data, float freq)
    {
        if (&data == &scopeData && freq < 600.0f)
        {
            float binF = freq * float(LoboEQ4AudioProcessor::lowFftSize) / float(sr);
            int b0 = juce::jlimit(0, int(lowScopeData.size()) - 2, int(binF));
            float frac = binF - float(b0);
            return lowScopeData[size_t(b0)] * (1.0f - frac) + lowScopeData[size_t(b0 + 1)] * frac;
        }
        float exactBin = freq * float(LoboEQ4AudioProcessor::fftSize) / float(sr);
        int b0 = juce::jlimit(1, int(data.size()) - 2, int(exactBin));
        float frac = exactBin - float(b0);
        return data[size_t(b0)] * (1.0f - frac) + data[size_t(b0 + 1)] * frac;
    };

    auto buildAndDraw = [&](const std::array<float, LoboEQ4AudioProcessor::fftSize / 2>& data,
                            juce::Colour fillCol, juce::Colour strokeCol)
    {
        std::vector<juce::Point<float>> pts;
        for (float px = 0.0f; px <= area.getWidth(); px += 1.5f)
        {
            float freq = xToFreq(area.getX() + px, area);
            float v = 0.0f;
            if (&data == &scopeData && freq < 600.0f)
                v = sampleSmooth(data, freq);
            else
            {
                float f0 = xToFreq(area.getX() + px - 0.75f, area), f1 = xToFreq(area.getX() + px + 0.75f, area);
                int b0 = juce::jlimit(1, int(data.size()) - 1, int(f0 * float(LoboEQ4AudioProcessor::fftSize) / float(sr)));
                int b1 = juce::jlimit(b0, int(data.size()) - 1, int(f1 * float(LoboEQ4AudioProcessor::fftSize) / float(sr)));
                for (int b = b0; b <= b1; ++b) v = juce::jmax(v, data[size_t(b)]);
            }
            float tiltOffset = (tilt * std::log2(freq / 1000.0f)) / 90.0f;
            float val = juce::jlimit(0.0f, 1.0f, v + tiltOffset);
            pts.push_back({ area.getX() + px, juce::jmap(val, 0.0f, 1.0f, area.getBottom(), area.getY()) });
        }
        if (pts.size() < 3) return;

        juce::Path fillP, strokeP;
        fillP.startNewSubPath(area.getX(), area.getBottom());
        fillP.lineTo(pts[0]);
        strokeP.startNewSubPath(pts[0]);
        for (size_t i = 1; i + 1 < pts.size(); ++i)
        {
            auto mid = (pts[i] + pts[i + 1]) * 0.5f;
            fillP.quadraticTo(pts[i], mid);
            strokeP.quadraticTo(pts[i], mid);
        }
        fillP.lineTo(pts.back());
        strokeP.lineTo(pts.back());
        fillP.lineTo(area.getRight(), area.getBottom());
        fillP.closeSubPath();

        g.setColour(fillCol);
        g.fillPath(fillP);
        g.setColour(strokeCol);
        g.strokePath(strokeP, juce::PathStrokeType(1.0f));
    };

    if (specPre)  buildAndDraw(preScopeData, juce::Colours::white.withAlpha(0.03f), juce::Colours::white.withAlpha(0.16f));
  if (specPost) buildAndDraw(scopeData,    juce::Colours::white.withAlpha(0.07f), juce::Colours::white.withAlpha(0.45f));
    if (specSC)   buildAndDraw(scScopeData,  juce::Colour(0xff38bdf8).withAlpha(0.04f), juce::Colour(0xff38bdf8).withAlpha(0.40f));
}

void LoboEQ4AudioProcessorEditor::drawEQCurves(juce::Graphics& g, juce::Rectangle<float> area)
{
    float zeroY = dbToY(0.0f, area);
    double sr = audioProcessor.getCurrentSampleRate();
    int numPts = int(area.getWidth()) / 3 + 1;
    std::vector<float> totalDb(size_t(numPts), 0.0f);
    bool anyActive = false;

    int solo = audioProcessor.soloBand.load();
    if (solo >= 0 && solo < LoboEQ4AudioProcessor::numBands)
    {
        auto prefix = "band" + juce::String(solo) + "_";
        float sFreq = audioProcessor.apvts.getRawParameterValue(prefix + "freq")->load();
        float sQ = juce::jmax(0.1f, audioProcessor.apvts.getRawParameterValue(prefix + "q")->load());
        float fLow = sFreq / std::pow(2.0f, 0.5f / sQ);
        float fHigh = sFreq * std::pow(2.0f, 0.5f / sQ);
        float x1 = juce::jmax(area.getX(), freqToX(fLow, area));
        float x2 = juce::jmin(area.getRight(), freqToX(fHigh, area));
        g.setColour(bandColours[solo].withAlpha(0.14f));
        g.fillRect(x1, area.getY(), x2 - x1, area.getHeight());
    }

    for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
    {
        auto prefix = "band" + juce::String(b) + "_";
        bool created = audioProcessor.apvts.getRawParameterValue(prefix + "created")->load() > 0.5f;
        if (!created) continue;

        bool bypassed = audioProcessor.apvts.getRawParameterValue(prefix + "bypassed")->load() > 0.5f;
        float freq = audioProcessor.apvts.getRawParameterValue(prefix + "freq")->load();
        float safeFreq = juce::jmin(freq, float(sr) * 0.45f);
        float gain = audioProcessor.apvts.getRawParameterValue(prefix + "gain")->load();
        float q = audioProcessor.apvts.getRawParameterValue(prefix + "q")->load();
        float dynOffset = audioProcessor.currentDynOffsetDb[b].load();
        int type = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "type")->load());
        int slopeIdx = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "slope")->load());
        int numStages = LoboEQ4AudioProcessor::slopeIndexToStages(slopeIdx);

        float staticGainLin = juce::Decibels::decibelsToGain(gain / float(numStages));
        float totalBandGain = bypassed ? gain : juce::jlimit(-24.0f, 24.0f, gain + dynOffset);
        float stageGainLin  = juce::Decibels::decibelsToGain(totalBandGain / float(numStages));
        float cutQ = (numStages > 1) ? 0.7071f : q;
        float bellQ = (type == 0 && numStages > 1) ? juce::jmax(0.1f, q / std::pow(float(numStages), 0.35f)) : q;
        auto makeCoeffs = [&](float gLin) -> juce::dsp::IIR::Coefficients<float>::Ptr
        {
            switch (type)
            {
                case 1: return juce::dsp::IIR::Coefficients<float>::makeLowShelf(sr, safeFreq, q, gLin);
                case 2: return juce::dsp::IIR::Coefficients<float>::makeHighShelf(sr, safeFreq, q, gLin);
                case 3: return juce::dsp::IIR::Coefficients<float>::makeHighPass(sr, safeFreq, cutQ);
                case 4: return juce::dsp::IIR::Coefficients<float>::makeLowPass(sr, safeFreq, cutQ);
                default: return juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, safeFreq, bellQ, gLin);
            }
        };

        auto staticCoeffs = makeCoeffs(staticGainLin);
        auto dynCoeffs    = makeCoeffs(stageGainLin);

        juce::Path curve, fill, dynShadow;
        fill.startNewSubPath(area.getX(), zeroY);
        std::vector<float> staticYs(size_t(numPts), 0.0f);
        std::vector<float> dynYs(size_t(numPts), 0.0f);

        for (int idx = 0; idx < numPts; ++idx)
        {
            float px = float(idx * 3);
            float f = xToFreq(area.getX() + px, area);
            double magS = std::pow(staticCoeffs->getMagnitudeForFrequency(f, sr), double(numStages));
            double magD = std::pow(dynCoeffs->getMagnitudeForFrequency(f, sr), double(numStages));
            if (type == 3 || type == 4)
            {
                magS = 1.0;
                for (int s = 0; s < numStages; ++s)
                {
                    float bwQ = (s == 0 && numStages == 1) ? q : 0.5f / std::cos((2.0f * float(s) + 1.0f) * juce::MathConstants<float>::pi / (4.0f * float(numStages)));
                    auto c = (type == 3)
                        ? juce::dsp::IIR::Coefficients<float>::makeHighPass(sr, safeFreq, bwQ)
                        : juce::dsp::IIR::Coefficients<float>::makeLowPass(sr, safeFreq, bwQ);
                    magS *= c->getMagnitudeForFrequency(f, sr);
                }
                magD = magS;
            }
            if (type == 0 && numStages > 1)
            {
                float ratio = juce::jmax(f / safeFreq, safeFreq / f);
                float bw = 1.0f / (2.0f * q);
                float roll = 1.0f / (1.0f + std::pow(std::log2(ratio) / bw, float(numStages * 2)));
                magS = juce::Decibels::decibelsToGain(gain * roll);
                magD = juce::Decibels::decibelsToGain(totalBandGain * roll);
            }
            float dbS = juce::Decibels::gainToDecibels(float(magS), -15.0f);
            float dbD = juce::Decibels::gainToDecibels(float(magD), -15.0f);

            if (!bypassed)
            {
                totalDb[size_t(idx)] += dbD;
                anyActive = true;
            }
            staticYs[size_t(idx)] = dbToY(dbS, area);
            dynYs[size_t(idx)]    = dbToY(dbD, area);

            if (idx == 0) curve.startNewSubPath(area.getX() + px, staticYs[0]);
            else          curve.lineTo(area.getX() + px, staticYs[size_t(idx)]);
            fill.lineTo(area.getX() + px, staticYs[size_t(idx)]);
        }
        fill.lineTo(area.getRight(), zeroY);
        fill.closeSubPath();

        int place = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "placement")->load());
        juce::Colour placeCol = (place == 1) ? juce::Colour(0xffeab308) : (place == 2) ? juce::Colour(0xff38bdf8)
                              : (place == 3) ? juce::Colour(0xff22c55e) : (place == 4) ? juce::Colour(0xfff43f5e) : bandColours[b];
        auto col = bypassed ? juce::Colour(0xff6b7280) : placeCol;
        if (type != 3 && type != 4)
        {
            g.setColour(col.withAlpha(bypassed ? 0.06f : 0.18f));
            g.fillPath(fill);

            if (!bypassed && std::abs(dynOffset) > 0.05f)
            {
                dynShadow.startNewSubPath(area.getX(), staticYs[0]);
                for (int idx = 1; idx < numPts; ++idx)
                    dynShadow.lineTo(area.getX() + float(idx * 3), staticYs[size_t(idx)]);
                for (int idx = numPts - 1; idx >= 0; --idx)
                    dynShadow.lineTo(area.getX() + float(idx * 3), dynYs[size_t(idx)]);
                dynShadow.closeSubPath();

                g.setColour(juce::Colour(0xff38bdf8).withAlpha(0.28f));
                g.fillPath(dynShadow);

                float density = audioProcessor.apvts.getRawParameterValue(prefix + "density")->load();
                if (density > 5.0f)
                {
                    juce::Path specLine;
                    for (int idx = 0; idx < numPts; ++idx)
                    {
                        float px = float(idx * 3);
                        float f = xToFreq(area.getX() + px, area);
                        float exactBin = f * float(LoboEQ4AudioProcessor::fftSize) / float(sr);
                        int b0 = juce::jlimit(1, int(preScopeData.size()) - 2, int(exactBin));
                        float frac = exactBin - float(b0);
                        float specEnergy = preScopeData[size_t(b0)] * (1.0f - frac) + preScopeData[size_t(b0 + 1)] * frac;

                        float sDb = yToDb(staticYs[size_t(idx)], area);
                        float dDb = yToDb(dynYs[size_t(idx)], area);
                        float mod = juce::jlimit(0.0f, 1.0f, specEnergy * (0.6f + density * 0.01f));
                        float y = dbToY(sDb + (dDb - sDb) * mod, area);

                        if (idx == 0) specLine.startNewSubPath(area.getX() + px, y);
                        else          specLine.lineTo(area.getX() + px, y);
                    }
                    g.setColour(juce::Colour(0xfffacc15).withAlpha(0.9f));
                    g.strokePath(specLine, juce::PathStrokeType(1.3f));
                }
            }
        }
        if (b == selectedBand && showBandPanel)
        {
            g.setColour(col.withAlpha(bypassed ? 0.4f : 0.85f));
            g.strokePath(curve, juce::PathStrokeType(1.6f));
        }

        float bx = freqToX(freq, area);
        float by = (type == 3 || type == 4) ? zeroY : dbToY(gain, area);
        g.setColour(col.withAlpha(bypassed ? 0.15f : 0.35f));
        g.fillEllipse(bx - 10, by - 10, 20, 20);
        g.setColour(col.withAlpha(bypassed ? 0.45f : 1.0f));
        g.fillEllipse(bx - 5, by - 5, 10, 10);
        bool isMulti = std::find(multiSelectedBands.begin(), multiSelectedBands.end(), b) != multiSelectedBands.end();
        if ((b == selectedBand && showBandPanel) || isMulti)
        {
            g.setColour(juce::Colours::white);
            g.drawEllipse(bx - 7, by - 7, 14, 14, 1.5f);
        }
        if (place > 0)
        {
            const char* badges[5] = { "", "M", "S", "L", "R" };
            g.setColour(juce::Colour(0xff141218).withAlpha(0.85f));
            g.fillRoundedRectangle(bx - 7.0f, by - 22.0f, 14.0f, 12.0f, 3.0f);
            g.setColour(col);
            g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
            g.drawText(badges[place], int(bx - 7), int(by - 22), 14, 12, juce::Justification::centred);
        }
    }

    if (anyActive)
    {
        juce::Path masterCurve;
        for (int idx = 0; idx < numPts; ++idx)
        {
            float px = float(idx * 3);
            float y = dbToY(totalDb[size_t(idx)], area);
            if (idx == 0) masterCurve.startNewSubPath(area.getX() + px, y);
            else          masterCurve.lineTo(area.getX() + px, y);
        }
        g.setColour(juce::Colour(0xfffacc15));
        g.strokePath(masterCurve, juce::PathStrokeType(2.2f));
    }

    drawNodeMiniPill(g, area);
}

void LoboEQ4AudioProcessorEditor::drawNodeMiniPill(juce::Graphics& g, juce::Rectangle<float> area)
{
    miniSoloRect = {}; miniBypRect = {}; miniDelRect = {};
    if (!showBandPanel) return;

    auto prefix = "band" + juce::String(selectedBand) + "_";
    if (audioProcessor.apvts.getRawParameterValue(prefix + "created")->load() < 0.5f) return;

    float freq = audioProcessor.apvts.getRawParameterValue(prefix + "freq")->load();
    float gain = audioProcessor.apvts.getRawParameterValue(prefix + "gain")->load();
    float q    = audioProcessor.apvts.getRawParameterValue(prefix + "q")->load();
    int type   = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "type")->load());
    bool byp   = audioProcessor.apvts.getRawParameterValue(prefix + "bypassed")->load() > 0.5f;
    bool solo  = (audioProcessor.soloBand.load() == selectedBand);

    float bx = freqToX(freq, area);
    float by = (type == 3 || type == 4) ? dbToY(0.0f, area) : dbToY(gain, area);

    float w = 210.0f, h = 24.0f;
    float px = juce::jlimit(area.getX() + 4.0f, area.getRight() - w - 4.0f, bx - w * 0.5f);
    float py = juce::jmax(area.getY() + 4.0f, by - 36.0f);
    juce::Rectangle<float> box(px, py, w, h);

    g.setColour(juce::Colour(0xff14161d).withAlpha(0.92f));
    g.fillRoundedRectangle(box, 6.0f);
    g.setColour(bandColours[selectedBand].withAlpha(0.6f));
    g.drawRoundedRectangle(box, 6.0f, 1.0f);

    juce::String fStr = (freq >= 1000.0f) ? juce::String(freq / 1000.0f, 2) + "k" : juce::String(int(freq));
    juce::String gStr = (gain >= 0.0f ? "+" : "") + juce::String(gain, 1) + "dB";
    juce::String qStr = "Q" + juce::String(q, 2);

    g.setColour(juce::Colours::white.withAlpha(0.9f));
    g.setFont(juce::FontOptions(10.5f));
    g.drawText(fStr + "  " + gStr + "  " + qStr, int(px + 6), int(py), 132, int(h), juce::Justification::centredLeft);

    miniSoloRect = { px + 140.0f, py + 3.0f, 18.0f, 18.0f };
    miniBypRect  = { px + 162.0f, py + 3.0f, 18.0f, 18.0f };
    miniDelRect  = { px + 184.0f, py + 3.0f, 18.0f, 18.0f };

    auto drawBtn = [&](juce::Rectangle<float> r, const juce::String& txt, bool active, juce::Colour activeCol)
    {
        g.setColour(active ? activeCol : juce::Colour(0xff252834));
        g.fillRoundedRectangle(r, 3.0f);
        g.setColour(active ? juce::Colours::black : juce::Colours::white.withAlpha(0.85f));
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawText(txt, r, juce::Justification::centred);
    };

    drawBtn(miniSoloRect, "S", solo, juce::Colour(0xffeab308));
    drawBtn(miniBypRect,  "B", byp,  juce::Colour(0xffef4444));
    drawBtn(miniDelRect,  "X", false, juce::Colour(0xff252834));
}

void LoboEQ4AudioProcessorEditor::drawMeters(juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour(juce::Colour(0xff0b0c10));
    g.fillRoundedRectangle(area, 2.0f);

    const std::array<float, 6> ticks { 0.0f, -10.0f, -20.0f, -30.0f, -40.0f, -60.0f };
    g.setColour(juce::Colour(0xff6b7280));
    g.setFont(juce::FontOptions(9.0f));
    for (float t : ticks)
    {
        float norm = juce::jmap(t, -70.0f, 3.0f, 0.0f, 1.0f);
        float y = (area.getBottom() - 18.0f) - norm * (area.getHeight() - 22.0f);
        g.drawText(juce::String(int(t)), int(area.getX() - 24), int(y - 6), 20, 12, juce::Justification::right);
    }

    static float holdL = 0.0f, holdR = 0.0f;
    static int holdTimerL = 0, holdTimerR = 0;
    if (meterL >= holdL) { holdL = meterL; holdTimerL = 120; }
    else if (holdTimerL > 0) --holdTimerL;
    else holdL *= 0.96f;

    if (meterR >= holdR) { holdR = meterR; holdTimerR = 120; }
    else if (holdTimerR > 0) --holdTimerR;
    else holdR *= 0.96f;

    static float topHold = 0.0f;
    float curMax = juce::jmax(meterL, meterR);
    topHold = (curMax > topHold) ? curMax : topHold * 0.992f;
    float topDb = juce::Decibels::gainToDecibels(topHold, -96.0f);
    juce::String topText = (topDb <= -90.0f) ? "-inf" : juce::String(topDb, 1);
    g.setColour(topDb > -0.1f ? juce::Colour(0xffef4444) : juce::Colour(0xffd1d5db));
    g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
    g.drawText(topText, int(area.getX() - 8), int(area.getY() - 14), int(area.getWidth() + 16), 12, juce::Justification::centred);

    auto drawBar = [&](float level, float hold, float x)
    {
        float db = juce::Decibels::gainToDecibels(level, -70.0f);
        float norm = juce::jlimit(0.0f, 1.0f, juce::jmap(db, -70.0f, 3.0f, 0.0f, 1.0f));
        float h = norm * (area.getHeight() - 22.0f);
        float topY = (area.getBottom() - 18.0f) - h;

        juce::ColourGradient grad(juce::Colour(0xffef4444), x, area.getY() + 4.0f,
                                  juce::Colour(0xff22c55e), x, area.getBottom() - 18.0f, false);
        grad.addColour(0.25, juce::Colour(0xffeab308));
        g.setGradientFill(grad);
        g.fillRect(x, topY, 3.0f, h);

        float hDb = juce::Decibels::gainToDecibels(hold, -70.0f);
        float hNorm = juce::jlimit(0.0f, 1.0f, juce::jmap(hDb, -70.0f, 3.0f, 0.0f, 1.0f));
        if (hNorm > 0.01f)
        {
            float holdY = (area.getBottom() - 18.0f) - hNorm * (area.getHeight() - 22.0f);
            g.setColour(juce::Colours::white.withAlpha(0.9f));
            g.fillRect(x, holdY, 3.0f, 2.0f);
        }
    };
    drawBar(meterL, holdL, area.getX() + 5.0f);
    drawBar(meterR, holdR, area.getX() + 10.0f);

    juce::String dbText = (displayMeterDb <= -90.0f) ? "-inf" : juce::String(displayMeterDb, 1);
    g.setColour(juce::Colour(0xff9ca3af));
    g.drawText(dbText, int(area.getX() - 6), int(area.getBottom() - 14), int(area.getWidth() + 12), 14, juce::Justification::centred);
}
void LoboEQ4AudioProcessorEditor::drawFloatingPill(juce::Graphics& g, juce::Rectangle<float> pill)
{
    juce::Path p;
    float x = pill.getX(), y = pill.getY(), w = pill.getWidth(), h = pill.getHeight();
    p.startNewSubPath(x + 16, y + 12);
    p.quadraticTo(x + w * 0.5f, y - 16.0f, x + w - 16, y + 12);
    p.quadraticTo(x + w, y + 12, x + w, y + 28);
    p.lineTo(x + w, y + h - 14);
    p.quadraticTo(x + w, y + h, x + w - 14, y + h);
    p.lineTo(x + 14, y + h);
    p.quadraticTo(x, y + h, x, y + h - 14);
    p.lineTo(x, y + 28);
    p.quadraticTo(x, y + 12, x + 16, y + 12);
    p.closeSubPath();

    g.setColour(juce::Colour(0xff1b1d25).withAlpha(0.96f));
    g.fillPath(p);
    g.setColour(juce::Colours::white.withAlpha(0.14f));
    g.strokePath(p, juce::PathStrokeType(1.0f));
}

int LoboEQ4AudioProcessorEditor::getPillCenterX() const
{
    juce::Rectangle<float> area(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 54));
    auto prefix = "band" + juce::String(selectedBand) + "_";
    float freq = audioProcessor.apvts.getRawParameterValue(prefix + "freq")->load();
    int bx = int(freqToX(freq, area));
    int halfW = showDynSection ? 345 : 225;
    return juce::jlimit(halfW, juce::jmax(halfW, getWidth() - halfW), bx);
}

void LoboEQ4AudioProcessorEditor::paint(juce::Graphics& g)
{
    juce::ColourGradient bg(juce::Colour(0xff1a171c), 0, 0, juce::Colour(0xff121014), 0, float(getHeight()), false);
    g.setGradientFill(bg);
    g.fillAll();

    g.setColour(juce::Colour(0xff1e1a20));
    g.fillRect(0, 0, getWidth(), 44);
    drawWolfLogo(g, { 16.0f, 10.0f, 24.0f, 24.0f });
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(17.0f, juce::Font::bold));
    g.drawText("LOBO", 48, 10, 56, 24, juce::Justification::left);
    g.setFont(juce::FontOptions(15.0f));
    g.setColour(juce::Colour(0xff9ca3af));
    g.drawText("EQ4", 102, 10, 40, 24, juce::Justification::left);

    g.setFont(juce::FontOptions(13.0f));
    g.drawText(presetNames[size_t(currentPreset)], 0, 10, getWidth(), 24, juce::Justification::centred);

    g.setColour(juce::Colour(0xff262933));
    g.fillRoundedRectangle(float(getWidth() - 88), 52.0f, 44.0f, 20.0f, 4.0f);
    g.setColour(juce::Colour(0xffeab308));
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("12 dB", getWidth() - 88, 52, 44, 20, juce::Justification::centred);

    juce::Rectangle<float> graphArea(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 54));
    drawGrid(g, graphArea);
    drawSpectrum(g, graphArea);
    drawEQCurves(g, graphArea);
    if (isMarqueeSelecting)
    {
        g.setColour(juce::Colour(0x3338bdf8));
        g.fillRect(marqueeRect);
        g.setColour(juce::Colour(0xaa38bdf8));
        g.drawRect(marqueeRect, 1.0f);
    }
    drawMeters(g, { float(getWidth() - 26), graphArea.getY(), 18.0f, graphArea.getHeight() });

    if (showBandPanel)
    {
        float pw = showDynSection ? 670.0f : 430.0f;
        auto pill = juce::Rectangle<float>(float(getPillCenterX()) - pw * 0.5f, float(getHeight() - 142), pw, 100.0f);
        drawFloatingPill(g, pill);
    }

    if (showAnalyzerMenu)
    {
        juce::Rectangle<float> menu(float(getWidth() - 268), float(getHeight() - 194), 248.0f, 156.0f);
        g.setColour(juce::Colour(0xff14161d).withAlpha(0.96f));
        g.fillRoundedRectangle(menu, 6.0f);
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        g.drawRoundedRectangle(menu, 6.0f, 1.0f);

        auto drawIndicator = [&](juce::TextButton& b, bool on)
        {
            auto r = b.getBounds().toFloat();
            g.setColour(on ? juce::Colour(0xffeab308) : juce::Colour(0xff374151));
            g.fillRoundedRectangle(r.getX(), r.getY() + 2.0f, 4.0f, r.getHeight() - 4.0f, 2.0f);
        };
        drawIndicator(specPreBtn, specPre);
        drawIndicator(specPostBtn, specPost);
        drawIndicator(specSCBtn, specSC);
    }

    if (showOutputKnob)
    {
        juce::Rectangle<float> outBox(float(getWidth() - 92), float(getHeight() - 122), 82.0f, 86.0f);
        g.setColour(juce::Colour(0xff14161d).withAlpha(0.96f));
        g.fillRoundedRectangle(outBox, 6.0f);
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        g.drawRoundedRectangle(outBox, 6.0f, 1.0f);
    }

    if (showHelpOverlay)
    {
        juce::Rectangle<float> helpBox(float(getWidth() / 2 - 190), 54.0f, 380.0f, 118.0f);
        g.setColour(juce::Colour(0xff14161d).withAlpha(0.96f));
        g.fillRoundedRectangle(helpBox, 8.0f);
        g.setColour(juce::Colour(0xffeab308).withAlpha(0.6f));
        g.drawRoundedRectangle(helpBox, 8.0f, 1.0f);
        g.setColour(juce::Colours::white.withAlpha(0.9f));
        g.setFont(juce::FontOptions(12.0f));
        g.drawFittedText("Doble clic: Crear banda (<=30Hz LowCut, >=15kHz HighCut)\n"
                           "Alt + Clic: Bypass banda   |   Ctrl + Clic: Cambiar Slope\n"
                           "Rueda del mouse: Ajustar Q   |   Clic en 0.0 dB: Output Gain",
                           helpBox.reduced(12).toNearestInt(), juce::Justification::centredLeft, 4);
    }
    if (audioProcessor.globalBypass.load())
    {
        g.setColour(juce::Colour(0xff0d0e12).withAlpha(0.62f));
        g.fillRect(0, 44, getWidth(), getHeight() - 76);
    }
    g.setColour(juce::Colour(0xff151217));
    g.fillRect(0, getHeight() - 32, getWidth(), 32);
    g.setColour(juce::Colour(0xff9ca3af).withAlpha(0.75f));
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawText("Ander El Lobo", 0, getHeight() - 28, getWidth(), 24, juce::Justification::centred);
    g.setColour(juce::Colour(0xff9ca3af));
    g.setFont(juce::FontOptions(12.0f));

    analyzerBtnRect = { float(getWidth() - 320), float(getHeight() - 28), 210.0f, 24.0f };
    juce::String anTxt = "Analyzer: ";
    if (specPre) anTxt += "Pre+";
    if (specPost) anTxt += "Post+";
    if (specSC) anTxt += "SC+";
    if (anTxt.endsWithChar('+')) anTxt = anTxt.dropLastCharacters(1);
    else anTxt += "Off";
    g.drawText(anTxt, analyzerBtnRect, juce::Justification::right);

    outputGainRect = { float(getWidth() - 80), float(getHeight() - 28), 68.0f, 24.0f };
    float outDb = audioProcessor.apvts.getRawParameterValue("output_gain")->load();
    juce::String outTxt = (outDb <= -95.0f) ? "-inf dB" : ((outDb > 0.0f ? "+" : "") + juce::String(outDb, 1) + " dB");
    g.drawText(outTxt, outputGainRect, juce::Justification::right);
    powerBtnRect = { float(getWidth() - 106), float(getHeight() - 28), 22.0f, 24.0f };
    bool isOff = audioProcessor.globalBypass.load();
    g.setColour(isOff ? juce::Colour(0xff6b7280) : juce::Colour(0xffeab308));
    g.drawEllipse(powerBtnRect.getCentreX() - 6.0f, powerBtnRect.getCentreY() - 5.0f, 12.0f, 12.0f, 1.6f);
    g.drawLine(powerBtnRect.getCentreX(), powerBtnRect.getCentreY() - 7.0f,
               powerBtnRect.getCentreX(), powerBtnRect.getCentreY() + 1.0f, 1.6f);
}

void LoboEQ4AudioProcessorEditor::resized()
{
    int topCx = getWidth() / 2;
    int cx = getPillCenterX();
    int py = getHeight() - 128;

    abButton.setBounds(topCx - 170, 10, 36, 24);
    copyButton.setBounds(topCx - 128, 10, 44, 24);
    prevPresetBtn.setBounds(topCx - 76, 10, 24, 24);
    nextPresetBtn.setBounds(topCx + 54, 10, 24, 24);
    helpButton.setBounds(topCx + 88, 10, 44, 24);

    int halfW = showDynSection ? 335 : 215;
    int leftX = cx - halfW + 17;

    bypassButton.setBounds(leftX, py + 2, 48, 20);
    scBandButton.setBounds(leftX + 52, py + 2, 44, 20);
    typeBox.setBounds(leftX, py + 24, 96, 18);
    slopeBox.setBounds(leftX, py + 44, 96, 18);
    placementBox.setBounds(leftX, py + 64, 96, 18);

    freqSlider.setBounds(leftX + 106, py + 2, 56, 62);
    freqLabel.setBounds(leftX + 106, py + 64, 56, 12);

    gainSlider.setBounds(leftX + 170, py - 6, 66, 70);
    gainLabel.setBounds(leftX + 170, py + 64, 66, 12);

    qSlider.setBounds(leftX + 244, py + 2, 56, 62);
    qLabel.setBounds(leftX + 244, py + 64, 56, 12);

    if (showDynSection)
    {
        dynSlider.setBounds(leftX + 306, py + 2, 56, 62);
        dynLabel.setBounds(leftX + 306, py + 64, 56, 12);
        atkSlider.setBounds(leftX + 368, py + 2, 56, 62);
        atkLabel.setBounds(leftX + 368, py + 64, 56, 12);
        relSlider.setBounds(leftX + 430, py + 2, 56, 62);
        relLabel.setBounds(leftX + 430, py + 64, 56, 12);
        densitySlider.setBounds(leftX + 492, py + 2, 56, 62);
        densityLabel.setBounds(leftX + 492, py + 64, 56, 12);
        dynToggleBtn.setBounds(leftX + 558, py + 32, 62, 20);
        soloBandBtn.setBounds(leftX + 558, py + 6, 28, 20);
        deleteBandBtn.setBounds(leftX + 592, py + 6, 28, 20);
        splitBandBtn.setBounds(leftX + 558, py + 58, 62, 20);
    }
    else
    {
        soloBandBtn.setBounds(leftX + 312, py + 6, 28, 20);
        deleteBandBtn.setBounds(leftX + 346, py + 6, 28, 20);
        dynToggleBtn.setBounds(leftX + 312, py + 32, 62, 20);
        splitBandBtn.setBounds(leftX + 312, py + 58, 62, 20);
    }

    phaseBox.setBounds(20, getHeight() - 27, 130, 22);
    outputGainSlider.setBounds(getWidth() - 84, getHeight() - 116, 68, 76);

    int mx = getWidth() - 258, my = getHeight() - 186;
    specPreBtn.setBounds(mx, my, 72, 24);
    specPostBtn.setBounds(mx + 78, my, 72, 24);
    specSCBtn.setBounds(mx + 156, my, 72, 24);

    specRangeLbl.setBounds(mx, my + 34, 80, 22);
    specRangeBox.setBounds(mx + 100, my + 34, 128, 22);

    specResLbl.setBounds(mx, my + 62, 80, 22);
    specResBox.setBounds(mx + 100, my + 62, 128, 22);

    specSpeedLbl.setBounds(mx, my + 90, 80, 22);
    specSpeedBox.setBounds(mx + 100, my + 90, 128, 22);

    specTiltLbl.setBounds(mx, my + 118, 60, 22);
    specTiltSlider.setBounds(mx + 66, my + 118, 162, 22);
}

void LoboEQ4AudioProcessorEditor::mouseDown(const juce::MouseEvent& e)
{    juce::Rectangle<float> presetRect(float(getWidth() / 2 - 50), 8.0f, 100.0f, 28.0f);
    if (presetRect.contains(e.position))
    {
        juce::PopupMenu m;
        for (int i = 0; i < 5; ++i)
            m.addItem(i + 1, i == 0 ? "Default (Flat)" : presetNames[size_t(i)], true, i == currentPreset);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(localAreaToGlobal(presetRect.toNearestInt())),
                        [this](int res) { if (res > 0) loadPreset(res - 1); });
        return;
    }
    if (outputGainRect.contains(e.position))
    {
        showOutputKnob = !showOutputKnob;
        outputGainSlider.setVisible(showOutputKnob);
        repaint();
        return;
    }
    if (powerBtnRect.contains(e.position))
    {
        audioProcessor.globalBypass.store(!audioProcessor.globalBypass.load());
        repaint();
        return;
    }
    if (analyzerBtnRect.contains(e.position))
    {
        setAnalyzerMenuVisible(!showAnalyzerMenu);
        repaint();
        return;
    }

    if (showBandPanel)
    {
        if (miniSoloRect.contains(e.position)) { soloBandBtn.triggerClick(); return; }
        if (miniBypRect.contains(e.position))
        {
            auto prefix = "band" + juce::String(selectedBand) + "_";
            if (auto* bp = audioProcessor.apvts.getParameter(prefix + "bypassed"))
                bp->setValueNotifyingHost(bp->getValue() > 0.5f ? 0.0f : 1.0f);
            repaint();
            return;
        }
        if (miniDelRect.contains(e.position)) { deleteBandBtn.triggerClick(); return; }
    }

    juce::Rectangle<float> area(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 54));
    draggingBand = -1;
    for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
    {
        auto prefix = "band" + juce::String(b) + "_";
        if (audioProcessor.apvts.getRawParameterValue(prefix + "created")->load() < 0.5f) continue;

        float bx = freqToX(audioProcessor.apvts.getRawParameterValue(prefix + "freq")->load(), area);
        int type = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "type")->load());
        float by = (type == 3 || type == 4) ? dbToY(0.0f, area)
                                            : dbToY(audioProcessor.apvts.getRawParameterValue(prefix + "gain")->load(), area);
        if (e.position.getDistanceFrom({ bx, by }) < 16.0f)
        {
            if (e.mods.isAltDown())
            {
                if (auto* bp = audioProcessor.apvts.getParameter(prefix + "bypassed"))
                    bp->setValueNotifyingHost(bp->getValue() > 0.5f ? 0.0f : 1.0f);
                repaint();
                return;
            }
            if (e.mods.isCtrlDown())
            {
                int curSlope = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "slope")->load());
                int nextSlope = (curSlope + 1) % 6;
                if (auto* sp = audioProcessor.apvts.getParameter(prefix + "slope"))
                    sp->setValueNotifyingHost(sp->convertTo0to1(float(nextSlope)));
                repaint();
                return;
            }
            draggingBand = b;
            selectBand(b);
            setBandPanelVisible(true);
            return;
        }
    }

    if (area.contains(e.position))
    {
        setBandPanelVisible(false);
        setAnalyzerMenuVisible(false);
        showOutputKnob = false;
        showHelpOverlay = false;
        outputGainSlider.setVisible(false);
        repaint();
    isMarqueeSelecting = true;
    marqueeStart = e.position;
    marqueeRect = { e.position.x, e.position.y, 0.0f, 0.0f };
    multiSelectedBands.clear();
    repaint();
    }
}

void LoboEQ4AudioProcessorEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (isMarqueeSelecting)
    {
        marqueeRect = juce::Rectangle<float>(marqueeStart, e.position);
        multiSelectedBands.clear();
        juce::Rectangle<float> area(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 54));
        for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
        {
            auto prefix = "band" + juce::String(b) + "_";
            if (audioProcessor.apvts.getRawParameterValue(prefix + "created")->load() > 0.5f)
            {
                float f = audioProcessor.apvts.getRawParameterValue(prefix + "freq")->load();
                float g = audioProcessor.apvts.getRawParameterValue(prefix + "gain")->load();
                int t = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "type")->load());
                float bx = freqToX(f, area);
                float by = (t == 3 || t == 4) ? dbToY(0.0f, area) : dbToY(g, area);
                if (marqueeRect.contains(bx, by))
                    multiSelectedBands.push_back(b);
            }
        }
        repaint();
        return;
    }

    if (draggingBand < 0) return;
    juce::Rectangle<float> area(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 54));
    auto prefix = "band" + juce::String(draggingBand) + "_";
    float newFreq = xToFreq(e.position.x, area);
    float newGain = yToDb(e.position.y, area);
    float oldF = audioProcessor.apvts.getRawParameterValue(prefix + "freq")->load();
    float oldG = audioProcessor.apvts.getRawParameterValue(prefix + "gain")->load();
    float df = (oldF > 0.0f) ? (newFreq / oldF) : 1.0f;
    float dg = newGain - oldG;

    auto applyMove = [&](int idx, float f, float g)
    {
        auto pfx = "band" + juce::String(idx) + "_";
        if (auto* p = audioProcessor.apvts.getParameter(pfx + "freq")) p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(10.0f, 20000.0f, f)));
        if (auto* p = audioProcessor.apvts.getParameter(pfx + "gain")) p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(-15.0f, 15.0f, g)));
    };

    if (std::find(multiSelectedBands.begin(), multiSelectedBands.end(), draggingBand) != multiSelectedBands.end() && multiSelectedBands.size() > 1)
    {
        for (int mb : multiSelectedBands)
        {
            auto pfx = "band" + juce::String(mb) + "_";
            applyMove(mb, audioProcessor.apvts.getRawParameterValue(pfx + "freq")->load() * df,
                          audioProcessor.apvts.getRawParameterValue(pfx + "gain")->load() + dg);
        }
    }
    else
    {
        applyMove(draggingBand, newFreq, newGain);
    }
    resized();
}
void LoboEQ4AudioProcessorEditor::mouseDoubleClick(const juce::MouseEvent& e)
{
    juce::Rectangle<float> area(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 54));
    if (!area.contains(e.position)) return;

    float f = xToFreq(e.position.x, area);
    float initType = (f <= 30.0f) ? 3.0f : (f >= 15000.0f ? 4.0f : 0.0f);

    for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
    {
        auto prefix = "band" + juce::String(b) + "_";
        if (audioProcessor.apvts.getRawParameterValue(prefix + "created")->load() < 0.5f)
        {
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "freq"))     p->setValueNotifyingHost(p->convertTo0to1(f));
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "gain"))     p->setValueNotifyingHost(p->convertTo0to1(yToDb(e.position.y, area)));
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "q"))        p->setValueNotifyingHost(p->convertTo0to1(0.75f));
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "dyn"))      p->setValueNotifyingHost(p->convertTo0to1(0.0f));
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "atk"))      p->setValueNotifyingHost(p->convertTo0to1(5.0f));
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "rel"))      p->setValueNotifyingHost(p->convertTo0to1(80.0f));
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "density"))  p->setValueNotifyingHost(0.0f);
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "sc"))       p->setValueNotifyingHost(0.0f);
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "type"))     p->setValueNotifyingHost(p->convertTo0to1(initType));
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "slope"))    p->setValueNotifyingHost(0.0f);
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "bypassed")) p->setValueNotifyingHost(0.0f);
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "created"))  p->setValueNotifyingHost(1.0f);
            selectBand(b);
            setBandPanelVisible(true);
            break;
        }
    }
}

void LoboEQ4AudioProcessorEditor::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (!showBandPanel) return;
    auto prefix = "band" + juce::String(selectedBand) + "_";
    if (audioProcessor.apvts.getRawParameterValue(prefix + "created")->load() < 0.5f) return;

    if (auto* qParam = audioProcessor.apvts.getParameter(prefix + "q"))
    {
        float cur = qParam->getValue();
        qParam->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, cur + wheel.deltaY * 0.25f));
    }
}
void LoboEQ4AudioProcessorEditor::mouseUp(const juce::MouseEvent&)
{
    if (isMarqueeSelecting)
    {
        isMarqueeSelecting = false;
        repaint();
    }
}