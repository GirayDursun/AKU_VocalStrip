#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include <vector>

class AKUVocalStripProcessor : public juce::AudioProcessor
{
public:
    AKUVocalStripProcessor();
    ~AKUVocalStripProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AKU Vocal Strip"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void startLearning();
    void stopLearningAndApply();
    bool isLearningActive() const { return isLearning.load(); }
    float getLearnProgress() const { return learnProgress.load(); }

    static constexpr int fftOrder = 11;
    static constexpr int fftSize  = 1 << fftOrder;

    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float> currentGR      { 0.0f };
    std::atomic<float> inputLevel     { 0.0f };
    std::atomic<float> eqActivity     { 0.0f };
    std::atomic<float> fxActivity     { 0.0f };
    std::atomic<float> learnedMudHz   { 250.0f };
    std::atomic<float> learnedHarshHz { 3500.0f };

    std::array<float, fftSize * 2> fftData {};
    std::atomic<bool> nextFFTBlockReady { false };
    double getActiveSampleRate() const { return currentSampleRate; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    void pushNextSampleIntoFifo (float sample) noexcept;

    double currentSampleRate = 44100.0;

    std::array<float, fftSize> fifo {};
    int fifoIndex = 0;

    // Filtreler + 8 Bantlı EQ (Dinamik destekli)
    juce::dsp::StateVariableTPTFilter<float> hpfFilter;
    juce::dsp::StateVariableTPTFilter<float> mudFilter;
    juce::dsp::StateVariableTPTFilter<float> harshFilter;
    juce::dsp::IIR::Filter<float> presenceFilter[2];
    juce::dsp::IIR::Filter<float> airFilter[2];
    juce::dsp::IIR::Filter<float> eqFilters[8][2];
    float eqDynEnv = 0.0f;

    // 30sn AKU LEARN
    static constexpr int kLearnBands = 12;
    const float learnFreqs[kLearnBands] = {
        160.0f, 210.0f, 260.0f, 320.0f, 420.0f, 550.0f,
        1200.0f, 2200.0f, 2900.0f, 3600.0f, 4500.0f, 5800.0f
    };
    juce::dsp::StateVariableTPTFilter<float> learnFilters[kLearnBands];
    std::array<double, kLearnBands> learnEnergy {};
    std::atomic<bool> isLearning { false };
    std::atomic<float> learnProgress { 0.0f };
    int learnSampleCount = 0;
    int learnMaxSamples = 44100 * 30;
    float roomNoiseFloor = 0.002f;

    // Zarf takipçileri
    float mudEnv[2] = { 0.0f, 0.0f };
    float harshEnv[2] = { 0.0f, 0.0f };
    float compEnv[2] = { 0.0f, 0.0f };
    float dereverbEnv[2] = { 0.0f, 0.0f };

    // Space FX
    std::vector<float> widerBuf;
    int widerWrite = 0;
    std::vector<float> delayBuf[2];
    int delayWrite = 0;
    float delayLP[2] = { 0.0f, 0.0f };
    juce::dsp::Reverb reverb;
    juce::AudioBuffer<float> reverbTempBuf;

    juce::SmoothedValue<float> modeSmooth;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AKUVocalStripProcessor)
};
