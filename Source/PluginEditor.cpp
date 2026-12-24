#include "PluginEditor.h"
#include <cmath>

namespace
{
    const std::array<juce::Colour, 12> bandColours {
        juce::Colour(0xffeab308), juce::Colour(0xffc026d3), juce::Colour(0xff38bdf8), juce::Colour(0xff10b981),
        juce::Colour(0xfff97316), juce::Colour(0xffec4899), juce::Colour(0xff6366f1), juce::Colour(0xff14b8a6),
        juce::Colour(0xfffacc15), juce::Colour(0xffa855f7), juce::Colour(0xff0ea5e9), juce::Colour(0xff22c55e)
    };
}

LoboEQ4AudioProcessorEditor::LoboEQ4AudioProcessorEditor(LoboEQ4AudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setSize(1020, 620);

    auto setupKnob = [](juce::Slider& s, juce::Label& l, const juce::String& text)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 16);
        s.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffeab308));
        s.setColour(juce::Slider::thumbColourId, juce::Colours::white);
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        l.setText(text, juce::dontSendNotification);
        l.setJustificationType(juce::Justification::centred);
        l.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        l.setColour(juce::Label::textColourId, juce::Colour(0xff9ca3af));
    };

    setupKnob(freqSlider, freqLabel, "FREQ");
    setupKnob(gainSlider, gainLabel, "GAIN");
    setupKnob(qSlider, qLabel, "Q");

    addAndMakeVisible(freqSlider); addAndMakeVisible(freqLabel);
    addAndMakeVisible(gainSlider); addAndMakeVisible(gainLabel);
    addAndMakeVisible(qSlider);    addAndMakeVisible(qLabel);

    typeBox.addItemList({ "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut" }, 1);
    addAndMakeVisible(typeBox);
    addAndMakeVisible(activeButton);
    addAndMakeVisible(prevBandBtn);
    addAndMakeVisible(nextBandBtn);

    prevBandBtn.onClick = [this] { selectBand((selectedBand + LoboEQ4AudioProcessor::numBands - 1) % LoboEQ4AudioProcessor::numBands); };
    nextBandBtn.onClick = [this] { selectBand((selectedBand + 1) % LoboEQ4AudioProcessor::numBands); };

    selectBand(0);
    startTimerHz(30);
}

void LoboEQ4AudioProcessorEditor::selectBand(int band)
{
    selectedBand = juce::jlimit(0, LoboEQ4AudioProcessor::numBands - 1, band);
    auto prefix = "band" + juce::String(selectedBand) + "_";

    freqAtt.reset(); gainAtt.reset(); qAtt.reset(); typeAtt.reset(); activeAtt.reset();

    freqAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "freq", freqSlider);
    gainAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "gain", gainSlider);
    qAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, prefix + "q", qSlider);
    typeAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.apvts, prefix + "type", typeBox);
    activeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts, prefix + "active", activeButton);

    freqSlider.setColour(juce::Slider::rotarySliderFillColourId, bandColours[selectedBand]);
    gainSlider.setColour(juce::Slider::rotarySliderFillColourId, bandColours[selectedBand]);
    repaint();
}

void LoboEQ4AudioProcessorEditor::timerCallback()
{
    if (audioProcessor.nextFFTBlockReady.load())
    {
        std::fill(fftWork.begin(), fftWork.end(), 0.0f);
        std::copy(audioProcessor.fftData.begin(), audioProcessor.fftData.end(), fftWork.begin());
        window.multiplyWithWindowingTable(fftWork.data(), LoboEQ4AudioProcessor::fftSize);
        forwardFFT.performFrequencyOnlyForwardTransform(fftWork.data());

        float maxVal = 0.0f;
        for (size_t i = 0; i < scopeData.size(); ++i)
        {
            float db = juce::Decibels::gainToDecibels(fftWork[i] / float(LoboEQ4AudioProcessor::fftSize), -100.0f);
            float norm = juce::jmap(db, -100.0f, 0.0f, 0.0f, 1.0f);
            scopeData[i] = scopeData[i] * 0.7f + norm * 0.3f;
            maxVal = juce::jmax(maxVal, scopeData[i]);
        }
        hasSignal = (maxVal > 0.005f);
        audioProcessor.nextFFTBlockReady.store(false);
    }
    repaint();
}

float LoboEQ4AudioProcessorEditor::freqToX(float freq, juce::Rectangle<float> area) const
{
    float norm = (std::log10(juce::jlimit(20.0f, 20000.0f, freq)) - std::log10(20.0f)) / (std::log10(20000.0f) - std::log10(20.0f));
    return area.getX() + norm * area.getWidth();
}

float LoboEQ4AudioProcessorEditor::xToFreq(float x, juce::Rectangle<float> area) const
{
    float norm = juce::jlimit(0.0f, 1.0f, (x - area.getX()) / area.getWidth());
    return 20.0f * std::pow(1000.0f, norm);
}

float LoboEQ4AudioProcessorEditor::dbToY(float db, juce::Rectangle<float> area) const
{
    return juce::jmap(juce::jlimit(-18.0f, 18.0f, db), 18.0f, -18.0f, area.getY(), area.getBottom());
}

float LoboEQ4AudioProcessorEditor::yToDb(float y, juce::Rectangle<float> area) const
{
    return juce::jmap(juce::jlimit(area.getY(), area.getBottom(), y), area.getY(), area.getBottom(), 18.0f, -18.0f);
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
    g.setColour(juce::Colours::white.withAlpha(0.85f));
    g.strokePath(p, juce::PathStrokeType(1.4f));
}

void LoboEQ4AudioProcessorEditor::drawGrid(juce::Graphics& g, juce::Rectangle<float> area)
{
    const std::array<float, 10> freqs { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    const std::array<const char*, 10> labels { "20", "50", "100", "200", "500", "1k", "2k", "5k", "10k", "20k" };

    g.setFont(juce::FontOptions(11.0f));
    for (size_t i = 0; i < freqs.size(); ++i)
    {
        float x = freqToX(freqs[i], area);
        g.setColour(juce::Colours::white.withAlpha(0.06f));
        g.drawVerticalLine(int(x), area.getY(), area.getBottom());
        g.setColour(juce::Colour(0xff9ca3af));
        g.drawText(labels[i], int(x - 16), int(area.getBottom() + 4), 32, 16, juce::Justification::centred);
    }

    for (int db = -12; db <= 12; db += 3)
    {
        float y = dbToY(float(db), area);
        g.setColour(db == 0 ? juce::Colour(0xff38bdf8).withAlpha(0.35f) : juce::Colours::white.withAlpha(0.06f));
        g.drawHorizontalLine(int(y), area.getX(), area.getRight());
        if (db != 0)
        {
            g.setColour(juce::Colour(0xffeab308).withAlpha(0.7f));
            g.drawText((db > 0 ? "+" : "") + juce::String(db), int(area.getRight() - 34), int(y - 8), 30, 16, juce::Justification::right);
        }
    }
}

void LoboEQ4AudioProcessorEditor::drawSpectrum(juce::Graphics& g, juce::Rectangle<float> area)
{
    if (!hasSignal) return;

    juce::Path p;
    p.startNewSubPath(area.getX(), area.getBottom());
    double sr = audioProcessor.getCurrentSampleRate();
    for (size_t i = 1; i < scopeData.size(); ++i)
    {
        float freq = float(i) * float(sr) / float(LoboEQ4AudioProcessor::fftSize);
        if (freq < 20.0f || freq > 20000.0f) continue;
        float x = freqToX(freq, area);
        float y = juce::jmap(scopeData[i], 0.0f, 1.0f, area.getBottom(), area.getY());
        p.lineTo(x, y);
    }
    p.lineTo(area.getRight(), area.getBottom());
    p.closeSubPath();

    g.setColour(juce::Colours::white.withAlpha(0.08f));
    g.fillPath(p);
    g.setColour(juce::Colours::white.withAlpha(0.3f));
    g.strokePath(p, juce::PathStrokeType(1.0f));
}

void LoboEQ4AudioProcessorEditor::drawEQCurves(juce::Graphics& g, juce::Rectangle<float> area)
{
    float zeroY = dbToY(0.0f, area);
    double sr = audioProcessor.getCurrentSampleRate();

    for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
    {
        auto prefix = "band" + juce::String(b) + "_";
        bool active = audioProcessor.apvts.getRawParameterValue(prefix + "active")->load() > 0.5f;
        if (!active) continue;

        float freq = audioProcessor.apvts.getRawParameterValue(prefix + "freq")->load();
        float gain = audioProcessor.apvts.getRawParameterValue(prefix + "gain")->load();
        float q = audioProcessor.apvts.getRawParameterValue(prefix + "q")->load();
        int type = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "type")->load());

        float gainLin = juce::Decibels::decibelsToGain(gain);
        juce::dsp::IIR::Coefficients<float>::Ptr coeffs;
        switch (type)
        {
            case 1: coeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(sr, freq, q, gainLin); break;
            case 2: coeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sr, freq, q, gainLin); break;
            case 3: coeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(sr, freq, q); break;
            case 4: coeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(sr, freq, q); break;
            default: coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, freq, q, gainLin); break;
        }

        juce::Path curve;
        juce::Path fill;
        fill.startNewSubPath(area.getX(), zeroY);
        for (int px = 0; px <= int(area.getWidth()); px += 3)
        {
            float f = xToFreq(area.getX() + px, area);
            double mag = coeffs->getMagnitudeForFrequency(f, sr);
            float db = juce::Decibels::gainToDecibels(float(mag), -18.0f);
            float y = dbToY(db, area);
            if (px == 0) curve.startNewSubPath(area.getX() + px, y);
            else         curve.lineTo(area.getX() + px, y);
            fill.lineTo(area.getX() + px, y);
        }
        fill.lineTo(area.getRight(), zeroY);
        fill.closeSubPath();

        auto col = bandColours[b];
        g.setColour(col.withAlpha(0.18f));
        g.fillPath(fill);
        g.setColour(col);
        g.strokePath(curve, juce::PathStrokeType(b == selectedBand ? 2.2f : 1.3f));

        float bx = freqToX(freq, area);
        float by = (type == 3 || type == 4) ? zeroY : dbToY(gain, area);
        g.setColour(col.withAlpha(0.35f));
        g.fillEllipse(bx - 10, by - 10, 20, 20);
        g.setColour(col);
        g.fillEllipse(bx - 5, by - 5, 10, 10);
        if (b == selectedBand)
        {
            g.setColour(juce::Colours::white);
            g.drawEllipse(bx - 7, by - 7, 14, 14, 1.5f);
        }
    }
}

void LoboEQ4AudioProcessorEditor::drawMeters(juce::Graphics& g, juce::Rectangle<float> area)
{
    float l = juce::jlimit(0.0f, 1.0f, audioProcessor.outPeakL.load());
    float r = juce::jlimit(0.0f, 1.0f, audioProcessor.outPeakR.load());
    g.setColour(juce::Colour(0xff111318));
    g.fillRoundedRectangle(area, 3.0f);

    auto drawBar = [&](float level, float x)
    {
        float h = level * area.getHeight();
        g.setColour(juce::Colour(0xff84cc16));
        g.fillRect(x, area.getBottom() - h, 5.0f, h);
    };
    drawBar(l, area.getX() + 3);
    drawBar(r, area.getX() + 10);
}

void LoboEQ4AudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff121317));

    g.setColour(juce::Colour(0xff1a1c22));
    g.fillRect(0, 0, getWidth(), 44);
    drawWolfLogo(g, { 16.0f, 10.0f, 24.0f, 24.0f });
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(17.0f, juce::Font::bold));
    g.drawText("LOBO EQ4", 48, 10, 120, 24, juce::Justification::left);
    g.setColour(juce::Colour(0xff9ca3af));
    g.setFont(juce::FontOptions(13.0f));
    g.drawText("Equalize 4", 0, 10, getWidth(), 24, juce::Justification::centred);

    auto graphArea = getLocalBounds().toFloat().reduced(24, 56).withTrimmedRight(28).withTrimmedBottom(86);
    drawGrid(g, graphArea);
    drawSpectrum(g, graphArea);
    drawEQCurves(g, graphArea);
    drawMeters(g, { float(getWidth() - 26), graphArea.getY(), 18.0f, graphArea.getHeight() });

    auto pill = juce::Rectangle<float>(float(getWidth() / 2 - 220), float(getHeight() - 134), 440.0f, 92.0f);
    g.setColour(juce::Colour(0xff1e2028).withAlpha(0.95f));
    g.fillRoundedRectangle(pill, 16.0f);
    g.setColour(juce::Colours::white.withAlpha(0.12f));
    g.drawRoundedRectangle(pill, 16.0f, 1.0f);

    g.setColour(juce::Colour(0xff16181d));
    g.fillRect(0, getHeight() - 32, getWidth(), 32);
    g.setColour(juce::Colour(0xff9ca3af));
    g.setFont(juce::FontOptions(12.0f));
    g.drawText("Natural Phase   |   Master   |   Analyzer: Pre+Post", 20, getHeight() - 28, 400, 24, juce::Justification::left);
}

void LoboEQ4AudioProcessorEditor::resized()
{
    int cx = getWidth() / 2;
    int py = getHeight() - 126;

    activeButton.setBounds(cx - 205, py + 4, 48, 22);
    typeBox.setBounds(cx - 205, py + 34, 92, 24);

    freqSlider.setBounds(cx - 100, py, 64, 62);
    freqLabel.setBounds(cx - 100, py + 62, 64, 14);

    gainSlider.setBounds(cx - 28, py - 4, 72, 68);
    gainLabel.setBounds(cx - 28, py + 64, 72, 14);

    qSlider.setBounds(cx + 52, py, 64, 62);
    qLabel.setBounds(cx + 52, py + 62, 64, 14);

    prevBandBtn.setBounds(cx + 135, py + 12, 28, 24);
    nextBandBtn.setBounds(cx + 168, py + 12, 28, 24);
}

void LoboEQ4AudioProcessorEditor::mouseDown(const juce::MouseEvent& e)
{
    auto area = getLocalBounds().toFloat().reduced(24, 56).withTrimmedRight(28).withTrimmedBottom(86);
    draggingBand = -1;
    for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
    {
        auto prefix = "band" + juce::String(b) + "_";
        if (audioProcessor.apvts.getRawParameterValue(prefix + "active")->load() < 0.5f) continue;

        float bx = freqToX(audioProcessor.apvts.getRawParameterValue(prefix + "freq")->load(), area);
        int type = static_cast<int>(audioProcessor.apvts.getRawParameterValue(prefix + "type")->load());
        float by = (type == 3 || type == 4) ? dbToY(0.0f, area)
                                            : dbToY(audioProcessor.apvts.getRawParameterValue(prefix + "gain")->load(), area);
        if (e.position.getDistanceFrom({ bx, by }) < 16.0f)
        {
            draggingBand = b;
            selectBand(b);
            break;
        }
    }
}

void LoboEQ4AudioProcessorEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (draggingBand < 0) return;
    auto area = getLocalBounds().toFloat().reduced(24, 56).withTrimmedRight(28).withTrimmedBottom(86);
    auto prefix = "band" + juce::String(draggingBand) + "_";

    if (auto* fParam = audioProcessor.apvts.getParameter(prefix + "freq"))
        fParam->setValueNotifyingHost(fParam->convertTo0to1(xToFreq(e.position.x, area)));
    if (auto* gParam = audioProcessor.apvts.getParameter(prefix + "gain"))
        gParam->setValueNotifyingHost(gParam->convertTo0to1(yToDb(e.position.y, area)));
}

void LoboEQ4AudioProcessorEditor::mouseDoubleClick(const juce::MouseEvent& e)
{
    auto area = getLocalBounds().toFloat().reduced(24, 56).withTrimmedRight(28).withTrimmedBottom(86);
    if (!area.contains(e.position)) return;

    for (int b = 0; b < LoboEQ4AudioProcessor::numBands; ++b)
    {
        auto prefix = "band" + juce::String(b) + "_";
        if (audioProcessor.apvts.getRawParameterValue(prefix + "active")->load() < 0.5f)
        {
            if (auto* fParam = audioProcessor.apvts.getParameter(prefix + "freq"))
                fParam->setValueNotifyingHost(fParam->convertTo0to1(xToFreq(e.position.x, area)));
            if (auto* gParam = audioProcessor.apvts.getParameter(prefix + "gain"))
                gParam->setValueNotifyingHost(gParam->convertTo0to1(yToDb(e.position.y, area)));
            if (auto* aParam = audioProcessor.apvts.getParameter(prefix + "active"))
                aParam->setValueNotifyingHost(1.0f);
            selectBand(b);
            break;
        }
    }
}