#include "PluginEditor.h"
#include <cmath>

void AKULookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                           const juce::Colour&, bool isHighlighted, bool isDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (1.5f);
    auto accent = isTrapMode ? juce::Colour::fromRGB (57, 255, 20) : juce::Colour::fromRGB (195, 32, 22);
    bool toggled = button.getToggleState();

    auto bgTop = toggled ? accent.darker (0.45f) : (isTrapMode ? juce::Colour::fromRGB (24, 28, 26) : juce::Colour::fromRGB (34, 26, 22));
    auto bgBot = toggled ? accent.darker (0.75f) : (isTrapMode ? juce::Colour::fromRGB (10, 14, 12) : juce::Colour::fromRGB (18, 13, 11));

    if (isDown)            { bgTop = bgTop.darker (0.3f); }
    else if (isHighlighted){ bgTop = bgTop.brighter (0.18f); }

    g.setGradientFill (juce::ColourGradient (bgTop, 0, bounds.getY(), bgBot, 0, bounds.getBottom(), false));
    g.fillRoundedRectangle (bounds, 6.0f);

    g.setColour (toggled ? accent : accent.withAlpha (isHighlighted ? 0.9f : 0.6f));
    g.drawRoundedRectangle (bounds, 6.0f, toggled ? 2.0f : 1.4f);
}

void AKULookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPos, const float rotaryStartAngle,
                                       const float rotaryEndAngle, juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
    auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    auto centre = bounds.getCentre();
    auto angle  = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    auto neonMain = isTrapMode ? juce::Colour::fromRGB (57, 255, 20)   : juce::Colour::fromRGB (225, 42, 25);
    auto neonHot  = isTrapMode ? juce::Colour::fromRGB (255, 25, 110)  : juce::Colour::fromRGB (255, 190, 30);

    // 24 Segmentli Canlı Gain LED Halkası
    const int numLeds = 24;
    const float ledR = radius * 0.94f;
    for (int i = 0; i < numLeds; ++i)
    {
        float norm = (float) i / (float) (numLeds - 1);
        float a = rotaryStartAngle + norm * (rotaryEndAngle - rotaryStartAngle) - juce::MathConstants<float>::halfPi;
        float lx = centre.x + std::cos (a) * ledR;
        float ly = centre.y + std::sin (a) * ledR;

        bool isParamOn = (norm <= sliderPos);
        bool isGainLit = (norm <= liveGainLevel);

        if (isGainLit)
        {
            auto c = (norm > 0.78f) ? neonHot : neonMain;
            g.setColour (c.withAlpha (0.35f));
            g.fillEllipse (lx - 4.8f, ly - 4.8f, 9.6f, 9.6f);
            g.setColour (c);
            g.fillEllipse (lx - 2.5f, ly - 2.5f, 5.0f, 5.0f);
        }
        else if (isParamOn)
        {
            g.setColour (neonMain.withAlpha (0.65f));
            g.fillEllipse (lx - 2.2f, ly - 2.2f, 4.4f, 4.4f);
        }
        else
        {
            g.setColour (isTrapMode ? juce::Colour::fromRGB (42, 46, 44) : juce::Colour::fromRGB (95, 82, 68));
            g.fillEllipse (lx - 1.7f, ly - 1.7f, 3.4f, 3.4f);
        }
    }

    // Dövme Obsidyen / Bronz Knob Gövdesi
    auto knobR = radius * 0.73f;
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (centre.x - knobR + 2.0f, centre.y - knobR + 3.0f, knobR * 2.0f, knobR * 2.0f);

    juce::ColourGradient grad (juce::Colour::fromRGB (58, 52, 50), centre.x, centre.y - knobR,
                               juce::Colour::fromRGB (14, 12, 12), centre.x, centre.y + knobR, false);
    g.setGradientFill (grad);
    g.fillEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f);

    g.setColour (neonMain.withAlpha (0.65f));
    g.drawEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f, 1.6f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-2.2f, -knobR * 0.86f, 4.4f, knobR * 0.48f, 2.0f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    g.setColour (isTrapMode ? juce::Colours::white : juce::Colour::fromRGB (255, 225, 165));
    g.fillPath (pointer);
}

// --- InteractiveEQView ---
InteractiveEQView::InteractiveEQView (AKUVocalStripProcessor& proc) : processor (proc) { scopeData.fill (-80.0f); }

void InteractiveEQView::updateSpectrum()
{
    if (processor.nextFFTBlockReady.load())
    {
        window.multiplyWithWindowingTable (processor.fftData.data(), AKUVocalStripProcessor::fftSize);
        forwardFFT.performFrequencyOnlyForwardTransform (processor.fftData.data());
        for (size_t i = 0; i < scopeData.size(); ++i)
        {
            float mag = processor.fftData[i] / (float) (AKUVocalStripProcessor::fftSize / 2);
            float db  = juce::Decibels::gainToDecibels (mag + 1e-6f);
            scopeData[i] = scopeData[i] * 0.72f + db * 0.28f;
        }
        processor.nextFFTBlockReady.store (false);
    }
}

float InteractiveEQView::freqToX (float freq) const
{
    float norm = std::log10 (juce::jlimit (30.0f, 18000.0f, freq) / 30.0f) / std::log10 (18000.0f / 30.0f);
    return 24.0f + norm * ((float) getWidth() - 48.0f);
}
float InteractiveEQView::xToFreq (float x) const
{
    float norm = juce::jlimit (0.0f, 1.0f, (x - 24.0f) / ((float) getWidth() - 48.0f));
    return 30.0f * std::pow (18000.0f / 30.0f, norm);
}
float InteractiveEQView::gainToY (float gainDb) const
{
    float norm = (15.0f - juce::jlimit (-15.0f, 15.0f, gainDb)) / 30.0f;
    return 20.0f + norm * ((float) getHeight() - 46.0f);
}
float InteractiveEQView::yToGain (float y) const
{
    float norm = juce::jlimit (0.0f, 1.0f, (y - 20.0f) / ((float) getHeight() - 46.0f));
    return 15.0f - norm * 30.0f;
}

void InteractiveEQView::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colour::fromRGB (14, 12, 12));
    g.fillRoundedRectangle (bounds, 10.0f);

    auto accent = isTrapMode ? juce::Colour::fromRGB (57, 255, 20) : juce::Colour::fromRGB (240, 65, 30);

    const float gridFreqs[] = { 60, 120, 250, 500, 1000, 2000, 4000, 8000, 16000 };
    for (float f : gridFreqs)
    {
        float x = freqToX (f);
        g.setColour (juce::Colour::fromRGB (42, 38, 38));
        g.drawVerticalLine ((int) x, 16.0f, (float) getHeight() - 24.0f);
        g.setColour (juce::Colour::fromRGB (145, 138, 128));
        g.setFont (10.5f);
        auto txt = (f >= 1000.0f) ? juce::String (f / 1000.0f, 0) + "k" : juce::String ((int) f);
        g.drawText (txt, (int) x - 18, getHeight() - 20, 36, 16, juce::Justification::centred);
    }

    // Canlı Ham Ses FFT Spektrumu
    juce::Path specPath;
    const float bottomY = (float) getHeight() - 24.0f;
    specPath.startNewSubPath (24.0f, bottomY);
    const float sr = (float) processor.getActiveSampleRate();
    for (int px = 24; px <= getWidth() - 24; px += 3)
    {
        float f = xToFreq ((float) px);
        int bin = juce::jlimit (1, (int) scopeData.size() - 1, (int) (f * (float) AKUVocalStripProcessor::fftSize / sr));
        float db = juce::jlimit (-75.0f, 0.0f, scopeData[(size_t) bin]);
        float py = bottomY - ((db + 75.0f) / 75.0f) * (bottomY - 22.0f);
        specPath.lineTo ((float) px, py);
    }
    specPath.lineTo ((float) getWidth() - 24.0f, bottomY);
    specPath.closeSubPath();
    g.setColour (accent.withAlpha (0.22f));
    g.fillPath (specPath);
    g.setColour (accent.withAlpha (0.60f));
    g.strokePath (specPath, juce::PathStrokeType (1.2f));

    g.setColour (juce::Colour::fromRGB (95, 90, 88));
    g.drawHorizontalLine ((int) gainToY (0.0f), 20.0f, (float) getWidth() - 20.0f);

    // Low-Cut Çizgisi
    float hpfHz = processor.apvts.getRawParameterValue ("EQ_HPF")->load();
    float hpfX  = freqToX (hpfHz);
    g.setColour (juce::Colour::fromRGB (255, 190, 40).withAlpha (0.65f));
    g.drawVerticalLine ((int) hpfX, 18.0f, bottomY);

    // 8 Bandın Eğrisi
    juce::Path curve;
    for (int px = 24; px <= getWidth() - 24; px += 4)
    {
        float f = xToFreq ((float) px);
        float totalDb = 0.0f;
        if (f < hpfHz) totalDb -= 12.0f * std::log2 (hpfHz / juce::jmax (20.0f, f));
        for (int b = 0; b < 8; ++b)
        {
            auto idx = juce::String (b);
            float bf = processor.apvts.getRawParameterValue ("EQ" + idx + "_FREQ")->load();
            float bg = processor.apvts.getRawParameterValue ("EQ" + idx + "_GAIN")->load();
            float bq = processor.apvts.getRawParameterValue ("EQ" + idx + "_Q")->load();
            float octDiff = std::log2 (f / bf);
            totalDb += bg * std::exp (-octDiff * octDiff * bq * bq * 2.2f);
        }
        float py = gainToY (totalDb);
        if (px == 24) curve.startNewSubPath ((float) px, py);
        else          curve.lineTo ((float) px, py);
    }
    g.setColour (juce::Colours::white);
    g.strokePath (curve, juce::PathStrokeType (2.2f));

    for (int b = 0; b < 8; ++b)
    {
        auto idx = juce::String (b);
        float bx = freqToX (processor.apvts.getRawParameterValue ("EQ" + idx + "_FREQ")->load());
        float by = gainToY (processor.apvts.getRawParameterValue ("EQ" + idx + "_GAIN")->load());
        bool sel = (b == selectedBand);

        g.setColour (sel ? juce::Colours::white : accent);
        g.fillEllipse (bx - 9.0f, by - 9.0f, 18.0f, 18.0f);
        g.setColour (juce::Colours::black);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String (b + 1), (int) bx - 9, (int) by - 9, 18, 18, juce::Justification::centred);
    }

    auto sIdx = juce::String (selectedBand);
    float sf = processor.apvts.getRawParameterValue ("EQ" + sIdx + "_FREQ")->load();
    float sg = processor.apvts.getRawParameterValue ("EQ" + sIdx + "_GAIN")->load();
    float sq = processor.apvts.getRawParameterValue ("EQ" + sIdx + "_Q")->load();
    g.setColour (juce::Colour::fromRGB (235, 225, 205));
    g.setFont (12.0f);
    g.drawText ("HPF: " + juce::String ((int) hpfHz) + "Hz  |  BAND " + juce::String (selectedBand + 1) + ": "
                + juce::String ((int) sf) + "Hz, " + juce::String (sg, 1) + "dB, Q=" + juce::String (sq, 2) + " (Scroll=Q)",
                24, 5, getWidth() - 48, 18, juce::Justification::right);
}

void InteractiveEQView::mouseDown (const juce::MouseEvent& e)
{
    float bestDist = 30.0f;
    for (int b = 0; b < 8; ++b)
    {
        auto idx = juce::String (b);
        float bx = freqToX (processor.apvts.getRawParameterValue ("EQ" + idx + "_FREQ")->load());
        float by = gainToY (processor.apvts.getRawParameterValue ("EQ" + idx + "_GAIN")->load());
        float d = e.position.getDistanceFrom ({ bx, by });
        if (d < bestDist) { bestDist = d; selectedBand = b; }
    }
    mouseDrag (e);
}

void InteractiveEQView::mouseDrag (const juce::MouseEvent& e)
{
    auto idx = juce::String (selectedBand);
    if (auto* pF = processor.apvts.getParameter ("EQ" + idx + "_FREQ"))
        pF->setValueNotifyingHost (pF->convertTo0to1 (xToFreq (e.position.x)));
    if (auto* pG = processor.apvts.getParameter ("EQ" + idx + "_GAIN"))
        pG->setValueNotifyingHost (pG->convertTo0to1 (yToGain (e.position.y)));
    repaint();
}

void InteractiveEQView::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    auto idx = juce::String (selectedBand);
    if (auto* pQ = processor.apvts.getParameter ("EQ" + idx + "_Q"))
    {
        float cur = processor.apvts.getRawParameterValue ("EQ" + idx + "_Q")->load();
        pQ->setValueNotifyingHost (pQ->convertTo0to1 (juce::jlimit (0.3f, 8.0f, cur + wheel.deltaY * 1.5f)));
        repaint();
    }
}

// --- AKUVocalStripEditor ---
AKUVocalStripEditor::AKUVocalStripEditor (AKUVocalStripProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p), eqView (p)
{
    setSize (860, 560);
    setLookAndFeel (&akuLookAndFeel);

    setupKnob (driveSlider,  driveLabel,  "DRIVE");
    setupKnob (presSlider,   presLabel,   "PRESENCE");
    setupKnob (mudSlider,    mudLabel,    "MUD ANC");
    setupKnob (harshSlider,  harshLabel,  "HARSH ANC");
    setupKnob (derevSlider,  derevLabel,  "ROOM CLEAN");
    setupKnob (hpfSlider,    hpfLabel,    "LOW CUT");
    setupKnob (compSlider,   compLabel,   "COMP");
    setupKnob (airSlider,    airLabel,    "AIR");
    setupKnob (outSlider,    outLabel,    "OUTPUT");
    setupKnob (widerSlider,  widerLabel,  "WIDER");
    setupKnob (delaySlider,  delayLabel,  "DELAY");
    setupKnob (reverbSlider, reverbLabel, "REVERB");

    driveAtt  = std::make_unique<SliderAtt> (audioProcessor.apvts, "DRIVE",     driveSlider);
    presAtt   = std::make_unique<SliderAtt> (audioProcessor.apvts, "PRESENCE",  presSlider);
    mudAtt    = std::make_unique<SliderAtt> (audioProcessor.apvts, "MUD_ANC",   mudSlider);
    harshAtt  = std::make_unique<SliderAtt> (audioProcessor.apvts, "HARSH_ANC", harshSlider);
    derevAtt  = std::make_unique<SliderAtt> (audioProcessor.apvts, "DEREVERB",  derevSlider);
    hpfAtt    = std::make_unique<SliderAtt> (audioProcessor.apvts, "EQ_HPF",    hpfSlider);
    compAtt   = std::make_unique<SliderAtt> (audioProcessor.apvts, "COMP",      compSlider);
    airAtt    = std::make_unique<SliderAtt> (audioProcessor.apvts, "AIR",       airSlider);
    outAtt    = std::make_unique<SliderAtt> (audioProcessor.apvts, "OUTPUT",    outSlider);
    widerAtt  = std::make_unique<SliderAtt> (audioProcessor.apvts, "WIDER",     widerSlider);
    delayAtt  = std::make_unique<SliderAtt> (audioProcessor.apvts, "DELAY",     delaySlider);
    reverbAtt = std::make_unique<SliderAtt> (audioProcessor.apvts, "REVERB",    reverbSlider);

    modeButton.setClickingTogglesState (true);
    modeButton.setButtonText ("ANALOG SCROLL");
    addAndMakeVisible (modeButton);
    modeAtt = std::make_unique<ButtonAtt> (audioProcessor.apvts, "MODE", modeButton);

    eqDynButton.setClickingTogglesState (true);
    eqDynButton.setButtonText ("DYNAMIC EQ");
    addAndMakeVisible (eqDynButton);
    eqDynAtt = std::make_unique<ButtonAtt> (audioProcessor.apvts, "EQ_DYN", eqDynButton);

    learnButton.setButtonText ("AKU LEARN (30s)");
    learnButton.onClick = [this] {
        if (audioProcessor.isLearningActive()) audioProcessor.stopLearningAndApply();
        else audioProcessor.startLearning();
    };
    addAndMakeVisible (learnButton);

    backButton.setButtonText ("< BACK TO SCROLL");
    backButton.onClick = [this] { setPage (Page::Main); };
    addAndMakeVisible (backButton);

    auto setupOpenBtn = [this](juce::TextButton& btn, Page target) {
        btn.setButtonText ("OPEN MODULE");
        btn.onClick = [this, target] { setPage (target); };
        addAndMakeVisible (btn);
    };
    setupOpenBtn (openPreampBtn, Page::Preamp);
    setupOpenBtn (openEqBtn,     Page::EQ);
    setupOpenBtn (openDynBtn,    Page::Dynamics);
    setupOpenBtn (openFxBtn,     Page::SpaceFX);

    revTypeBox.addItemList ({
        "SHORT: Tight Booth", "SHORT: Slap Room", "SHORT: 90s Wood Studio", "SHORT: Dry Ambience",
        "MED: Vintage Plate", "MED: Warm Chamber", "MED: NY Concrete", "MED: Golden Club",
        "LARGE: Atlanta Dark Hall", "LARGE: Cathedral Adlib", "LARGE: Deep Space Cave", "LARGE: Infinite Shimmer"
    }, 1);
    addAndMakeVisible (revTypeBox);
    revTypeAtt = std::make_unique<ComboAtt> (audioProcessor.apvts, "REV_TYPE", revTypeBox);

    addAndMakeVisible (eqView);
    setPage (Page::Main);
    startTimerHz (30);
}

AKUVocalStripEditor::~AKUVocalStripEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AKUVocalStripEditor::setupKnob (juce::Slider& slider, juce::Label& label, const juce::String& name)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 18);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, juce::Colour::fromRGB (235, 225, 205));
    addAndMakeVisible (slider);

    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    label.setColour (juce::Label::textColourId, juce::Colour::fromRGB (245, 235, 215));
    addAndMakeVisible (label);
}

void AKUVocalStripEditor::setPage (Page p)
{
    currentPage = p;
    const bool isMain = (p == Page::Main);
    backButton.setVisible (!isMain);

    openPreampBtn.setVisible (isMain);
    openEqBtn.setVisible (isMain);
    openDynBtn.setVisible (isMain);
    openFxBtn.setVisible (isMain);

    juce::Component* all[] = {
        &driveSlider, &driveLabel, &presSlider, &presLabel, &mudSlider, &mudLabel,
        &harshSlider, &harshLabel, &derevSlider, &derevLabel, &hpfSlider, &hpfLabel,
        &compSlider, &compLabel, &airSlider, &airLabel, &outSlider, &outLabel,
        &widerSlider, &widerLabel, &delaySlider, &delayLabel, &reverbSlider, &reverbLabel,
        &revTypeBox, &eqView, &eqDynButton
    };
    for (auto* c : all) c->setVisible (false);

    if (isMain)
    {
        driveSlider.setVisible (true);  driveLabel.setVisible (true);
        mudSlider.setVisible (true);    mudLabel.setVisible (true);
        compSlider.setVisible (true);   compLabel.setVisible (true);
        reverbSlider.setVisible (true); reverbLabel.setVisible (true);
    }
    else if (p == Page::Preamp)
    {
        driveSlider.setVisible (true); driveLabel.setVisible (true);
        presSlider.setVisible (true);  presLabel.setVisible (true);
        airSlider.setVisible (true);   airLabel.setVisible (true);
        outSlider.setVisible (true);   outLabel.setVisible (true);
    }
    else if (p == Page::EQ)
    {
        eqView.setVisible (true);
        eqDynButton.setVisible (true);
        hpfSlider.setVisible (true);   hpfLabel.setVisible (true);
        mudSlider.setVisible (true);   mudLabel.setVisible (true);
        harshSlider.setVisible (true); harshLabel.setVisible (true);
        derevSlider.setVisible (true); derevLabel.setVisible (true);
    }
    else if (p == Page::Dynamics)
    {
        compSlider.setVisible (true);  compLabel.setVisible (true);
        derevSlider.setVisible (true); derevLabel.setVisible (true);
        outSlider.setVisible (true);   outLabel.setVisible (true);
    }
    else if (p == Page::SpaceFX)
    {
        reverbSlider.setVisible (true); reverbLabel.setVisible (true);
        revTypeBox.setVisible (true);
        delaySlider.setVisible (true);  delayLabel.setVisible (true);
        widerSlider.setVisible (true);  widerLabel.setVisible (true);
    }

    resized();
    repaint();
}

void AKUVocalStripEditor::timerCallback()
{
    smoothedGR = smoothedGR * 0.70f + audioProcessor.currentGR.load() * 0.30f;
    smoothedIn = smoothedIn * 0.65f + audioProcessor.inputLevel.load() * 0.35f;
    akuLookAndFeel.liveGainLevel = juce::jmax (smoothedIn, smoothedGR);
    flamePhase += 0.22f;

    if (currentPage == Page::EQ)
        eqView.updateSpectrum();

    if (audioProcessor.isLearningActive())
        learnButton.setButtonText ("LISTENING " + juce::String ((int) (audioProcessor.getLearnProgress() * 100.0f)) + "%");
    else
        learnButton.setButtonText ("AKU LEARN (30s)");

    const bool trap = audioProcessor.apvts.getRawParameterValue ("MODE")->load() > 0.5f;
    if (akuLookAndFeel.isTrapMode != trap)
    {
        akuLookAndFeel.isTrapMode = trap;
        eqView.isTrapMode = trap;
        modeButton.setButtonText (trap ? "TRAP SCROLL" : "ANALOG SCROLL");
    }
    repaint();
}

void AKUVocalStripEditor::drawParchmentBackground (juce::Graphics& g, bool trapMode)
{
    if (!trapMode)
    {
        // Eski Japon Parşömeni (Sıcak kağıt tonları + kenar yanıkları)
        g.setGradientFill (juce::ColourGradient (
            juce::Colour::fromRGB (214, 194, 158), 0, 0,
            juce::Colour::fromRGB (172, 148, 112), 0, (float) getHeight(), false));
        g.fillAll();

        // Parşömen doku çizgileri
        g.setColour (juce::Colour::fromRGB (120, 95, 65).withAlpha (0.12f));
        for (int y = 0; y < getHeight(); y += 6)
            g.drawHorizontalLine (y, 0.0f, (float) getWidth());

        // Üst ve alt ahşap rulo çubukları
        g.setColour (juce::Colour::fromRGB (48, 32, 22));
        g.fillRect (0, 0, getWidth(), 10);
        g.fillRect (0, getHeight() - 10, getWidth(), 10);
    }
    else
    {
        // Lanetli/Yanmış Karanlık Parşömen (Trap Mod)
        g.setGradientFill (juce::ColourGradient (
            juce::Colour::fromRGB (24, 22, 20), 0, 0,
            juce::Colour::fromRGB (12, 15, 13), 0, (float) getHeight(), false));
        g.fillAll();

        g.setColour (juce::Colour::fromRGB (57, 255, 20).withAlpha (0.04f));
        for (int y = 0; y < getHeight(); y += 6)
            g.drawHorizontalLine (y, 0.0f, (float) getWidth());

        g.setColour (juce::Colour::fromRGB (12, 28, 16));
        g.fillRect (0, 0, getWidth(), 10);
        g.fillRect (0, getHeight() - 10, getWidth(), 10);
    }
}

void AKUVocalStripEditor::drawFieryAku (juce::Graphics& g, juce::Rectangle<float> area, float fireIntensity, bool trapMode)
{
    auto cx = area.getCentreX();
    auto cy = area.getCentreY() + 18.0f;
    float flare = 1.0f + fireIntensity * 0.65f;

    auto outerFlame = trapMode ? juce::Colour::fromRGB (57, 255, 20)  : juce::Colour::fromRGB (235, 35, 15);
    auto innerFlame = trapMode ? juce::Colour::fromRGB (255, 30, 100) : juce::Colour::fromRGB (255, 195, 25);

    for (float side : { -1.0f, 1.0f })
    {
        float w1 = std::sin (flamePhase + side) * 5.0f * flare;
        float w2 = std::cos (flamePhase * 1.4f - side) * 6.0f * flare;

        // Aku Boynuz Silüeti
        juce::Path horn;
        horn.startNewSubPath (cx + side * 40.0f, cy - 12.0f);
        horn.lineTo (cx + side * 112.0f, cy - 56.0f);
        horn.lineTo (cx + side * 136.0f, cy - 22.0f);
        horn.lineTo (cx + side * 88.0f, cy + 6.0f);
        horn.closeSubPath();
        g.setColour (juce::Colour::fromRGB (12, 10, 10));
        g.fillPath (horn);

        // Dış Alev Katmanı (Gain vurdukça yükselir ve dalgalanır)
        juce::Path browOuter;
        browOuter.startNewSubPath (cx + side * 10.0f, cy - 8.0f);
        browOuter.lineTo (cx + side * 44.0f, cy - (34.0f * flare) + w1);
        browOuter.lineTo (cx + side * 66.0f, cy - (56.0f * flare) + w2);
        browOuter.lineTo (cx + side * 80.0f, cy - (28.0f * flare) - w1);
        browOuter.lineTo (cx + side * 104.0f, cy - (48.0f * flare) + w2);
        browOuter.lineTo (cx + side * 86.0f, cy - 8.0f);
        browOuter.lineTo (cx + side * 18.0f, cy + 5.0f);
        browOuter.closeSubPath();

        g.setColour (outerFlame.withAlpha (0.35f + fireIntensity * 0.4f));
        g.strokePath (browOuter, juce::PathStrokeType (7.0f));
        g.setColour (outerFlame.withAlpha (0.90f));
        g.fillPath (browOuter);

        // İç Parlak Kor Alev Katmanı
        juce::Path browInner;
        browInner.startNewSubPath (cx + side * 18.0f, cy - 5.0f);
        browInner.lineTo (cx + side * 52.0f, cy - (24.0f * flare) + w2 * 0.6f);
        browInner.lineTo (cx + side * 72.0f, cy - (38.0f * flare) - w1 * 0.6f);
        browInner.lineTo (cx + side * 82.0f, cy - 10.0f);
        browInner.closeSubPath();
        g.setColour (innerFlame.withAlpha (0.75f + fireIntensity * 0.25f));
        g.fillPath (browInner);

        // Keskin Aku Gözü
        juce::Path eye;
        eye.startNewSubPath (cx + side * 16.0f, cy + 12.0f);
        eye.lineTo (cx + side * 70.0f, cy - 6.0f);
        eye.lineTo (cx + side * 56.0f, cy + 20.0f);
        eye.lineTo (cx + side * 22.0f, cy + 22.0f);
        eye.closeSubPath();
        g.setColour (juce::Colour::fromRGB (225, 15, 20).brighter (fireIntensity * 0.8f));
        g.fillPath (eye);

        // Parlayan Gözbebeği
        g.setColour (juce::Colour::fromRGB (255, 245, 130));
        g.fillEllipse (cx + side * 39.0f - 4.5f, cy + 6.0f, 9.0f, 9.0f);
    }
}

void AKUVocalStripEditor::drawNeonLed (juce::Graphics& g, float x, float y, float level, juce::Colour col)
{
    g.setColour (juce::Colour::fromRGB (24, 22, 22));
    g.fillEllipse (x, y, 12.0f, 12.0f);
    if (level > 0.04f)
    {
        g.setColour (col.withAlpha (level * 0.45f));
        g.fillEllipse (x - 4.0f, y - 4.0f, 20.0f, 20.0f);
        g.setColour (col.withAlpha (juce::jlimit (0.35f, 1.0f, level)));
        g.fillEllipse (x + 1.5f, y + 1.5f, 9.0f, 9.0f);
    }
}

void AKUVocalStripEditor::paint (juce::Graphics& g)
{
    const bool trap = akuLookAndFeel.isTrapMode;
    drawParchmentBackground (g, trap);

    auto accent = trap ? juce::Colour::fromRGB (57, 255, 20) : juce::Colour::fromRGB (185, 28, 18);
    auto inkCol = trap ? juce::Colour::fromRGB (57, 255, 20) : juce::Colour::fromRGB (28, 18, 14);

    // Başlık (Samurai Mührü Stili)
    g.setColour (inkCol);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText ("AKU!", 26, 20, 140, 32, juce::Justification::left);

    g.setColour (trap ? juce::Colour::fromRGB (170, 185, 175) : juce::Colour::fromRGB (75, 55, 42));
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText ("SAMURAI SCROLL SUITE v5", 26, 54, 210, 16, juce::Justification::left);

    float firePower = juce::jmax (smoothedGR, smoothedIn * 0.85f);
    drawFieryAku (g, juce::Rectangle<float> (280.0f, 14.0f, 300.0f, 118.0f), firePower, trap);

    if (currentPage == Page::Main)
    {
        const char* titles[4] = { "PREAMP", "8-BAND EQ", "DYNAMICS", "SPACE FX" };
        const float leds[4] = { smoothedIn, audioProcessor.eqActivity.load(), smoothedGR, audioProcessor.fxActivity.load() };

        for (int i = 0; i < 4; ++i)
        {
            auto card = juce::Rectangle<float> (24.0f + (float) i * 205.0f, 154.0f, 195.0f, 375.0f);
            g.setColour (trap ? juce::Colour::fromRGB (16, 18, 17).withAlpha (0.92f)
                              : juce::Colour::fromRGB (28, 22, 18).withAlpha (0.88f));
            g.fillRoundedRectangle (card, 12.0f);
            g.setColour (accent.withAlpha (0.65f));
            g.drawRoundedRectangle (card, 12.0f, 2.0f);

            g.setColour (juce::Colour::fromRGB (245, 235, 215));
            g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
            g.drawText (titles[i], (int) card.getX() + 14, (int) card.getY() + 16, 130, 20, juce::Justification::left);
            drawNeonLed (g, card.getRight() - 26.0f, card.getY() + 20.0f, leds[i], accent);
        }
    }
    else
    {
        auto panel = juce::Rectangle<float> (22.0f, 148.0f, (float) getWidth() - 44.0f, 388.0f);
        g.setColour (trap ? juce::Colour::fromRGB (14, 16, 15).withAlpha (0.94f)
                          : juce::Colour::fromRGB (26, 20, 17).withAlpha (0.92f));
        g.fillRoundedRectangle (panel, 12.0f);
        g.setColour (accent.withAlpha (0.75f));
        g.drawRoundedRectangle (panel, 12.0f, 2.0f);
    }
}

void AKUVocalStripEditor::resized()
{
    modeButton.setBounds  (getWidth() - 175, 22, 150, 34);
    learnButton.setBounds (getWidth() - 175, 64, 150, 30);
    backButton.setBounds  (26, 86, 155, 32);

    if (currentPage == Page::Main)
    {
        juce::Slider* s[4] = { &driveSlider, &mudSlider, &compSlider, &reverbSlider };
        juce::Label*  l[4] = { &driveLabel,  &mudLabel,  &compLabel,  &reverbLabel };
        juce::TextButton* b[4] = { &openPreampBtn, &openEqBtn, &openDynBtn, &openFxBtn };

        for (int i = 0; i < 4; ++i)
        {
            int cx = 24 + i * 205;
            l[i]->setBounds (cx + 22, 216, 150, 22);
            s[i]->setBounds (cx + 22, 240, 150, 175);
            b[i]->setBounds (cx + 32, 462, 130, 38);
        }
    }
    else if (currentPage == Page::Preamp)
    {
        juce::Slider* s[4] = { &driveSlider, &presSlider, &airSlider, &outSlider };
        juce::Label*  l[4] = { &driveLabel,  &presLabel,  &airLabel,  &outLabel };
        for (int i = 0; i < 4; ++i)
        {
            int x = 85 + i * 180;
            l[i]->setBounds (x, 225, 150, 22);
            s[i]->setBounds (x, 250, 150, 175);
        }
    }
    else if (currentPage == Page::EQ)
    {
        eqView.setBounds (38, 162, getWidth() - 76, 200);
        eqDynButton.setBounds (44, 376, 125, 34);

        juce::Slider* s[4] = { &hpfSlider, &mudSlider, &harshSlider, &derevSlider };
        juce::Label*  l[4] = { &hpfLabel,  &mudLabel,  &harshLabel,  &derevLabel };
        for (int i = 0; i < 4; ++i)
        {
            int x = 195 + i * 160;
            l[i]->setBounds (x, 372, 130, 18);
            s[i]->setBounds (x, 392, 130, 125);
        }
    }
    else if (currentPage == Page::Dynamics)
    {
        juce::Slider* s[3] = { &compSlider, &derevSlider, &outSlider };
        juce::Label*  l[3] = { &compLabel,  &derevLabel,  &outLabel };
        for (int i = 0; i < 3; ++i)
        {
            int x = 145 + i * 205;
            l[i]->setBounds (x, 225, 160, 22);
            s[i]->setBounds (x, 250, 160, 175);
        }
    }
    else if (currentPage == Page::SpaceFX)
    {
        revTypeBox.setBounds (240, 174, 380, 36);
        juce::Slider* s[3] = { &reverbSlider, &delaySlider, &widerSlider };
        juce::Label*  l[3] = { &reverbLabel,  &delayLabel,  &widerLabel };
        for (int i = 0; i < 3; ++i)
        {
            int x = 145 + i * 205;
            l[i]->setBounds (x, 248, 160, 22);
            s[i]->setBounds (x, 274, 160, 175);
        }
    }
}
