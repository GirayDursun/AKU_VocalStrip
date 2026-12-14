#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

AKUVocalStripProcessor::AKUVocalStripProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameters())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout AKUVocalStripProcessor::createParameters()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "MODE", "Mode", juce::StringArray { "ANALOG", "TRAP" }, 0));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        "EQ_DYN", "Dynamic EQ", false));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "EQ_HPF", "Low Cut", juce::NormalisableRange<float> (20.0f, 250.0f, 1.0f, 0.5f), 85.0f));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "REV_TYPE", "Reverb Type", juce::StringArray {
            "SHORT: Tight Booth", "SHORT: Slap Room", "SHORT: 90s Wood Studio", "SHORT: Dry Ambience",
            "MED: Vintage Plate", "MED: Warm Chamber", "MED: NY Concrete", "MED: Golden Club",
            "LARGE: Atlanta Dark Hall", "LARGE: Cathedral Adlib", "LARGE: Deep Space Cave", "LARGE: Infinite Shimmer"
        }, 4));

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("DRIVE",     "Drive",       juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 28.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("PRESENCE",  "Presence",    juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("MUD_ANC",   "Mud ANC",     juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("HARSH_ANC", "Harsh ANC",   juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 20.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("DEREVERB",  "Room Clean",  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 15.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("COMP",      "Comp",        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 38.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("AIR",       "Air",         juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 45.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("OUTPUT",    "Output",      juce::NormalisableRange<float> (-18.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("WIDER",     "Wider",       juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 15.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("DELAY",     "Delay",       juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 12.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("REVERB",    "Reverb",      juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 18.0f));

    const float defaultFreqs[8] = { 85.0f, 180.0f, 350.0f, 750.0f, 1600.0f, 3500.0f, 7000.0f, 12500.0f };
    for (int b = 0; b < 8; ++b)
    {
        auto idx = juce::String (b);
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            "EQ" + idx + "_FREQ", "EQ " + idx + " Freq",
            juce::NormalisableRange<float> (30.0f, 18000.0f, 1.0f, 0.25f), defaultFreqs[b]));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            "EQ" + idx + "_GAIN", "EQ " + idx + " Gain",
            juce::NormalisableRange<float> (-15.0f, 15.0f, 0.1f), 0.0f));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            "EQ" + idx + "_Q", "EQ " + idx + " Q",
            juce::NormalisableRange<float> (0.3f, 8.0f, 0.05f, 0.5f), 1.2f));
    }

    return { params.begin(), params.end() };
}

bool AKUVocalStripProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void AKUVocalStripProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    setLatencySamples (0);
    learnMaxSamples = (int) (sampleRate * 30.0);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) getTotalNumOutputChannels() };

    hpfFilter.prepare (spec);   hpfFilter.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    mudFilter.prepare (spec);   mudFilter.setType (juce::dsp::StateVariableTPTFilterType::bandpass);
    harshFilter.prepare (spec); harshFilter.setType (juce::dsp::StateVariableTPTFilterType::bandpass);

    for (int b = 0; b < kLearnBands; ++b)
    {
        learnFilters[b].prepare (spec);
        learnFilters[b].setType (juce::dsp::StateVariableTPTFilterType::bandpass);
        learnFilters[b].setCutoffFrequency (learnFreqs[b]);
        learnFilters[b].setResonance (4.0f);
    }

    for (int ch = 0; ch < 2; ++ch)
    {
        presenceFilter[ch].prepare (spec);
        airFilter[ch].prepare (spec);
        for (int b = 0; b < 8; ++b) eqFilters[b][ch].prepare (spec);
        mudEnv[ch] = harshEnv[ch] = compEnv[ch] = dereverbEnv[ch] = delayLP[ch] = 0.0f;
        delayBuf[ch].assign ((size_t) (sampleRate * 1.2), 0.0f);
    }

    eqDynEnv = 0.0f;
    widerBuf.assign ((size_t) (sampleRate * 0.05), 0.0f);
    widerWrite = delayWrite = fifoIndex = 0;
    fifo.fill (0.0f);
    fftData.fill (0.0f);

    reverb.prepare (spec);
    reverbTempBuf.setSize (2, samplesPerBlock);
    modeSmooth.reset (sampleRate, 0.03);
}

void AKUVocalStripProcessor::pushNextSampleIntoFifo (float sample) noexcept
{
    if (fifoIndex == fftSize)
    {
        if (!nextFFTBlockReady.load())
        {
            std::fill (fftData.begin(), fftData.end(), 0.0f);
            std::copy (fifo.begin(), fifo.end(), fftData.begin());
            nextFFTBlockReady.store (true);
        }
        fifoIndex = 0;
    }
    fifo[(size_t) fifoIndex++] = sample;
}

void AKUVocalStripProcessor::startLearning()
{
    learnEnergy.fill (0.0);
    learnSampleCount = 0;
    learnProgress.store (0.0f);
    isLearning.store (true);
}

void AKUVocalStripProcessor::stopLearningAndApply()
{
    isLearning.store (false);
    learnProgress.store (0.0f);
    if (learnSampleCount < 1000) return;

    int bestMud = 2; double maxMud = -1.0;
    for (int i = 0; i < 6; ++i)
        if (learnEnergy[(size_t) i] > maxMud) { maxMud = learnEnergy[(size_t) i]; bestMud = i; }

    int bestHarsh = 9; double maxHarsh = -1.0;
    for (int i = 6; i < kLearnBands; ++i)
        if (learnEnergy[(size_t) i] > maxHarsh) { maxHarsh = learnEnergy[(size_t) i]; bestHarsh = i; }

    learnedMudHz.store (learnFreqs[bestMud]);
    learnedHarshHz.store (learnFreqs[bestHarsh]);
}

void AKUVocalStripProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const float targetMode = apvts.getRawParameterValue ("MODE")->load();
    const bool  eqDynamic  = apvts.getRawParameterValue ("EQ_DYN")->load() > 0.5f;
    const float hpfFreq    = apvts.getRawParameterValue ("EQ_HPF")->load();
    const int   revType    = (int) apvts.getRawParameterValue ("REV_TYPE")->load();
    const float driveAmt   = apvts.getRawParameterValue ("DRIVE")->load() * 0.01f;
    const float presAmt    = apvts.getRawParameterValue ("PRESENCE")->load() * 0.01f;
    const float mudAmt     = apvts.getRawParameterValue ("MUD_ANC")->load() * 0.01f;
    const float harshAmt   = apvts.getRawParameterValue ("HARSH_ANC")->load() * 0.01f;
    const float derevAmt   = apvts.getRawParameterValue ("DEREVERB")->load() * 0.01f;
    const float compAmt    = apvts.getRawParameterValue ("COMP")->load() * 0.01f;
    const float airAmt     = apvts.getRawParameterValue ("AIR")->load() * 0.01f;
    const float outGain    = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("OUTPUT")->load());
    const float widerAmt   = apvts.getRawParameterValue ("WIDER")->load() * 0.01f;
    const float delayAmt   = apvts.getRawParameterValue ("DELAY")->load() * 0.01f;
    const float reverbAmt  = apvts.getRawParameterValue ("REVERB")->load() * 0.01f;

    modeSmooth.setTargetValue (targetMode);
    const float m = modeSmooth.getNextValue();

    hpfFilter.setCutoffFrequency (hpfFreq);
    hpfFilter.setResonance (0.707f);

    mudFilter.setCutoffFrequency (learnedMudHz.load());
    mudFilter.setResonance (juce::jmap (m, 1.4f, 2.1f));
    harshFilter.setCutoffFrequency (learnedHarshHz.load());
    harshFilter.setResonance (juce::jmap (m, 1.6f, 2.3f));

    const int numCh = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();

    float blockPeak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
        blockPeak = juce::jmax (blockPeak, std::abs (buffer.getSample (0, i)));
    eqDynEnv = eqDynEnv * 0.75f + blockPeak * 0.25f;
    const float dynScale = eqDynamic ? juce::jlimit (0.15f, 1.0f, eqDynEnv * 3.5f) : 1.0f;

    auto presCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
        currentSampleRate, juce::jmap (m, 3400.0f, 4400.0f), 1.1f,
        juce::Decibels::decibelsToGain (presAmt * juce::jmap (m, 4.5f, 7.0f)));

    auto airCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf (
        currentSampleRate, juce::jmap (m, 9500.0f, 13500.0f), 0.7f,
        juce::Decibels::decibelsToGain (airAmt * juce::jmap (m, 6.0f, 9.5f)));

    for (int ch = 0; ch < numCh; ++ch)
    {
        presenceFilter[ch].coefficients = presCoeffs;
        airFilter[ch].coefficients = airCoeffs;
    }

    bool eqActive[8];
    for (int b = 0; b < 8; ++b)
    {
        auto idx = juce::String (b);
        float gainDb = apvts.getRawParameterValue ("EQ" + idx + "_GAIN")->load();
        eqActive[b] = std::abs (gainDb) > 0.05f;
        if (eqActive[b])
        {
            float freq = apvts.getRawParameterValue ("EQ" + idx + "_FREQ")->load();
            float q    = apvts.getRawParameterValue ("EQ" + idx + "_Q")->load();
            float effGain = (eqDynamic && gainDb < 0.0f) ? (gainDb * dynScale) : gainDb;
            auto c = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
                currentSampleRate, freq, q, juce::Decibels::decibelsToGain (effGain));
            for (int ch = 0; ch < numCh; ++ch)
                eqFilters[b][ch].coefficients = c;
        }
    }

    const float attCoeff = std::exp (-1.0f / (float (currentSampleRate) * juce::jmap (m, 0.016f, 0.0012f)));
    const float relCoeff = std::exp (-1.0f / (float (currentSampleRate) * juce::jmap (m, 0.150f, 0.055f)));
    const float ancAtt   = std::exp (-1.0f / (float (currentSampleRate) * 0.005f));
    const float ancRel   = std::exp (-1.0f / (float (currentSampleRate) * 0.075f));

    const int widerDelaySamples = (int) (currentSampleRate * juce::jmap (m, 0.012f, 0.018f));
    const int delaySamplesL = (int) (currentSampleRate * juce::jmap (m, 0.135f, 0.310f));
    const int delaySamplesR = (int) (currentSampleRate * juce::jmap (m, 0.155f, 0.345f));
    const float delayFb = juce::jmap (m, 0.25f, 0.44f);

    float maxIn = 0.0f, maxGR = 0.0f, maxEq = 0.0f;
    const bool learningNow = isLearning.load();

    for (int i = 0; i < numSamples; ++i)
    {
        float inL = buffer.getSample (0, i);
        float inR = (numCh > 1) ? buffer.getSample (1, i) : inL;
        float monoIn = 0.5f * (inL + inR);
        maxIn = juce::jmax (maxIn, std::abs (monoIn));

        pushNextSampleIntoFifo (monoIn);

        if (learningNow)
        {
            for (int b = 0; b < kLearnBands; ++b)
            {
                float bandOut = learnFilters[b].processSample (0, monoIn);
                learnEnergy[(size_t) b] += (double) (bandOut * bandOut);
            }
            if (++learnSampleCount >= learnMaxSamples) stopLearningAndApply();
            else learnProgress.store ((float) learnSampleCount / (float) learnMaxSamples);
        }

        float chSamples[2] = { inL, inR };

        for (int ch = 0; ch < numCh; ++ch)
        {
            float x = hpfFilter.processSample (ch, chSamples[ch]);

            if (derevAmt > 0.01f)
            {
                float a = std::abs (x);
                dereverbEnv[ch] = (a > dereverbEnv[ch]) ? (0.98f * dereverbEnv[ch] + 0.02f * a)
                                                        : (0.9992f * dereverbEnv[ch] + 0.0008f * a);
                float gateThresh = roomNoiseFloor + derevAmt * 0.035f;
                if (dereverbEnv[ch] < gateThresh)
                    x *= juce::jlimit (0.15f, 1.0f, dereverbEnv[ch] / (gateThresh + 1e-6f));
            }

            if (driveAmt > 0.001f)
            {
                const float g = 1.0f + driveAmt * juce::jmap (m, 3.0f, 5.5f);
                float analogSat = std::tanh (x * g + 0.07f * driveAmt) - std::tanh (0.07f * driveAmt);
                float trapSat   = std::tanh (x * g * 1.25f);
                x = juce::jmap (m, analogSat, trapSat) / (1.0f + driveAmt * 0.55f);
            }

            for (int b = 0; b < 8; ++b)
                if (eqActive[b]) x = eqFilters[b][ch].processSample (x);

            if (mudAmt > 0.001f)
            {
                float mudBand = mudFilter.processSample (ch, x);
                float absMud = std::abs (mudBand);
                mudEnv[ch] = (absMud > mudEnv[ch]) ? ancAtt * mudEnv[ch] + (1.0f - ancAtt) * absMud
                                                   : ancRel * mudEnv[ch] + (1.0f - ancRel) * absMud;
                float cGain = juce::jlimit (0.0f, 0.85f, mudEnv[ch] * 6.5f * mudAmt);
                x -= mudBand * cGain;
                maxEq = juce::jmax (maxEq, cGain);
            }
            if (harshAmt > 0.001f)
            {
                float harshBand = harshFilter.processSample (ch, x);
                float absHarsh = std::abs (harshBand);
                harshEnv[ch] = (absHarsh > harshEnv[ch]) ? ancAtt * harshEnv[ch] + (1.0f - ancAtt) * absHarsh
                                                         : ancRel * harshEnv[ch] + (1.0f - ancRel) * absHarsh;
                float cGain = juce::jlimit (0.0f, 0.85f, harshEnv[ch] * 8.0f * harshAmt);
                x -= harshBand * cGain;
                maxEq = juce::jmax (maxEq, cGain);
            }

            if (presAmt > 0.001f) x = presenceFilter[ch].processSample (x);
            if (airAmt  > 0.001f) x = airFilter[ch].processSample (x);

            if (compAmt > 0.001f)
            {
                float absX = std::abs (x);
                compEnv[ch] = (absX > compEnv[ch]) ? attCoeff * compEnv[ch] + (1.0f - attCoeff) * absX
                                                   : relCoeff * compEnv[ch] + (1.0f - relCoeff) * absX;
                const float thresh = juce::Decibels::decibelsToGain (juce::jmap (compAmt, -6.0f, -29.0f));
                const float ratio  = juce::jmap (m, 3.0f, 6.5f);
                float gr = 1.0f;
                if (compEnv[ch] > thresh)
                {
                    float overDb = juce::Decibels::gainToDecibels (compEnv[ch] / thresh);
                    float grDb = overDb * (1.0f - 1.0f / ratio);
                    gr = juce::Decibels::decibelsToGain (-grDb);
                    maxGR = juce::jmax (maxGR, juce::jlimit (0.0f, 1.0f, grDb / 18.0f));
                }
                x *= gr * juce::Decibels::decibelsToGain (compAmt * juce::jmap (m, 5.0f, 8.5f));
            }

            chSamples[ch] = x;
        }

        float outL = chSamples[0];
        float outR = (numCh > 1) ? chSamples[1] : outL;

        if (widerAmt > 0.001f && numCh > 1)
        {
            float mid = 0.5f * (outL + outR);
            widerBuf[(size_t) widerWrite] = mid;
            int rIdx = (widerWrite - widerDelaySamples + (int) widerBuf.size()) % (int) widerBuf.size();
            float sideDiff = widerBuf[(size_t) rIdx] * widerAmt * 0.58f;
            widerWrite = (widerWrite + 1) % (int) widerBuf.size();
            outL += sideDiff;
            outR -= sideDiff;
        }

        if (delayAmt > 0.001f)
        {
            int dSize = (int) delayBuf[0].size();
            float tapL = delayBuf[0][(size_t) ((delayWrite - delaySamplesL + dSize) % dSize)];
            float tapR = delayBuf[1][(size_t) ((delayWrite - delaySamplesR + dSize) % dSize)];
            delayLP[0] = delayLP[0] * 0.65f + tapL * 0.35f;
            delayLP[1] = delayLP[1] * 0.65f + tapR * 0.35f;
            delayBuf[0][(size_t) delayWrite] = outL + delayLP[1] * delayFb;
            delayBuf[1][(size_t) delayWrite] = outR + delayLP[0] * delayFb;
            delayWrite = (delayWrite + 1) % dSize;
            outL += delayLP[0] * delayAmt * 0.45f;
            outR += delayLP[1] * delayAmt * 0.45f;
        }

        buffer.setSample (0, i, outL);
        if (numCh > 1) buffer.setSample (1, i, outR);
    }

    if (reverbAmt > 0.001f)
    {
        struct RevCfg { float size, damp, width, gain; };
        static const RevCfg presets[12] = {
            { 0.16f, 0.78f, 0.65f, 0.35f }, { 0.24f, 0.55f, 0.80f, 0.38f },
            { 0.30f, 0.70f, 0.75f, 0.40f }, { 0.20f, 0.40f, 0.90f, 0.32f },
            { 0.48f, 0.45f, 0.95f, 0.44f }, { 0.55f, 0.62f, 0.88f, 0.45f },
            { 0.52f, 0.35f, 0.92f, 0.44f }, { 0.60f, 0.50f, 1.00f, 0.46f },
            { 0.78f, 0.55f, 1.00f, 0.52f }, { 0.86f, 0.35f, 1.00f, 0.55f },
            { 0.91f, 0.65f, 1.00f, 0.56f }, { 0.95f, 0.18f, 1.00f, 0.58f }
        };

        const auto& cfg = presets[juce::jlimit (0, 11, revType)];
        juce::dsp::Reverb::Parameters rParams;
        rParams.roomSize = cfg.size; rParams.damping = cfg.damp; rParams.width = cfg.width;
        rParams.wetLevel = 1.0f; rParams.dryLevel = 0.0f;
        reverb.setParameters (rParams);

        reverbTempBuf.setSize (numCh, numSamples, false, false, true);
        for (int ch = 0; ch < numCh; ++ch)
            reverbTempBuf.copyFrom (ch, 0, buffer, ch, 0, numSamples);

        juce::dsp::AudioBlock<float> rBlock (reverbTempBuf);
        juce::dsp::ProcessContextReplacing<float> rCtx (rBlock);
        reverb.process (rCtx);

        for (int ch = 0; ch < numCh; ++ch)
            buffer.addFrom (ch, 0, reverbTempBuf, ch, 0, numSamples, reverbAmt * cfg.gain);
    }

    for (int ch = 0; ch < numCh; ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            float x = data[i] * outGain;
            data[i] = juce::jmap (m, std::tanh (x), juce::jlimit (-0.98f, 0.98f, x * 1.15f));
        }
    }

    inputLevel.store (juce::jlimit (0.0f, 1.0f, maxIn * 2.8f));
    currentGR.store (maxGR);
    eqActivity.store (juce::jlimit (0.0f, 1.0f, maxEq * 1.5f + maxIn * 0.5f));
    fxActivity.store ((reverbAmt + delayAmt + widerAmt) > 0.01f ? juce::jlimit (0.0f, 1.0f, maxIn * 2.5f) : 0.0f);
}

juce::AudioProcessorEditor* AKUVocalStripProcessor::createEditor()
{
    return new AKUVocalStripEditor (*this);
}

void AKUVocalStripProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void AKUVocalStripProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AKUVocalStripProcessor();
}
