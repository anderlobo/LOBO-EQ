#include "PluginEditor.h"
#include <algorithm>

void LoboLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                       juce::Slider& slider)
{
    auto bounds = juce::Rectangle<float>(float(x), float(y), float(width), float(height)).reduced(4.0f);
    auto radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    auto centre = bounds.getCentre();
    auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    g.setColour(juce::Colour(0xff181920));
    g.fillEllipse(centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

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

    juce::Path ptr;
    ptr.addRoundedRectangle(-1.2f, -radius + 2.0f, 2.4f, radius * 0.45f, 1.0f);
    g.setColour(juce::Colours::white.withAlpha(0.9f));
    g.fillPath(ptr, juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
}

LoboEQ4AudioProcessorEditor::LoboEQ4AudioProcessorEditor(LoboEQ4AudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setLookAndFeel(&lnf);
    setSize(1080, 620);
    setResizable(true, true);
    setResizeLimits(820, 480, 1920, 1080);

    for (int i = 0; i < LoboEQ4AudioProcessor::numBands; ++i)
    {
        float hue = std::fmod(float(i) * 0.137f + 0.08f, 1.0f);
        bandColours[size_t(i)] = juce::Colour::fromHSV(hue, 0.85f, 0.95f, 1.0f);
    }

    stateA = audioProcessor.apvts.copyState();
    stateB = audioProcessor.apvts.copyState();

    auto styleBtn = [](juce::TextButton& b)
    {
        b.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff232630));
        b.setColour(juce::TextButton::textColourOffId, juce::Colours::white.withAlpha(0.88f));
    };

    styleBtn(undoButton);
    undoButton.onClick = [this] { audioProcessor.undoManager.undo(); repaint(); };
    addAndMakeVisible(undoButton);

    styleBtn(redoButton);
    redoButton.onClick = [this] { audioProcessor.undoManager.redo(); repaint(); };
    addAndMakeVisible(redoButton);

    styleBtn(abButton);
    abButton.onClick = [this]
    {
        if (!abIsB) { stateA = audioProcessor.apvts.copyState(); audioProcessor.apvts.replaceState(stateB.createCopy()); abIsB = true; }
        else        { stateB = audioProcessor.apvts.copyState(); audioProcessor.apvts.replaceState(stateA.createCopy()); abIsB = false; }
        selectBand(selectedBand);
        repaint();
    };
    addAndMakeVisible(abButton);

    styleBtn(copyButton);
    copyButton.onClick = [this]
    {
        if (!abIsB) stateB = audioProcessor.apvts.copyState();
        else        stateA = audioProcessor.apvts.copyState();
    };
    addAndMakeVisible(copyButton);

    presetBox.addItemList({ "Default Setting", "Vocal Clarity", "Warm Master", "De-Harsh", "Sub Tight" }, 1);
    presetBox.setSelectedId(1, juce::dontSendNotification);
    presetBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0x00000000));
    presetBox.setColour(juce::ComboBox::outlineColourId, juce::Colour(0x00000000));
    presetBox.setColour(juce::ComboBox::textColourId, juce::Colours::white.withAlpha(0.88f));
    presetBox.onChange = [this] { loadPreset(presetBox.getSelectedId()); };
    addAndMakeVisible(presetBox);

    styleBtn(prevPresetBtn);
    prevPresetBtn.onClick = [this]
    {
        int id = presetBox.getSelectedId();
        presetBox.setSelectedId(id > 1 ? id - 1 : 5);
    };
    addAndMakeVisible(prevPresetBtn);

    styleBtn(nextPresetBtn);
    nextPresetBtn.onClick = [this]
    {
        int id = presetBox.getSelectedId();
        presetBox.setSelectedId(id < 5 ? id + 1 : 1);
    };
    addAndMakeVisible(nextPresetBtn);

    styleBtn(sketchButton);
    sketchButton.onClick = [this]
    {
        sketchMode = !sketchMode;
        sketchButton.setColour(juce::TextButton::buttonColourId,
                               sketchMode ? juce::Colour(0xfff59e0b) : juce::Colour(0xff232630));
        sketchButton.setColour(juce::TextButton::textColourOffId,
                               sketchMode ? juce::Colours::black : juce::Colours::white.withAlpha(0.88f));
        repaint();
    };
    addAndMakeVisible(sketchButton);

    styleBtn(helpButton);
    helpButton.onClick = [this]
    {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,
            "LOBO EQ+ - Guia Rapida",
            "Doble clic: crear banda (hasta 24)\nArrastrar nodo: Frecuencia / Ganancia\nRueda del raton: Q\nClic en valor: editar numero exacto\nClic en badge 12 dB: cambiar rango (±6 / ±12 / ±30 dB)\nArrastrar en vacio: Seleccion multiple");
    };
    addAndMakeVisible(helpButton);

    phaseBox.addItemList({ "Zero Latency", "Natural Phase", "Linear Phase" }, 1);
    phaseBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff1e2028));
    phaseBox.setColour(juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha(0.08f));
    addAndMakeVisible(phaseBox);
    phaseAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.apvts, "phase_mode", phaseBox);

    addAndMakeVisible(autoGainBtn);
    autoGainAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.apvts, "auto_gain", autoGainBtn);

    auto setupKnob = [this](juce::Slider& s, juce::Colour col, juce::String suffix)
    {
        s.setSliderStyle(juce::Slider::RotaryVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 58, 16);
        s.setTextBoxIsEditable(true);
        s.setColour(juce::Slider::rotarySliderFillColourId, col);
        s.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white.withAlpha(0.9f));
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0x00000000));
        s.setTextValueSuffix(suffix);
        addAndMakeVisible(s);
    };

    setupKnob(freqSlider,    juce::Colour(0xfff59e0b), " Hz");
    setupKnob(gainSlider,    juce::Colour(0xffef4444), " dB");
    setupKnob(qSlider,       juce::Colour(0xff9ca3af), "");
    setupKnob(dynSlider,     juce::Colour(0xff38bdf8), " dB");
    setupKnob(atkSlider,     juce::Colour(0xff38bdf8), " ms");
    setupKnob(relSlider,     juce::Colour(0xff38bdf8), " ms");
    setupKnob(densitySlider, juce::Colour(0xffa855f7), "%");

    typeBox.addItemList({ "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass", "Tilt Shelf", "All Pass" }, 1);
    typeBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff232630));
    typeBox.setColour(juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha(0.1f));
    addAndMakeVisible(typeBox);

    slopeBox.addItemList({ "6 dB/oct", "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct", "72 dB/oct", "96 dB/oct" }, 1);
    slopeBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff232630));
    slopeBox.setColour(juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha(0.1f));
    addAndMakeVisible(slopeBox);

    placementBox.addItemList({ "Stereo", "Mid", "Side", "Left", "Right" }, 1);
    placementBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff232630));
    placementBox.setColour(juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha(0.1f));
    addAndMakeVisible(placementBox);

    addAndMakeVisible(bypassButton);
    addAndMakeVisible(scBandButton);

    styleBtn(soloBandBtn);
    soloBandBtn.onClick = [this]
    {
        int cur = audioProcessor.soloBand.load();
        audioProcessor.soloBand.store(cur == selectedBand ? -1 : selectedBand);
        soloBandBtn.setColour(juce::TextButton::buttonColourId,
                              audioProcessor.soloBand.load() == selectedBand ? juce::Colour(0xff38bdf8) : juce::Colour(0xff232630));
    };
    addAndMakeVisible(soloBandBtn);

    styleBtn(deleteBandBtn);
    deleteBandBtn.onClick = [this]
    {
        audioProcessor.undoManager.beginNewTransaction("Delete Band");
        auto prefix = "band" + juce::String(selectedBand) + "_";
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "created"))   p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "bypassed"))  p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "sc"))        p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "gain"))      p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "q"))         p->setValueNotifyingHost(p->convertTo0to1(0.75f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "dyn"))       p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "atk"))       p->setValueNotifyingHost(p->convertTo0to1(5.0f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "rel"))       p->setValueNotifyingHost(p->convertTo0to1(80.0f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "density"))   p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "type"))      p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "slope"))     p->setValueNotifyingHost(p->convertTo0to1(1.0f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "placement")) p->setValueNotifyingHost(0.0f);
        if (audioProcessor.soloBand.load() == selectedBand)
            audioProcessor.soloBand.store(-1);
        setBandPanelVisible(false);
        repaint();
    };
    addAndMakeVisible(deleteBandBtn);

    styleBtn(dynToggleBtn);
    dynToggleBtn.onClick = [this]
    {
        showDynSection = !showDynSection;
        dynToggleBtn.setColour(juce::TextButton::buttonColourId,
                               showDynSection ? juce::Colour(0xff38bdf8) : juce::Colour(0xff232630));
        setBandPanelVisible(showBandPanel);
        resized();
        repaint();
    };
    addAndMakeVisible(dynToggleBtn);

    styleBtn(splitBandBtn);
    splitBandBtn.onClick = [this]
    {
        audioProcessor.undoManager.beginNewTransaction("Split Band M/S");
        auto srcP = "band" + juce::String(selectedBand) + "_";
        if (auto* p = audioProcessor.apvts.getParameter(srcP + "placement")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
        for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
        {
            auto dstP = "band" + juce::String(b) + "_";
            if (audioProcessor.apvts.getRawParameterValue(dstP + "created")->load() < 0.5f)
            {
                for (auto* key : { "freq", "gain", "q", "type", "slope", "dyn", "atk", "rel", "density" })
                    if (auto* dp = audioProcessor.apvts.getParameter(dstP + key))
                        dp->setValueNotifyingHost(audioProcessor.apvts.getParameter(srcP + key)->getValue());
                if (auto* dp = audioProcessor.apvts.getParameter(dstP + "placement")) dp->setValueNotifyingHost(dp->convertTo0to1(2.0f));
                if (auto* dp = audioProcessor.apvts.getParameter(dstP + "bypassed"))  dp->setValueNotifyingHost(0.0f);
                if (auto* dp = audioProcessor.apvts.getParameter(dstP + "created"))   dp->setValueNotifyingHost(1.0f);
                break;
            }
        }
        repaint();
    };
    addAndMakeVisible(splitBandBtn);

    specResBox.addItemList({ "Low", "Medium", "Maximum" }, 1);
    specResBox.setSelectedId(3, juce::dontSendNotification);
    addChildComponent(specResBox);

    specSpeedBox.addItemList({ "Slow", "Medium", "Fast" }, 1);
    specSpeedBox.setSelectedId(2, juce::dontSendNotification);
    addChildComponent(specSpeedBox);

    specRangeBox.addItemList({ "60 dB", "90 dB", "120 dB" }, 1);
    specRangeBox.setSelectedId(2, juce::dontSendNotification);
    addChildComponent(specRangeBox);

    specTiltSlider.setRange(-6.0, 6.0, 0.5);
    specTiltSlider.setValue(0.0, juce::dontSendNotification);
    specTiltSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    specTiltSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 18);
    specTiltSlider.setTextValueSuffix(" dB");
    addChildComponent(specTiltSlider);

    specPreBtn.setToggleState(true, juce::dontSendNotification);
    specPreBtn.onClick = [this] { specPre = specPreBtn.getToggleState(); repaint(); };
    addChildComponent(specPreBtn);

    specPostBtn.setToggleState(true, juce::dontSendNotification);
    specPostBtn.onClick = [this] { specPost = specPostBtn.getToggleState(); repaint(); };
    addChildComponent(specPostBtn);

    specSCBtn.setToggleState(false, juce::dontSendNotification);
    specSCBtn.onClick = [this] { specSC = specSCBtn.getToggleState(); repaint(); };
    addChildComponent(specSCBtn);

    specColBtn.setToggleState(true, juce::dontSendNotification);
    specColBtn.onClick = [this] { specCollision = specColBtn.getToggleState(); repaint(); };
    addChildComponent(specColBtn);

    selectBand(0);
    setBandPanelVisible(false);
    startTimerHz(60);
}

LoboEQ4AudioProcessorEditor::~LoboEQ4AudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void LoboEQ4AudioProcessorEditor::setBandPanelVisible(bool visible)
{
    showBandPanel = visible;
    freqSlider.setVisible(visible);
    gainSlider.setVisible(visible);
    qSlider.setVisible(visible);
    dynSlider.setVisible(visible && showDynSection);
    atkSlider.setVisible(visible && showDynSection);
    relSlider.setVisible(visible && showDynSection);
    densitySlider.setVisible(visible && showDynSection);
    typeBox.setVisible(visible);
    slopeBox.setVisible(visible);
    placementBox.setVisible(visible);
    bypassButton.setVisible(visible);
    scBandButton.setVisible(visible);
    soloBandBtn.setVisible(visible);
    deleteBandBtn.setVisible(visible);
    dynToggleBtn.setVisible(visible);
    splitBandBtn.setVisible(visible);
}

void LoboEQ4AudioProcessorEditor::selectBand(int band)
{
    selectedBand = juce::jlimit(0, LoboEQ4AudioProcessor::numBands - 1, band);
    auto prefix = "band" + juce::String(selectedBand) + "_";

    freqAtt.reset(); gainAtt.reset(); qAtt.reset();
    dynAtt.reset(); atkAtt.reset(); relAtt.reset(); densityAtt.reset();
    typeAtt.reset(); slopeAtt.reset(); placementAtt.reset();
    bypassAtt.reset(); scBandAtt.reset();

    freqAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "freq", freqSlider);
    gainAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "gain", gainSlider);
    qAtt         = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "q", qSlider);
    dynAtt       = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "dyn", dynSlider);
    atkAtt       = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "atk", atkSlider);
    relAtt       = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "rel", relSlider);
    densityAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "density", densitySlider);
    typeAtt      = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.apvts, prefix + "type", typeBox);
    slopeAtt     = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.apvts, prefix + "slope", slopeBox);
    placementAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.apvts, prefix + "placement", placementBox);
    bypassAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts, prefix + "bypassed", bypassButton);
    scBandAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts, prefix + "sc", scBandButton);

    soloBandBtn.setColour(juce::TextButton::buttonColourId,
                          audioProcessor.soloBand.load() == selectedBand ? juce::Colour(0xff38bdf8) : juce::Colour(0xff232630));
    repaint();
}

void LoboEQ4AudioProcessorEditor::loadPreset(int index)
{
    audioProcessor.undoManager.beginNewTransaction("Load Preset");
    for (int i = 0; i < LoboEQ4AudioProcessor::numBands; ++i)
    {
        auto prefix = "band" + juce::String(i) + "_";
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "created"))   p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "bypassed"))  p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "sc"))        p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "dyn"))       p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "density"))   p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "placement")) p->setValueNotifyingHost(0.0f);
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "slope"))     p->setValueNotifyingHost(p->convertTo0to1(1.0f));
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
        if (auto* p = audioProcessor.apvts.getParameter(prefix + "created")) p->setValueNotifyingHost(1.0f);
    };

    if (index == 2)      { setBand(0, 95.0f, 0.0f, 0.7f, 3); setBand(1, 240.0f, -2.5f, 1.4f, 0, -2.0f, 30.0f); setBand(2, 3400.0f, 2.8f, 1.0f, 0); setBand(3, 11000.0f, 2.0f, 0.7f, 2); }
    else if (index == 3) { setBand(0, 32.0f, 0.0f, 0.7f, 3); setBand(1, 80.0f, 1.4f, 0.7f, 1); setBand(2, 2200.0f, -1.2f, 1.1f, 0, -1.5f); setBand(3, 12000.0f, 1.6f, 0.7f, 2); }
    else if (index == 4) { setBand(0, 2800.0f, -2.0f, 2.5f, 0, -4.5f, 65.0f); setBand(1, 6500.0f, -2.2f, 3.2f, 0, -5.0f, 70.0f); }
    else if (index == 5) { setBand(0, 38.0f, 0.0f, 0.75f, 3); setBand(1, 65.0f, 2.2f, 1.2f, 0); setBand(2, 190.0f, -2.0f, 1.8f, 0); }

    setBandPanelVisible(false);
    repaint();
}

void LoboEQ4AudioProcessorEditor::timerCallback()
{
    double nowMs = juce::Time::getMillisecondCounterHiRes();
    float dt = (lastTimerMs > 0.0) ? juce::jlimit(0.001f, 0.1f, float((nowMs - lastTimerMs) * 0.001)) : (1.0f / 60.0f);
    lastTimerMs = nowMs;

    float rawL = juce::jlimit(0.0f, 1.5f, audioProcessor.outPeakL.load());
    float rawR = juce::jlimit(0.0f, 1.5f, audioProcessor.outPeakR.load());
    float meterRel = std::exp(-dt / 0.35f);
    meterL = (rawL > meterL) ? rawL : meterL * meterRel;
    meterR = (rawR > meterR) ? rawR : meterR * meterRel;

    if (++meterTextCounter >= 6)
    {
        meterTextCounter = 0;
        displayMeterDb = juce::Decibels::gainToDecibels(juce::jmax(meterL, meterR), -99.0f);
    }

    int rangeId = specRangeBox.getSelectedId();
    float floorDb = (rangeId == 1) ? -60.0f : (rangeId == 3 ? -120.0f : -90.0f);
    int speedId = specSpeedBox.getSelectedId();
    float relTau = (speedId == 1) ? 0.45f : (speedId == 3 ? 0.07f : 0.18f);
    float atkCoeff = std::exp(-dt / 0.012f);
    float decay = std::exp(-dt / relTau);

    auto processFFT = [&](const std::array<float, LoboEQ4AudioProcessor::fftSize>& src,
                          std::array<float, LoboEQ4AudioProcessor::fftSize / 2>& dst)
    {
        std::array<float, LoboEQ4AudioProcessor::fftSize * 2> fftWork {};
        std::copy(src.begin(), src.end(), fftWork.begin());
        window.multiplyWithWindowingTable(fftWork.data(), size_t(LoboEQ4AudioProcessor::fftSize));
        forwardFFT.performFrequencyOnlyForwardTransform(fftWork.data());

        bool active = false;
        for (size_t i = 0; i < dst.size(); ++i)
        {
            float db = juce::Decibels::gainToDecibels(fftWork[i] * 2.0f / float(LoboEQ4AudioProcessor::fftSize), floorDb);
            float norm = juce::jlimit(0.0f, 1.0f, juce::jmap(db, floorDb, 0.0f, 0.0f, 1.0f));
            dst[i] = (norm > dst[i]) ? (dst[i] * atkCoeff + norm * (1.0f - atkCoeff)) : (dst[i] * decay);
            if (dst[i] > 0.002f) active = true;
        }
        return active;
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
    auto processLowFFT = [&](std::atomic<bool>& readyFlag,
                             const std::array<float, LoboEQ4AudioProcessor::lowFftSize * 2>& src,
                             std::array<float, LoboEQ4AudioProcessor::lowFftSize / 2>& dst)
    {
        if (!readyFlag.load()) return;
        std::array<float, LoboEQ4AudioProcessor::lowFftSize * 2> lowWork {};
        std::copy(src.begin(), src.begin() + LoboEQ4AudioProcessor::lowFftSize, lowWork.begin());
        readyFlag.store(false);
        lowWindow.multiplyWithWindowingTable(lowWork.data(), size_t(LoboEQ4AudioProcessor::lowFftSize));
        lowForwardFFT.performFrequencyOnlyForwardTransform(lowWork.data());
        for (int i = 0; i < LoboEQ4AudioProcessor::lowFftSize / 2; ++i)
        {
            float db = juce::Decibels::gainToDecibels(lowWork[size_t(i)] * 2.0f / float(LoboEQ4AudioProcessor::lowFftSize), floorDb);
            float norm = juce::jlimit(0.0f, 1.0f, juce::jmap(db, floorDb, 0.0f, 0.0f, 1.0f));
            dst[size_t(i)] = (norm > dst[size_t(i)]) ? (dst[size_t(i)] * atkCoeff + norm * (1.0f - atkCoeff)) : (dst[size_t(i)] * decay);
            if (dst[size_t(i)] > 0.002f) hasSignal = true;
        }
    };
    processLowFFT(audioProcessor.nextLowFFTBlockReady, audioProcessor.lowFftData, lowScopeData);
    processLowFFT(audioProcessor.nextLowPreFFTBlockReady, audioProcessor.lowPreFftData, lowPreScopeData);

    {
        auto* hub = audioProcessor.sharedSpectrum.operator->();
        int mySlot = -1;
        double sr = audioProcessor.getCurrentSampleRate();
        for (int s = 0; s < LoboEQ4AudioProcessor::SharedSpectrumHub::maxInstances; ++s)
        {
            if (hub->slots[size_t(s)].owner.load() == &audioProcessor) { mySlot = s; break; }
        }
        if (mySlot < 0)
        {
            for (int s = 0; s < LoboEQ4AudioProcessor::SharedSpectrumHub::maxInstances; ++s)
            {
                void* expected = nullptr;
                double seen = hub->slots[size_t(s)].lastSeenMs.load();
                if (hub->slots[size_t(s)].owner.load() == nullptr || (nowMs - seen) > 2000.0)
                {
                    expected = hub->slots[size_t(s)].owner.load();
                    if (hub->slots[size_t(s)].owner.compare_exchange_strong(expected, &audioProcessor))
                    { mySlot = s; break; }
                }
            }
        }
        if (mySlot >= 0)
        {
            hub->slots[size_t(mySlot)].lastSeenMs.store(nowMs);
            for (int k = 0; k < LoboEQ4AudioProcessor::SharedSpectrumHub::numBins; ++k)
            {
                float f = 20.0f * std::pow(1000.0f, float(k) / float(LoboEQ4AudioProcessor::SharedSpectrumHub::numBins - 1));
                float v = 0.0f;
                if (f < 600.0f)
                {
                    int b = juce::jlimit(0, int(lowScopeData.size()) - 1, int(f * float(LoboEQ4AudioProcessor::lowFftSize) / float(sr)));
                    v = lowScopeData[size_t(b)];
                }
                else
                {
                    int b = juce::jlimit(0, int(scopeData.size()) - 1, int(f * float(LoboEQ4AudioProcessor::fftSize) / float(sr)));
                    v = scopeData[size_t(b)];
                }
                hub->slots[size_t(mySlot)].bins[size_t(k)].store(v);
            }
        }
        collisionBins.fill(0.0f);
        if (specCollision)
        {
            for (int s = 0; s < LoboEQ4AudioProcessor::SharedSpectrumHub::maxInstances; ++s)
            {
                if (s == mySlot || hub->slots[size_t(s)].owner.load() == nullptr) continue;
                if ((nowMs - hub->slots[size_t(s)].lastSeenMs.load()) > 1000.0) continue;
                for (int k = 0; k < LoboEQ4AudioProcessor::SharedSpectrumHub::numBins; ++k)
                {
                    float otherV = hub->slots[size_t(s)].bins[size_t(k)].load();
                    float myV = (mySlot >= 0) ? hub->slots[size_t(mySlot)].bins[size_t(k)].load() : 0.0f;
                    if (otherV > 0.35f && myV > 0.35f)
                        collisionBins[size_t(k)] = juce::jmax(collisionBins[size_t(k)], juce::jmin(otherV, myV));
                }
            }
        }
    }

    if (!grabActive && hasSignal && hoverStartMs > 0.0 && (nowMs - hoverStartMs) > 450.0 && draggingBand < 0 && !isMarqueeSelecting)
    {
        juce::Rectangle<float> area(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 88));
        if (area.contains(lastMousePos))
        {
            grabScopeData = scopeData;
            grabLowScopeData = lowScopeData;
            double sr = audioProcessor.getCurrentSampleRate();
            float fCenter = xToFreq(lastMousePos.x, area);
            float fMin = juce::jmax(15.0f, fCenter * 0.72f), fMax = juce::jmin(20000.0f, fCenter * 1.38f);
            float bestVal = 0.0f, bestF = fCenter;
            int resId = specResBox.getSelectedId();
            if (resId == 3 && fCenter < 600.0f)
            {
                int b0 = juce::jlimit(1, int(grabLowScopeData.size()) - 2, int(fMin * float(LoboEQ4AudioProcessor::lowFftSize) / float(sr)));
                int b1 = juce::jlimit(b0, int(grabLowScopeData.size()) - 2, int(fMax * float(LoboEQ4AudioProcessor::lowFftSize) / float(sr)));
                for (int b = b0; b <= b1; ++b)
                {
                    if (grabLowScopeData[size_t(b)] > bestVal)
                    {
                        bestVal = grabLowScopeData[size_t(b)];
                        bestF = float(b) * float(sr) / float(LoboEQ4AudioProcessor::lowFftSize);
                    }
                }
            }
            else
            {
                int b0 = juce::jlimit(1, int(grabScopeData.size()) - 2, int(fMin * float(LoboEQ4AudioProcessor::fftSize) / float(sr)));
                int b1 = juce::jlimit(b0, int(grabScopeData.size()) - 2, int(fMax * float(LoboEQ4AudioProcessor::fftSize) / float(sr)));
                for (int b = b0; b <= b1; ++b)
                {
                    if (grabScopeData[size_t(b)] > bestVal)
                    {
                        bestVal = grabScopeData[size_t(b)];
                        bestF = float(b) * float(sr) / float(LoboEQ4AudioProcessor::fftSize);
                    }
                }
            }
            if (bestVal > 0.08f)
            {
                grabActive = true;
                grabFreq = bestF;
                grabDb = juce::jmap(bestVal, 0.0f, 1.0f, floorDb, 0.0f);
            }
        }
    }
    repaint();
}

float LoboEQ4AudioProcessorEditor::freqToX(float freq, juce::Rectangle<float> area) const
{
    float minLog = std::log10(10.0f), maxLog = std::log10(22000.0f);
    return area.getX() + ((std::log10(juce::jlimit(10.0f, 22000.0f, freq)) - minLog) / (maxLog - minLog)) * area.getWidth();
}

float LoboEQ4AudioProcessorEditor::xToFreq(float x, juce::Rectangle<float> area) const
{
    float minLog = std::log10(10.0f), maxLog = std::log10(22000.0f);
    float norm = juce::jlimit(0.0f, 1.0f, (x - area.getX()) / area.getWidth());
    return std::pow(10.0f, minLog + norm * (maxLog - minLog));
}

float LoboEQ4AudioProcessorEditor::dbToY(float db, juce::Rectangle<float> area) const
{
    return juce::jmap(juce::jlimit(-viewRangeDb, viewRangeDb, db), -viewRangeDb, viewRangeDb, area.getBottom() - 28.0f, area.getY() + 24.0f);
}

float LoboEQ4AudioProcessorEditor::yToDb(float y, juce::Rectangle<float> area) const
{
    return juce::jlimit(-viewRangeDb, viewRangeDb, juce::jmap(y, area.getBottom() - 28.0f, area.getY() + 24.0f, -viewRangeDb, viewRangeDb));
}

void LoboEQ4AudioProcessorEditor::drawGrid(juce::Graphics& g, juce::Rectangle<float> area)
{
    const std::array<float, 11> freqs { 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    const char* labels[11] = { "10", "20", "50", "100", "200", "500", "1k", "2k", "5k", "10k", "20k" };

    for (size_t i = 0; i < freqs.size(); ++i)
    {
        float x = freqToX(freqs[i], area);
        g.setColour(juce::Colours::white.withAlpha(0.05f));
        g.drawVerticalLine(int(x), area.getY(), area.getBottom() - 22.0f);
        g.setColour(juce::Colour(0xff9ca3af).withAlpha(0.75f));
        g.setFont(juce::FontOptions(10.5f));
        g.drawText(labels[i], int(x - 16), int(area.getBottom() - 18), 32, 14, juce::Justification::centred);
    }

    int step = (viewRangeDb <= 6.5f) ? 2 : (viewRangeDb <= 13.0f ? 3 : 6);
    for (int db = -int(viewRangeDb); db <= int(viewRangeDb); db += step)
    {
        float y = dbToY(float(db), area);
        g.setColour(db == 0 ? juce::Colour(0xffeab308).withAlpha(0.75f) : juce::Colours::white.withAlpha(0.05f));
        g.drawHorizontalLine(int(y), area.getX(), area.getRight());
        if (db != 0)
        {
            g.setColour(juce::Colour(0xffd97706).withAlpha(0.8f));
            g.setFont(juce::FontOptions(10.0f));
            g.drawText((db > 0 ? "+" : "") + juce::String(db), int(area.getRight() - 32), int(y - 7), 28, 14, juce::Justification::right);
        }
    }

    rangeBadgeRect = { area.getRight() - 48.0f, area.getY() + 6.0f, 44.0f, 18.0f };
    g.setColour(juce::Colour(0xff232630));
    g.fillRoundedRectangle(rangeBadgeRect, 4.0f);
    g.setColour(juce::Colour(0xfff59e0b));
    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.drawText(juce::String(int(viewRangeDb)) + " dB", int(rangeBadgeRect.getX()), int(rangeBadgeRect.getY()), 44, 18, juce::Justification::centred);
}

void LoboEQ4AudioProcessorEditor::drawSpectrum(juce::Graphics& g, juce::Rectangle<float> area)
{
    bool globalByp = audioProcessor.apvts.getRawParameterValue("global_bypass")->load() > 0.5f;
    if (!hasSignal || globalByp || (!specPre && !specPost && !specSC)) return;

    float tilt = float(specTiltSlider.getValue());
    double sr = audioProcessor.getCurrentSampleRate();

    auto sampleLow = [&](const std::array<float, LoboEQ4AudioProcessor::lowFftSize / 2>& lowArr, float freq)
    {
        float binF = freq * float(LoboEQ4AudioProcessor::lowFftSize) / float(sr);
        int b0 = juce::jlimit(0, int(lowArr.size()) - 2, int(binF));
        float frac = binF - float(b0);
        return lowArr[size_t(b0)] * (1.0f - frac) + lowArr[size_t(b0 + 1)] * frac;
    };

    auto buildAndDraw = [&](const std::array<float, LoboEQ4AudioProcessor::fftSize / 2>& data,
                            const std::array<float, LoboEQ4AudioProcessor::lowFftSize / 2>* lowPtr,
                            juce::Colour fillCol, juce::Colour strokeCol)
    {
        int resId = specResBox.getSelectedId();
        float pxStep = (resId == 1) ? 4.5f : (resId == 2 ? 2.5f : 1.5f);
        std::vector<juce::Point<float>> pts;
        for (float px = 0.0f; px <= area.getWidth(); px += pxStep)
        {
            float freq = xToFreq(area.getX() + px, area);
            float v = 0.0f;
            if (resId == 3 && lowPtr != nullptr && freq < 600.0f)
            {
                v = sampleLow(*lowPtr, freq);
            }
            else if (resId == 1)
            {
                float f0 = xToFreq(area.getX() + px - 6.0f, area), f1 = xToFreq(area.getX() + px + 6.0f, area);
                int b0 = juce::jlimit(1, int(data.size()) - 1, int(f0 * float(LoboEQ4AudioProcessor::fftSize) / float(sr)));
                int b1 = juce::jlimit(b0, int(data.size()) - 1, int(f1 * float(LoboEQ4AudioProcessor::fftSize) / float(sr)));
                float sum = 0.0f;
                for (int b = b0; b <= b1; ++b) sum += data[size_t(b)];
                v = sum / float(juce::jmax(1, b1 - b0 + 1));
            }
            else
            {
                float halfW = (resId == 2) ? 1.5f : 0.75f;
                float f0 = xToFreq(area.getX() + px - halfW, area), f1 = xToFreq(area.getX() + px + halfW, area);
                int b0 = juce::jlimit(1, int(data.size()) - 1, int(f0 * float(LoboEQ4AudioProcessor::fftSize) / float(sr)));
                int b1 = juce::jlimit(b0, int(data.size()) - 1, int(f1 * float(LoboEQ4AudioProcessor::fftSize) / float(sr)));
                for (int b = b0; b <= b1; ++b) v = juce::jmax(v, data[size_t(b)]);
            }

            float tiltOffset = (tilt * std::log2(freq / 1000.0f)) / 90.0f;
            float val = juce::jlimit(0.0f, 1.0f, v + tiltOffset);
            pts.push_back({ area.getX() + px, juce::jmap(val, 0.0f, 1.0f, area.getBottom(), area.getY()) });
        }
        if (pts.size() < 3) return;

        juce::Path strokePath;
        strokePath.startNewSubPath(pts[0]);
        for (size_t i = 1; i + 1 < pts.size(); ++i)
        {
            auto mid = (pts[i] + pts[i + 1]) * 0.5f;
            strokePath.quadraticTo(pts[i], mid);
        }
        strokePath.lineTo(pts.back());

        juce::Path fillPath(strokePath);
        fillPath.lineTo(area.getRight(), area.getBottom());
        fillPath.lineTo(area.getX(), area.getBottom());
        fillPath.closeSubPath();

        juce::ColourGradient grad(fillCol, area.getX(), area.getY(),
                                  fillCol.withAlpha(0.0f), area.getX(), area.getBottom(), false);
        g.setGradientFill(grad);
        g.fillPath(fillPath);
        g.setColour(strokeCol);
        g.strokePath(strokePath, juce::PathStrokeType(1.0f));
    };

    if (specSC)   buildAndDraw(scScopeData,  nullptr,          juce::Colour(0x36ef4444), juce::Colour(0x88ef4444));
    if (specCollision)
    {
        for (int k = 0; k + 1 < LoboEQ4AudioProcessor::SharedSpectrumHub::numBins; ++k)
        {
            float colV = collisionBins[size_t(k)];
            if (colV > 0.35f)
            {
                float f0 = 20.0f * std::pow(1000.0f, float(k) / float(LoboEQ4AudioProcessor::SharedSpectrumHub::numBins - 1));
                float f1 = 20.0f * std::pow(1000.0f, float(k + 1) / float(LoboEQ4AudioProcessor::SharedSpectrumHub::numBins - 1));
                float x0 = freqToX(f0, area), x1 = freqToX(f1, area);
                float alpha = juce::jlimit(0.08f, 0.38f, (colV - 0.35f) * 0.7f);
                g.setColour(juce::Colour(0xffef4444).withAlpha(alpha));
                g.fillRect(x0, area.getY() + 24.0f, juce::jmax(2.0f, x1 - x0), area.getHeight() - 52.0f);
            }
        }
    }
    if (specPre)  buildAndDraw(preScopeData, &lowPreScopeData, juce::Colours::white.withAlpha(0.06f), juce::Colours::white.withAlpha(0.18f));
    if (specPost) buildAndDraw(scopeData,    &lowScopeData,    juce::Colours::white.withAlpha(0.16f), juce::Colours::white.withAlpha(0.50f));
    if (grabActive)
    {
        buildAndDraw(grabScopeData, &grabLowScopeData, juce::Colour(0x22facc15), juce::Colour(0xddeab308));
        float gx = freqToX(grabFreq, area);
        int rId = specRangeBox.getSelectedId();
        float flDb = (rId == 1) ? -60.0f : (rId == 3 ? -120.0f : -90.0f);
        float normY = juce::jlimit(0.0f, 1.0f, juce::jmap(grabDb, flDb, 0.0f, 0.0f, 1.0f));
        float gy = juce::jmap(normY, 0.0f, 1.0f, area.getBottom(), area.getY());
        g.setColour(juce::Colour(0xfffacc15));
        g.fillEllipse(gx - 5.0f, gy - 5.0f, 10.0f, 10.0f);
        juce::String gLbl = (grabFreq >= 1000.0f ? juce::String(grabFreq / 1000.0f, 2) + "k" : juce::String(int(grabFreq))) + " Hz (" + juce::String(grabDb, 1) + " dB)";
        float lx = juce::jlimit(area.getX() + 6.0f, area.getRight() - 126.0f, gx - 60.0f);
        float ly = juce::jmax(area.getY() + 6.0f, gy - 26.0f);
        g.setColour(juce::Colour(0xe614161c));
        g.fillRoundedRectangle(lx, ly, 120.0f, 18.0f, 4.0f);
        g.setColour(juce::Colour(0xfffacc15));
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawText(gLbl, int(lx), int(ly), 120, 18, juce::Justification::centred);
    }
}

void LoboEQ4AudioProcessorEditor::drawEQCurves(juce::Graphics& g, juce::Rectangle<float> area)
{
    double sr = audioProcessor.getCurrentSampleRate();
    int numPts = int(area.getWidth() / 3.0f) + 2;
    std::vector<float> totalDb(size_t(numPts), 0.0f);
    float zeroY = dbToY(0.0f, area);
    bool anyActive = false;

    int soloIdx = audioProcessor.soloBand.load();
    for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
    {
        auto prefix = "band" + juce::String(b) + "_";
        if (audioProcessor.apvts.getRawParameterValue(prefix + "created")->load() < 0.5f) continue;

        anyActive = true;
        bool bypassed  = audioProcessor.apvts.getRawParameterValue(prefix + "bypassed")->load() > 0.5f;
        bool dimmedBySolo = (soloIdx >= 0 && soloIdx != b);
        float freq     = audioProcessor.apvts.getRawParameterValue(prefix + "freq")->load();
        float safeFreq = juce::jmin(freq, float(sr) * 0.45f);
        float gain     = audioProcessor.apvts.getRawParameterValue(prefix + "gain")->load();
        float q        = audioProcessor.apvts.getRawParameterValue(prefix + "q")->load();
        float dynRange = audioProcessor.apvts.getRawParameterValue(prefix + "dyn")->load();
        int type       = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "type")->load());
        int slopeIdx   = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "slope")->load());
        int place      = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "placement")->load());
        int numStages  = (type == 7) ? 2 : LoboEQ4AudioProcessor::slopeIndexToStages(slopeIdx);

        float dynOffset = bypassed ? 0.0f : audioProcessor.currentDynOffsetDb[b].load();
        float totalBandGain = juce::jlimit(-30.0f, 30.0f, gain + dynOffset);

        auto makeStageCoeff = [&](float gDb)
        {
            float gLin = juce::Decibels::decibelsToGain(gDb / float(numStages));
            float bellQ = (type == 0 && numStages > 1) ? juce::jmax(0.1f, q / std::pow(float(numStages), 0.35f)) : q;
            switch (type)
            {
                case 1: return juce::dsp::IIR::Coefficients<float>::makeLowShelf(sr, safeFreq, q, gLin);
                case 2: return juce::dsp::IIR::Coefficients<float>::makeHighShelf(sr, safeFreq, q, gLin);
                case 5: return juce::dsp::IIR::Coefficients<float>::makeNotch(sr, safeFreq, q);
                case 6: return juce::dsp::IIR::Coefficients<float>::makeBandPass(sr, safeFreq, q);
                case 8: return juce::dsp::IIR::Coefficients<float>::makeAllPass(sr, safeFreq, q);
                default: return juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, safeFreq, bellQ, gLin);
            }
        };

        auto staticCoeffs = makeStageCoeff(gain);
        auto dynCoeffs    = makeStageCoeff(totalBandGain);

        juce::Colour placeCol = (place == 1) ? juce::Colour(0xffeab308) : (place == 2) ? juce::Colour(0xff38bdf8)
                              : (place == 3) ? juce::Colour(0xff22c55e) : (place == 4) ? juce::Colour(0xfff43f5e) : bandColours[size_t(b)];
        auto col = bypassed ? juce::Colour(0xff6b7280) : placeCol;

        juce::Path curve, fillPath, dynFillPath;
        for (int idx = 0; idx < numPts; ++idx)
        {
            float px = float(idx * 3);
            float f = xToFreq(area.getX() + px, area);
            double magS = std::pow(staticCoeffs->getMagnitudeForFrequency(f, sr), double(numStages));
            double magD = std::pow(dynCoeffs->getMagnitudeForFrequency(f, sr), double(numStages));

            if (type == 3 || type == 4)
            {
                if (slopeIdx == 0)
                {
                    auto c = (type == 3)
                        ? juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(sr, safeFreq)
                        : juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass(sr, safeFreq);
                    magS = c->getMagnitudeForFrequency(f, sr);
                }
                else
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
                }
                magD = magS;
            }
            else if (type == 7)
            {
                float tiltQ = juce::jlimit(0.25f, 1.5f, q * 0.65f);
                auto cLoS = juce::dsp::IIR::Coefficients<float>::makeLowShelf(sr, safeFreq, tiltQ, juce::Decibels::decibelsToGain(-gain * 0.5f));
                auto cHiS = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sr, safeFreq, tiltQ, juce::Decibels::decibelsToGain(gain * 0.5f));
                magS = cLoS->getMagnitudeForFrequency(f, sr) * cHiS->getMagnitudeForFrequency(f, sr);
                auto cLoD = juce::dsp::IIR::Coefficients<float>::makeLowShelf(sr, safeFreq, tiltQ, juce::Decibels::decibelsToGain(-totalBandGain * 0.5f));
                auto cHiD = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sr, safeFreq, tiltQ, juce::Decibels::decibelsToGain(totalBandGain * 0.5f));
                magD = cLoD->getMagnitudeForFrequency(f, sr) * cHiD->getMagnitudeForFrequency(f, sr);
            }

            float dbS = juce::Decibels::gainToDecibels(float(magS), -viewRangeDb);
            float dbD = juce::Decibels::gainToDecibels(float(magD), -viewRangeDb);
            if (!bypassed) totalDb[size_t(idx)] += dbD;

            float x = area.getX() + px;
            float yS = dbToY(dbS, area);
            float yD = dbToY(dbD, area);
            if (idx == 0) { curve.startNewSubPath(x, yS); fillPath.startNewSubPath(x, yS); dynFillPath.startNewSubPath(x, yD); }
            else          { curve.lineTo(x, yS);          fillPath.lineTo(x, yS);          dynFillPath.lineTo(x, yD); }
        }

        fillPath.lineTo(area.getRight(), zeroY);
        fillPath.lineTo(area.getX(), zeroY);
        fillPath.closeSubPath();
        g.setColour(col.withAlpha((bypassed || dimmedBySolo) ? 0.03f : 0.14f));
        g.fillPath(fillPath);

        if (soloIdx == b)
        {
            juce::Path soloShadow;
            auto soloCoeff = juce::dsp::IIR::Coefficients<float>::makeBandPass(sr, safeFreq, juce::jmax(0.5f, q));
            for (int idx = 0; idx < numPts; ++idx)
            {
                float px = float(idx * 3);
                float f = xToFreq(area.getX() + px, area);
                float dbSolo = juce::Decibels::gainToDecibels(float(soloCoeff->getMagnitudeForFrequency(f, sr)), -viewRangeDb);
                float ySolo = dbToY(dbSolo, area);
                if (idx == 0) soloShadow.startNewSubPath(area.getX() + px, ySolo);
                else          soloShadow.lineTo(area.getX() + px, ySolo);
            }
            juce::Path soloFill(soloShadow);
            soloFill.lineTo(area.getRight(), area.getBottom());
            soloFill.lineTo(area.getX(), area.getBottom());
            soloFill.closeSubPath();
            g.setColour(juce::Colour(0x2838bdf8));
            g.fillPath(soloFill);
            g.setColour(juce::Colour(0xcc38bdf8));
            g.strokePath(soloShadow, juce::PathStrokeType(1.6f));
        }

        if (!bypassed && std::abs(dynRange) > 0.05f)
        {
            float densityVal = audioProcessor.apvts.getRawParameterValue(prefix + "density")->load();
            if (type == 0 && densityVal > 1.0f)
            {
                float bwOct = 1.4f / juce::jmax(0.25f, q);
                for (int sl = 0; sl < LoboEQ4AudioProcessor::numSpecSlices; ++sl)
                {
                    float slDb = audioProcessor.currentSpecSliceDb[size_t(b)][size_t(sl)].load();
                    if (std::abs(slDb) > 0.1f)
                    {
                        float f0 = safeFreq * std::pow(2.0f, ((float(sl) / float(LoboEQ4AudioProcessor::numSpecSlices)) - 0.5f) * bwOct);
                        float f1 = safeFreq * std::pow(2.0f, ((float(sl + 1) / float(LoboEQ4AudioProcessor::numSpecSlices)) - 0.5f) * bwOct);
                        float x0 = freqToX(f0, area), x1 = freqToX(f1, area);
                        float yS = dbToY(gain, area), yD = dbToY(gain + slDb, area);
                        g.setColour(juce::Colour(0xffa855f7).withAlpha(0.32f));
                        g.fillRect(juce::Rectangle<float>(x0, juce::jmin(yS, yD), juce::jmax(2.0f, x1 - x0), std::abs(yD - yS)));
                    }
                }
            }
            else
            {
                dynFillPath.lineTo(area.getRight(), zeroY);
                dynFillPath.lineTo(area.getX(), zeroY);
                dynFillPath.closeSubPath();
                g.setColour(juce::Colour(0xff38bdf8).withAlpha(0.16f));
                g.fillPath(dynFillPath);
            }
        }

        if (b == selectedBand && showBandPanel)
        {
            g.setColour(col.withAlpha(bypassed ? 0.4f : 0.85f));
            g.strokePath(curve, juce::PathStrokeType(1.6f));
        }

        bool isZeroNode = (type == 3 || type == 4 || type == 5 || type == 6 || type == 8);
        float bx = freqToX(freq, area);
        float by = isZeroNode ? zeroY : dbToY(gain, area);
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
    bool isByp = audioProcessor.apvts.getRawParameterValue(prefix + "bypassed")->load() > 0.5f;
    bool isSolo = (audioProcessor.soloBand.load() == selectedBand);

    bool isZeroNode = (type == 3 || type == 4 || type == 5 || type == 6 || type == 8);
    float bx = freqToX(freq, area);
    float by = isZeroNode ? dbToY(0.0f, area) : dbToY(gain, area);

    float pw = 176.0f, ph = 24.0f;
    float px = juce::jlimit(area.getX() + 8.0f, area.getRight() - pw - 8.0f, bx - pw * 0.5f);
    float py = (by > area.getY() + 50.0f) ? (by - 40.0f) : (by + 16.0f);

    g.setColour(juce::Colour(0xee14161c));
    g.fillRoundedRectangle(px, py, pw, ph, 5.0f);
    g.setColour(juce::Colours::white.withAlpha(0.18f));
    g.drawRoundedRectangle(px, py, pw, ph, 5.0f, 1.0f);

    juce::String fTxt = freq >= 1000.0f ? juce::String(freq / 1000.0f, 2) + "k" : juce::String(int(freq));
    juce::String gTxt = (gain >= 0 ? "+" : "") + juce::String(gain, 1) + "dB";
    juce::String qTxt = "Q" + juce::String(q, 2);

    g.setColour(juce::Colours::white.withAlpha(0.92f));
    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.drawText(fTxt + "  " + gTxt + "  " + qTxt, int(px + 6), int(py), int(pw - 64), int(ph), juce::Justification::left);

    miniSoloRect = { px + pw - 57.0f, py + 2.0f, 18.0f, ph - 4.0f };
    miniBypRect  = { px + pw - 38.0f, py + 2.0f, 18.0f, ph - 4.0f };
    miniDelRect  = { px + pw - 19.0f, py + 2.0f, 17.0f, ph - 4.0f };

    if (isSolo) { g.setColour(juce::Colour(0xff38bdf8)); g.fillRoundedRectangle(miniSoloRect, 3.0f); }
    if (isByp)  { g.setColour(juce::Colour(0xffeab308)); g.fillRoundedRectangle(miniBypRect, 3.0f); }

    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    g.setColour(isSolo ? juce::Colours::black : juce::Colour(0xffd1d5db));
    g.drawText("S", miniSoloRect.toNearestInt(), juce::Justification::centred);
    g.setColour(isByp ? juce::Colours::black : juce::Colour(0xffd1d5db));
    g.drawText("B", miniBypRect.toNearestInt(), juce::Justification::centred);
    g.setColour(juce::Colour(0xffef4444));
    g.drawText("X", miniDelRect.toNearestInt(), juce::Justification::centred);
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

void LoboEQ4AudioProcessorEditor::paint(juce::Graphics& g)
{
    juce::ColourGradient bg(juce::Colour(0xff1a171c), 0, 0, juce::Colour(0xff121014), 0, float(getHeight()), false);
    g.setGradientFill(bg);
    g.fillAll();

    g.setColour(juce::Colour(0xff1e1a20));
    g.fillRect(0, 0, getWidth(), 44);

    juce::Path wolf;
    wolf.startNewSubPath(16, 12); wolf.lineTo(22, 22); wolf.lineTo(26, 17);
    wolf.lineTo(30, 22); wolf.lineTo(36, 12); wolf.lineTo(33, 30);
    wolf.lineTo(26, 35); wolf.lineTo(19, 30); wolf.closeSubPath();
    g.setColour(juce::Colours::white.withAlpha(0.9f));
    g.strokePath(wolf, juce::PathStrokeType(1.6f));

    g.setFont(juce::FontOptions(17.0f, juce::Font::bold));
    g.drawText("LOBO", 44, 10, 62, 24, juce::Justification::left);
    g.setColour(juce::Colour(0xff9ca3af));
    g.setFont(juce::FontOptions(15.0f));
    g.drawText("EQ+", 104, 11, 44, 24, juce::Justification::left);

    juce::Rectangle<float> graphArea(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 88));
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

    if (isSketching && sketchPoints.size() > 1)
    {
        juce::Path sk;
        sk.startNewSubPath(sketchPoints[0]);
        for (size_t i = 1; i < sketchPoints.size(); ++i) sk.lineTo(sketchPoints[i]);
        g.setColour(juce::Colour(0xfff59e0b));
        g.strokePath(sk, juce::PathStrokeType(2.2f));
    }

    drawMeters(g, { float(getWidth() - 32), 54.0f, 18.0f, float(getHeight() - 94) });

    g.setColour(juce::Colour(0xff151217));
    g.fillRect(0, getHeight() - 34, getWidth(), 34);

    g.setColour(juce::Colour(0xff9ca3af));
    g.setFont(juce::FontOptions(12.0f, juce::Font::italic));
    g.drawText("Ander El Lobo", 0, getHeight() - 30, getWidth(), 26, juce::Justification::centred);

    g.setColour(juce::Colours::white.withAlpha(0.8f));
    g.setFont(juce::FontOptions(11.5f));
    g.drawText("Analyzer: Pre+Post", int(analyzerBtnRect.getX()), int(analyzerBtnRect.getY()),
               int(analyzerBtnRect.getWidth()), int(analyzerBtnRect.getHeight()), juce::Justification::centred);

    bool byp = audioProcessor.apvts.getRawParameterValue("global_bypass")->load() > 0.5f;
    g.setColour(byp ? juce::Colour(0xff6b7280) : juce::Colour(0xffeab308));
    g.drawEllipse(powerBtnRect.reduced(3.0f), 1.6f);
    g.drawVerticalLine(int(powerBtnRect.getCentreX()), powerBtnRect.getY() + 1.0f, powerBtnRect.getCentreY());

    float outDb = audioProcessor.apvts.getRawParameterValue("output_gain")->load();
    g.setColour(juce::Colours::white.withAlpha(0.85f));
    g.drawText(juce::String(outDb, 1) + " dB", int(outGainRect.getX()), int(outGainRect.getY()),
               int(outGainRect.getWidth()), int(outGainRect.getHeight()), juce::Justification::right);

    if (showBandPanel)
    {
        float pw = showDynSection ? 640.0f : 390.0f;
        float px = juce::jmax(16.0f, (float(getWidth()) - pw) * 0.5f);
        bandPanelPillRect = { px, float(getHeight() - 142), pw, 100.0f };
        g.setColour(juce::Colour(0xeb16181f));
        g.fillRoundedRectangle(bandPanelPillRect, 14.0f);
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        g.drawRoundedRectangle(bandPanelPillRect, 14.0f, 1.0f);

        g.setColour(juce::Colour(0xff9ca3af));
        g.setFont(juce::FontOptions(9.0f));
        g.drawText("FREQ", int(px + 124), int(bandPanelPillRect.getBottom() - 16), 58, 12, juce::Justification::centred);
        g.drawText("GAIN", int(px + 188), int(bandPanelPillRect.getBottom() - 16), 68, 12, juce::Justification::centred);
        g.drawText("Q",    int(px + 260), int(bandPanelPillRect.getBottom() - 16), 54, 12, juce::Justification::centred);
        if (showDynSection)
        {
            g.drawText("DYN",     int(px + 322), int(bandPanelPillRect.getBottom() - 16), 56, 12, juce::Justification::centred);
            g.drawText("ATK",     int(px + 382), int(bandPanelPillRect.getBottom() - 16), 54, 12, juce::Justification::centred);
            g.drawText("REL",     int(px + 440), int(bandPanelPillRect.getBottom() - 16), 54, 12, juce::Justification::centred);
            g.drawText("DENSITY", int(px + 498), int(bandPanelPillRect.getBottom() - 16), 56, 12, juce::Justification::centred);
        }
    }
    else
    {
        bandPanelPillRect = {};
    }

    if (showAnalyzerPopup)
    {
        juce::Rectangle<float> pop(analyzerBtnRect.getX() - 40.0f, float(getHeight() - 216), 246.0f, 176.0f);
        g.setColour(juce::Colour(0xf216181f));
        g.fillRoundedRectangle(pop, 8.0f);
        g.setColour(juce::Colours::white.withAlpha(0.15f));
        g.drawRoundedRectangle(pop, 8.0f, 1.0f);
        g.setColour(juce::Colour(0xff9ca3af));
        g.setFont(juce::FontOptions(10.0f));
        g.drawText("Resolution", int(pop.getX() + 10), int(pop.getY() + 12), 70, 20, juce::Justification::left);
        g.drawText("Speed",      int(pop.getX() + 10), int(pop.getY() + 40), 70, 20, juce::Justification::left);
        g.drawText("Range",      int(pop.getX() + 10), int(pop.getY() + 68), 70, 20, juce::Justification::left);
        g.drawText("Tilt",       int(pop.getX() + 10), int(pop.getY() + 96), 70, 20, juce::Justification::left);
    }
}

void LoboEQ4AudioProcessorEditor::resized()
{
    undoButton.setBounds(152, 10, 42, 24);
    redoButton.setBounds(196, 10, 42, 24);
    abButton.setBounds(244, 10, 40, 24);
    copyButton.setBounds(288, 10, 44, 24);
    prevPresetBtn.setBounds(338, 10, 24, 24);
    presetBox.setBounds(364, 10, 140, 24);
    nextPresetBtn.setBounds(506, 10, 24, 24);
    sketchButton.setBounds(536, 10, 56, 24);
    helpButton.setBounds(596, 10, 44, 24);
    helpBtnRect = helpButton.getBounds().toFloat();

    phaseBox.setBounds(12, getHeight() - 28, 126, 22);
    analyzerBtnRect = { float(getWidth() - 290), float(getHeight() - 28), 118.0f, 22.0f };
    powerBtnRect    = { float(getWidth() - 166), float(getHeight() - 28), 22.0f, 22.0f };
    autoGainBtn.setBounds(getWidth() - 140, getHeight() - 28, 52, 22);
    outGainRect     = { float(getWidth() - 82), float(getHeight() - 28), 70.0f, 22.0f };

    float pw = showDynSection ? 640.0f : 390.0f;
    int leftX = int(juce::jmax(16.0f, (float(getWidth()) - pw) * 0.5f)) + 14;
    int py = getHeight() - 128;

    bypassButton.setBounds(leftX, py + 2, 48, 20);
    scBandButton.setBounds(leftX + 52, py + 2, 44, 20);
    typeBox.setBounds(leftX, py + 24, 96, 18);
    slopeBox.setBounds(leftX, py + 44, 96, 18);
    placementBox.setBounds(leftX, py + 64, 96, 18);

    freqSlider.setBounds(leftX + 106, py - 8, 64, 74);
    gainSlider.setBounds(leftX + 170, py - 10, 72, 78);
    qSlider.setBounds(leftX + 244, py - 6, 58, 70);

    if (showDynSection)
    {
        dynSlider.setBounds(leftX + 306, py - 6, 60, 70);
        atkSlider.setBounds(leftX + 366, py - 4, 56, 66);
        relSlider.setBounds(leftX + 424, py - 4, 56, 66);
        densitySlider.setBounds(leftX + 482, py - 4, 58, 66);
        soloBandBtn.setBounds(leftX + 558, py + 6, 28, 20);
        deleteBandBtn.setBounds(leftX + 592, py + 6, 28, 20);
        dynToggleBtn.setBounds(leftX + 558, py + 32, 62, 20);
        splitBandBtn.setBounds(leftX + 558, py + 58, 62, 20);
    }
    else
    {
        soloBandBtn.setBounds(leftX + 312, py + 6, 28, 20);
        deleteBandBtn.setBounds(leftX + 346, py + 6, 28, 20);
        dynToggleBtn.setBounds(leftX + 312, py + 32, 62, 20);
        splitBandBtn.setBounds(leftX + 312, py + 58, 62, 20);
    }

    int popX = int(analyzerBtnRect.getX() - 40.0f);
    int popY = getHeight() - 216;
    specResBox.setBounds(popX + 86, popY + 10, 122, 22);
    specSpeedBox.setBounds(popX + 86, popY + 38, 122, 22);
    specRangeBox.setBounds(popX + 86, popY + 66, 122, 22);
    specTiltSlider.setBounds(popX + 50, popY + 94, 158, 22);
    specPreBtn.setBounds(popX + 12, popY + 132, 52, 24);
    specPostBtn.setBounds(popX + 68, popY + 132, 58, 24);
    specSCBtn.setBounds(popX + 130, popY + 132, 48, 24);
    specColBtn.setBounds(popX + 182, popY + 132, 52, 24);
}

void LoboEQ4AudioProcessorEditor::mouseDown(const juce::MouseEvent& e)
{
    if (powerBtnRect.contains(e.position))
    {
        if (auto* p = audioProcessor.apvts.getParameter("global_bypass"))
            p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
        repaint();
        return;
    }

    if (rangeBadgeRect.contains(e.position))
    {
        viewRangeDb = (viewRangeDb <= 6.5f) ? 12.0f : (viewRangeDb <= 13.0f ? 30.0f : 6.0f);
        repaint();
        return;
    }

    if (outGainRect.contains(e.position))
    {
        draggingOutGain = true;
        outGainDragStartY = e.position.y;
        outGainDragStartDb = audioProcessor.apvts.getRawParameterValue("output_gain")->load();
        return;
    }

    if (analyzerBtnRect.contains(e.position))
    {
        showAnalyzerPopup = !showAnalyzerPopup;
        specResBox.setVisible(showAnalyzerPopup);
        specSpeedBox.setVisible(showAnalyzerPopup);
        specRangeBox.setVisible(showAnalyzerPopup);
        specTiltSlider.setVisible(showAnalyzerPopup);
        specPreBtn.setVisible(showAnalyzerPopup);
        specPostBtn.setVisible(showAnalyzerPopup);
        specSCBtn.setVisible(showAnalyzerPopup);
        specColBtn.setVisible(showAnalyzerPopup);
        repaint();
        return;
    }

    if (showAnalyzerPopup)
    {
        juce::Rectangle<float> pop(analyzerBtnRect.getX() - 40.0f, float(getHeight() - 216), 246.0f, 176.0f);
        if (!pop.contains(e.position))
        {
            showAnalyzerPopup = false;
            specResBox.setVisible(false); specSpeedBox.setVisible(false);
            specRangeBox.setVisible(false); specTiltSlider.setVisible(false);
            specPreBtn.setVisible(false); specPostBtn.setVisible(false); specSCBtn.setVisible(false); specColBtn.setVisible(false);
            repaint();
        }
        return;
    }

    if (showBandPanel && bandPanelPillRect.contains(e.position))
        return;

    if (showBandPanel)
    {
        if (miniSoloRect.contains(e.position))
        {
            soloBandBtn.triggerClick();
            repaint();
            return;
        }
        if (miniBypRect.contains(e.position))
        {
            auto prefix = "band" + juce::String(selectedBand) + "_";
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "bypassed"))
                p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
            repaint();
            return;
        }
        if (miniDelRect.contains(e.position))
        {
            deleteBandBtn.triggerClick();
            return;
        }
    }

    juce::Rectangle<float> area(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 88));
    if (!area.contains(e.position)) return;

    draggingBand = -1;
    for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
    {
        auto prefix = "band" + juce::String(b) + "_";
        if (audioProcessor.apvts.getRawParameterValue(prefix + "created")->load() < 0.5f) continue;

        float bx = freqToX(audioProcessor.apvts.getRawParameterValue(prefix + "freq")->load(), area);
        int type = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "type")->load());
        bool isZeroNode = (type == 3 || type == 4 || type == 5 || type == 6 || type == 8);
        float by = isZeroNode ? dbToY(0.0f, area)
                              : dbToY(audioProcessor.apvts.getRawParameterValue(prefix + "gain")->load(), area);

        if (e.position.getDistanceFrom({ bx, by }) < 14.0f)
        {
            grabActive = false;
            audioProcessor.undoManager.beginNewTransaction("Move Band");
            draggingBand = b;
            selectBand(b);
            setBandPanelVisible(true);
            resized();
            return;
        }
    }

    if (grabActive)
    {
        float gx = freqToX(grabFreq, area);
        int rId = specRangeBox.getSelectedId();
        float flDb = (rId == 1) ? -60.0f : (rId == 3 ? -120.0f : -90.0f);
        float normY = juce::jlimit(0.0f, 1.0f, juce::jmap(grabDb, flDb, 0.0f, 0.0f, 1.0f));
        float gy = juce::jmap(normY, 0.0f, 1.0f, area.getBottom(), area.getY());
        if (e.position.getDistanceFrom({ gx, gy }) < 22.0f)
        {
            audioProcessor.undoManager.beginNewTransaction("Spectrum Grab");
            for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
            {
                auto prefix = "band" + juce::String(b) + "_";
                if (audioProcessor.apvts.getRawParameterValue(prefix + "created")->load() < 0.5f)
                {
                    if (auto* p = audioProcessor.apvts.getParameter(prefix + "freq"))      p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(10.0f, 20000.0f, grabFreq)));
                    if (auto* p = audioProcessor.apvts.getParameter(prefix + "gain"))      p->setValueNotifyingHost(p->convertTo0to1(0.0f));
                    if (auto* p = audioProcessor.apvts.getParameter(prefix + "q"))         p->setValueNotifyingHost(p->convertTo0to1(4.0f));
                    if (auto* p = audioProcessor.apvts.getParameter(prefix + "type"))      p->setValueNotifyingHost(0.0f);
                    if (auto* p = audioProcessor.apvts.getParameter(prefix + "slope"))     p->setValueNotifyingHost(p->convertTo0to1(1.0f));
                    if (auto* p = audioProcessor.apvts.getParameter(prefix + "placement")) p->setValueNotifyingHost(0.0f);
                    if (auto* p = audioProcessor.apvts.getParameter(prefix + "dyn"))       p->setValueNotifyingHost(p->convertTo0to1(0.0f));
                    if (auto* p = audioProcessor.apvts.getParameter(prefix + "bypassed"))  p->setValueNotifyingHost(0.0f);
                    if (auto* p = audioProcessor.apvts.getParameter(prefix + "sc"))        p->setValueNotifyingHost(0.0f);
                    if (auto* p = audioProcessor.apvts.getParameter(prefix + "created"))   p->setValueNotifyingHost(1.0f);
                    draggingBand = b;
                    grabActive = false;
                    selectBand(b);
                    setBandPanelVisible(true);
                    resized();
                    return;
                }
            }
        }
        grabActive = false;
    }

    if (sketchMode)
    {
        isSketching = true;
        sketchPoints.clear();
        sketchPoints.push_back(e.position);
        repaint();
        return;
    }

    setBandPanelVisible(false);
    isMarqueeSelecting = true;
    marqueeStart = e.position;
    marqueeRect = { e.position.x, e.position.y, 0.0f, 0.0f };
    multiSelectedBands.clear();
    repaint();
}

void LoboEQ4AudioProcessorEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (draggingOutGain)
    {
        float newDb = juce::jlimit(-96.0f, 24.0f, outGainDragStartDb + (outGainDragStartY - e.position.y) * 0.25f);
        if (auto* p = audioProcessor.apvts.getParameter("output_gain"))
            p->setValueNotifyingHost(p->convertTo0to1(newDb));
        repaint();
        return;
    }

    if (isSketching)
    {
        juce::Rectangle<float> area(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 88));
        if (area.contains(e.position) && (sketchPoints.empty() || e.position.getDistanceFrom(sketchPoints.back()) > 8.0f))
            sketchPoints.push_back(e.position);
        repaint();
        return;
    }

    if (isMarqueeSelecting)
    {
        marqueeRect = juce::Rectangle<float>(marqueeStart, e.position);
        multiSelectedBands.clear();
        juce::Rectangle<float> area(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 88));
        for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
        {
            auto prefix = "band" + juce::String(b) + "_";
            if (audioProcessor.apvts.getRawParameterValue(prefix + "created")->load() > 0.5f)
            {
                float f = audioProcessor.apvts.getRawParameterValue(prefix + "freq")->load();
                float g = audioProcessor.apvts.getRawParameterValue(prefix + "gain")->load();
                int t = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "type")->load());
                bool isZeroNode = (t == 3 || t == 4 || t == 5 || t == 6 || t == 8);
                float bx = freqToX(f, area);
                float by = isZeroNode ? dbToY(0.0f, area) : dbToY(g, area);
                if (marqueeRect.contains(bx, by))
                    multiSelectedBands.push_back(b);
            }
        }
        repaint();
        return;
    }

    if (draggingBand < 0) return;
    juce::Rectangle<float> area(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 88));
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
        if (auto* p = audioProcessor.apvts.getParameter(pfx + "gain")) p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(-30.0f, 30.0f, g)));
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
    if (outGainRect.contains(e.position))
    {
        if (auto* p = audioProcessor.apvts.getParameter("output_gain"))
            p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        repaint();
        return;
    }

    juce::Rectangle<float> area(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 88));
    if (!area.contains(e.position)) return;

    audioProcessor.undoManager.beginNewTransaction("Create Band");
    for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
    {
        auto prefix = "band" + juce::String(b) + "_";
        if (audioProcessor.apvts.getRawParameterValue(prefix + "created")->load() < 0.5f)
        {
            float freq = xToFreq(e.position.x, area);
            float gain = yToDb(e.position.y, area);
            int type = (freq < 45.0f) ? 3 : (freq > 16000.0f ? 4 : 0);

            if (auto* p = audioProcessor.apvts.getParameter(prefix + "freq"))      p->setValueNotifyingHost(p->convertTo0to1(freq));
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "gain"))      p->setValueNotifyingHost(p->convertTo0to1(type == 0 ? gain : 0.0f));
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "q"))         p->setValueNotifyingHost(p->convertTo0to1(0.75f));
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "type"))      p->setValueNotifyingHost(p->convertTo0to1(float(type)));
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "slope"))     p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "placement")) p->setValueNotifyingHost(0.0f);
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "dyn"))       p->setValueNotifyingHost(p->convertTo0to1(0.0f));
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "bypassed"))  p->setValueNotifyingHost(0.0f);
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "sc"))        p->setValueNotifyingHost(0.0f);
            if (auto* p = audioProcessor.apvts.getParameter(prefix + "created"))   p->setValueNotifyingHost(1.0f);

            selectBand(b);
            setBandPanelVisible(true);
            resized();
            break;
        }
    }
}

void LoboEQ4AudioProcessorEditor::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (!showBandPanel) return;
    auto prefix = "band" + juce::String(selectedBand) + "_";
    if (auto* qParam = audioProcessor.apvts.getParameter(prefix + "q"))
    {
        float curQ = audioProcessor.apvts.getRawParameterValue(prefix + "q")->load();
        float newQ = juce::jlimit(0.1f, 18.0f, curQ + wheel.deltaY * 1.5f);
        qParam->setValueNotifyingHost(qParam->convertTo0to1(newQ));
    }
}

void LoboEQ4AudioProcessorEditor::mouseMove(const juce::MouseEvent& e)
{
    if (e.position.getDistanceFrom(lastMousePos) > 6.0f)
    {
        lastMousePos = e.position;
        hoverStartMs = juce::Time::getMillisecondCounterHiRes();
        if (grabActive)
        {
            juce::Rectangle<float> area(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 88));
            float gx = freqToX(grabFreq, area);
            if (std::abs(e.position.x - gx) > 48.0f || !area.contains(e.position))
                grabActive = false;
        }
    }
}

void LoboEQ4AudioProcessorEditor::mouseExit(const juce::MouseEvent&)
{
    hoverStartMs = 0.0;
    grabActive = false;
    repaint();
}

void LoboEQ4AudioProcessorEditor::mouseUp(const juce::MouseEvent&)
{
    draggingOutGain = false;
    draggingBand = -1;
    if (isSketching)
    {
        isSketching = false;
        if (sketchPoints.size() >= 3)
        {
            juce::Rectangle<float> area(8.0f, 54.0f, float(getWidth() - 48), float(getHeight() - 88));
            audioProcessor.undoManager.beginNewTransaction("EQ Sketch");
            std::vector<juce::Point<float>> sorted = sketchPoints;
            std::sort(sorted.begin(), sorted.end(), [](auto& a, auto& b) { return a.x < b.x; });
            int maxNew = 5;
            size_t step = juce::jmax<size_t>(1, sorted.size() / size_t(maxNew));
            for (size_t i = 0; i < sorted.size() && maxNew > 0; i += step)
            {
                float f = xToFreq(sorted[i].x, area);
                float g = yToDb(sorted[i].y, area);
                if (std::abs(g) < 0.8f) continue;
                for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
                {
                    auto pfx = "band" + juce::String(b) + "_";
                    if (audioProcessor.apvts.getRawParameterValue(pfx + "created")->load() < 0.5f)
                    {
                        if (auto* p = audioProcessor.apvts.getParameter(pfx + "freq")) p->setValueNotifyingHost(p->convertTo0to1(f));
                        if (auto* p = audioProcessor.apvts.getParameter(pfx + "gain")) p->setValueNotifyingHost(p->convertTo0to1(g));
                        if (auto* p = audioProcessor.apvts.getParameter(pfx + "q")) p->setValueNotifyingHost(p->convertTo0to1(1.1f));
                        if (auto* p = audioProcessor.apvts.getParameter(pfx + "type")) p->setValueNotifyingHost(0.0f);
                        if (auto* p = audioProcessor.apvts.getParameter(pfx + "slope")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
                        if (auto* p = audioProcessor.apvts.getParameter(pfx + "placement")) p->setValueNotifyingHost(0.0f);
                        if (auto* p = audioProcessor.apvts.getParameter(pfx + "dyn")) p->setValueNotifyingHost(p->convertTo0to1(0.0f));
                        if (auto* p = audioProcessor.apvts.getParameter(pfx + "bypassed")) p->setValueNotifyingHost(0.0f);
                        if (auto* p = audioProcessor.apvts.getParameter(pfx + "created")) p->setValueNotifyingHost(1.0f);
                        selectBand(b);
                        --maxNew;
                        break;
                    }
                }
            }
        }
        sketchPoints.clear();
        sketchMode = false;
        sketchButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff232630));
        sketchButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white.withAlpha(0.88f));
        repaint();
    }
    if (isMarqueeSelecting)
    {
        isMarqueeSelecting = false;
        repaint();
    }
}
