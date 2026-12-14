#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"

class AKULookAndFeel : public juce::LookAndFeel_V4
{
public:
    bool isTrapMode = false;
    float liveGainLevel = 0.0f;

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, const float rotaryStartAngle,
                           const float rotaryEndAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override;
};

class InteractiveEQView : public juce::Component
{
public:
    explicit InteractiveEQView (AKUVocalStripProcessor& proc);
    bool isTrapMode = false;

    void updateSpectrum();
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    float freqToX (float freq) const;
    float xToFreq (float x) const;
    float gainToY (float gainDb) const;
    float yToGain (float y) const;

    AKUVocalStripProcessor& processor;
    juce::dsp::FFT forwardFFT { AKUVocalStripProcessor::fftOrder };
    juce::dsp::WindowingFunction<float> window { AKUVocalStripProcessor::fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, AKUVocalStripProcessor::fftSize / 2> scopeData {};
    int selectedBand = 0;
};

class AKUVocalStripEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AKUVocalStripEditor (AKUVocalStripProcessor&);
    ~AKUVocalStripEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    enum class Page { Main, Preamp, EQ, Dynamics, SpaceFX };

    void timerCallback() override;
    void setPage (Page p);
    void setupKnob (juce::Slider& slider, juce::Label& label, const juce::String& name);
    void drawParchmentBackground (juce::Graphics& g, bool trapMode);
    void drawFieryAku (juce::Graphics& g, juce::Rectangle<float> area, float fireIntensity, bool trapMode);
    void drawNeonLed (juce::Graphics& g, float x, float y, float level, juce::Colour col);

    AKUVocalStripProcessor& audioProcessor;
    AKULookAndFeel akuLookAndFeel;
    Page currentPage = Page::Main;

    juce::TextButton modeButton, learnButton, backButton, eqDynButton;
    juce::TextButton openPreampBtn, openEqBtn, openDynBtn, openFxBtn;

    juce::Slider driveSlider, presSlider, mudSlider, harshSlider, derevSlider, hpfSlider;
    juce::Slider compSlider, airSlider, outSlider, widerSlider, delaySlider, reverbSlider;
    juce::Label  driveLabel,  presLabel,  mudLabel,  harshLabel,  derevLabel,  hpfLabel;
    juce::Label  compLabel,   airLabel,   outLabel,  widerLabel,  delayLabel,  reverbLabel;

    juce::ComboBox revTypeBox;
    InteractiveEQView eqView;

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    std::unique_ptr<SliderAtt> driveAtt, presAtt, mudAtt, harshAtt, derevAtt, hpfAtt;
    std::unique_ptr<SliderAtt> compAtt, airAtt, outAtt, widerAtt, delayAtt, reverbAtt;
    std::unique_ptr<ButtonAtt> modeAtt, eqDynAtt;
    std::unique_ptr<ComboAtt>  revTypeAtt;

    float smoothedGR = 0.0f;
    float smoothedIn = 0.0f;
    float flamePhase = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AKUVocalStripEditor)
};
