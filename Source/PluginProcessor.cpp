#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // Step lengths in beats, matching rateNames()
    constexpr double stepBeats[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };

    juce::AudioParameterFloatAttributes percent()
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; });
    }

    juce::AudioParameterFloatAttributes hertz()
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + "k" : juce::String (juce::roundToInt (v));
        });
    }
}

TransformerGateProcessor::TransformerGateProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    rateParam   = apvts.getRawParameterValue ("rate");
    lengthParam = apvts.getRawParameterValue ("length");
    gateParam   = apvts.getRawParameterValue ("gate");
    depthParam  = apvts.getRawParameterValue ("depth");
    smoothParam = apvts.getRawParameterValue ("smooth");
    resoParam   = apvts.getRawParameterValue ("reso");
    mixParam    = apvts.getRawParameterValue ("mix");

    for (int s = 0; s < numSteps; ++s)
    {
        stepOn[(size_t) s]   = apvts.getRawParameterValue (stepId (s, "on"));
        stepMode[(size_t) s] = apvts.getRawParameterValue (stepId (s, "mode"));
        stepFreq[(size_t) s] = apvts.getRawParameterValue (stepId (s, "freq"));
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout TransformerGateProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "rate", 1 }, "Rate", rateNames(), 3));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "length", 1 }, "Length", 1, numSteps, numSteps));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "gate", 1 }, "Gate",
                    NormalisableRange<float> (0.05f, 1.0f), 0.5f, percent()));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "depth", 1 }, "Depth",
                    NormalisableRange<float> (0.0f, 1.0f), 1.0f, percent()));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "smooth", 1 }, "Smooth",
                    NormalisableRange<float> (0.5f, 50.0f, 0.0f, 0.4f), 3.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, v < 10.0f ? 1 : 0) + " ms"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "reso", 1 }, "Resonance",
                    NormalisableRange<float> (0.5f, 10.0f, 0.0f, 0.4f), 0.707f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return "Q " + String (v, 1); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
                    NormalisableRange<float> (0.0f, 1.0f), 1.0f, percent()));

    for (int s = 0; s < numSteps; ++s)
    {
        const auto n = String (s + 1);
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { stepId (s, "on"), 1 }, "Step " + n + " On", s % 2 == 0));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { stepId (s, "mode"), 1 }, "Step " + n + " Mode", modeNames(), 0));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { stepId (s, "freq"), 1 }, "Step " + n + " Freq",
                        NormalisableRange<float> (20.0f, 20000.0f, 0.0f, 0.25f), 1000.0f, hertz()));
    }

    return layout;
}

bool TransformerGateProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void TransformerGateProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& f : filters)
        f.reset();
    gateEnv = 1.0f;
    logFreq = std::log (1000.0f);
    modeWeights = { 1.0f, 0.0f, 0.0f, 0.0f };
    freeRunPpq = 0.0;
}

void TransformerGateProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Real-time rules: no allocation, no locks, no logging in here.
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (getTotalNumInputChannels(), 2);
    for (int ch = numChannels; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    // Tempo and position: follow the host while playing, free-run when stopped
    double bpm = 120.0;
    double ppqStart = freeRunPpq;
    if (auto* playHead = getPlayHead())
    {
        if (auto pos = playHead->getPosition())
        {
            if (auto hostBpm = pos->getBpm())
                bpm = *hostBpm;
            if (pos->getIsPlaying())
                if (auto ppq = pos->getPpqPosition())
                    ppqStart = *ppq;
        }
    }
    bpm = juce::jlimit (20.0, 999.0, bpm);
    const double beatsPerSample = bpm / (60.0 * sr);

    const int rateIndex = juce::jlimit (0, 5, (int) rateParam->load());
    const double beatsPerStep = stepBeats[rateIndex];
    const int length = juce::jlimit (1, numSteps, (int) lengthParam->load());
    const float gate = gateParam->load();
    const float offLevel = 1.0f - depthParam->load();
    const float k = 1.0f / resoParam->load();
    // Resonance raises the low/high-pass peak to roughly Q (up to +20 dB at Q 10).
    // Scale those outputs down above Q 2 so the peak stays under about +6 dB.
    const float resoComp = juce::jmin (1.0f, 2.0f * k);
    const float mix = mixParam->load();
    const float smoothCoeff = (float) std::exp (-1.0 / (smoothParam->load() * 0.001 * sr));
    const float maxFreq = (float) (sr * 0.45);

    // Snapshot step settings once per block
    std::array<bool, numSteps> on {};
    std::array<int, numSteps> mode {};
    std::array<float, numSteps> targetLogFreq {};
    for (size_t s = 0; s < (size_t) numSteps; ++s)
    {
        on[s] = stepOn[s]->load() > 0.5f;
        mode[s] = juce::jlimit (0, 3, (int) stepMode[s]->load());
        targetLogFreq[s] = std::log (juce::jmin (stepFreq[s]->load(), maxFreq));
    }

    auto* const* data = buffer.getArrayOfWritePointers();
    int step = 0;

    for (int i = 0; i < numSamples; ++i)
    {
        const double stepPos = (ppqStart + i * beatsPerSample) / beatsPerStep;
        const double stepFloor = std::floor (stepPos);
        step = (int) ((((juce::int64) stepFloor) % length + length) % length);
        const float phase = (float) (stepPos - stepFloor);

        // Gate opens for the first `gate` fraction of an "on" step; off steps sit at 1 - depth
        const float gateTarget = (on[(size_t) step] && phase < gate) ? 1.0f : offLevel;
        gateEnv = gateTarget + smoothCoeff * (gateEnv - gateTarget);

        // Glide frequency (in log space) and crossfade filter modes to avoid clicks
        logFreq = targetLogFreq[(size_t) step] + smoothCoeff * (logFreq - targetLogFreq[(size_t) step]);
        for (int m = 0; m < 4; ++m)
        {
            const float t = (mode[(size_t) step] == m) ? 1.0f : 0.0f;
            modeWeights[(size_t) m] = t + smoothCoeff * (modeWeights[(size_t) m] - t);
        }

        const float g = std::tan (juce::MathConstants<float>::pi * std::exp (logFreq) / (float) sr);
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float x = data[ch][i];
            float lp, bp, hp;
            filters[(size_t) ch].process (x, a1, a2, a3, k, lp, bp, hp);

            // bp * k gives unity gain at the band centre
            const float wet = (modeWeights[0] * x + (modeWeights[1] * lp + modeWeights[3] * hp) * resoComp + modeWeights[2] * bp * k) * gateEnv;
            data[ch][i] = x + mix * (wet - x);
        }
    }

    // Wrap the free-running clock so it never loses precision
    freeRunPpq = std::fmod (ppqStart + numSamples * beatsPerSample, 1536.0);
    currentStep.store (step, std::memory_order_relaxed);
}

void TransformerGateProcessor::randomisePattern (juce::Random& rng)
{
    auto set = [this] (const juce::String& id, float plainValue)
    {
        auto* param = apvts.getParameter (id);
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
        param->endChangeGesture();
    };

    // About 60% of steps on, and step 1 always on so the pattern is never silent
    for (int s = 0; s < numSteps; ++s)
    {
        set (stepId (s, "on"), (s == 0 || rng.nextFloat() < 0.6f) ? 1.0f : 0.0f);
        set (stepId (s, "mode"), (float) rng.nextInt (modeNames().size()));
        // Log-uniform 80 Hz to 8 kHz: the range where filter sweeps are most audible
        set (stepId (s, "freq"), 80.0f * std::pow (100.0f, rng.nextFloat()));
    }
}

void TransformerGateProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void TransformerGateProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* TransformerGateProcessor::createEditor()
{
    return new TransformerGateEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TransformerGateProcessor();
}
