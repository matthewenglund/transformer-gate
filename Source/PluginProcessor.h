#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>

// Tempo-synced step gate ("transformer") where every step also sets a filter:
// full range, low-pass, band-pass or high-pass at its own frequency.
class TransformerGateProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numSteps = 16;

    TransformerGateProcessor();
    ~TransformerGateProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Read by the editor to highlight the playing step (-1 before the first block)
    std::atomic<int> currentStep { -1 };

    // Pattern actions for the editor buttons (message thread only). Changes are sent
    // to the host as gestures, so they can be undone and recorded as automation.
    enum RandomiseFlags { randomOnOff = 1, randomModes = 2, randomFreqs = 4, randomAll = 7 };
    void randomisePattern (juce::Random& rng, int flags = randomAll);
    void setModeForActiveSteps (int mode);   // every step that is on gets this filter mode

    // Where a position (in steps, from the song start) falls once swing is applied.
    // Steps come in pairs; swing 0.5 is straight, above that the second step of each
    // pair starts later (0.667 is a triplet shuffle) and the first step gets longer.
    static void swungStep (double stepPos, float swing, juce::int64& stepIndex, float& phase);

    // A step's filter frequency after the global Shift (in octaves), kept between 20 Hz and maxFreq
    static float shiftedFreq (float stepFreq, float shiftOctaves, float maxFreq)
    {
        return juce::jlimit (20.0f, maxFreq, stepFreq * std::exp2 (shiftOctaves));
    }

    static juce::StringArray rateNames() { return { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }; }
    static juce::StringArray modeNames() { return { "Full", "Low", "Band", "High" }; }
    static juce::String stepId (int step, const char* what) { return "step" + juce::String (step + 1) + "_" + what; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Topology-preserving state variable filter that gives LP, BP and HP at once,
    // so mode changes crossfade between outputs instead of switching (no clicks).
    struct SVF
    {
        float ic1eq = 0.0f, ic2eq = 0.0f;
        void reset() { ic1eq = ic2eq = 0.0f; }
        void process (float x, float a1, float a2, float a3, float k, float& lp, float& bp, float& hp)
        {
            const float v3 = x - ic2eq;
            const float v1 = a1 * ic1eq + a2 * v3;
            const float v2 = ic2eq + a2 * ic1eq + a3 * v3;
            ic1eq = 2.0f * v1 - ic1eq;
            ic2eq = 2.0f * v2 - ic2eq;
            lp = v2;
            bp = v1;
            hp = x - k * v1 - v2;
        }
    };

    std::array<SVF, 2> filters;

    // Cached parameter pointers (atomic reads on the audio thread, no lookups)
    std::atomic<float>* rateParam = nullptr;
    std::atomic<float>* lengthParam = nullptr;
    std::atomic<float>* gateParam = nullptr;
    std::atomic<float>* depthParam = nullptr;
    std::atomic<float>* smoothParam = nullptr;
    std::atomic<float>* resoParam = nullptr;
    std::atomic<float>* mixParam = nullptr;
    std::atomic<float>* swingParam = nullptr;
    std::atomic<float>* shiftParam = nullptr;
    std::array<std::atomic<float>*, numSteps> stepOn {}, stepMode {}, stepFreq {};

    double sr = 44100.0;
    double freeRunPpq = 0.0;   // keeps the pattern moving while the transport is stopped

    // Smoothed per-sample state
    float gateEnv = 1.0f;
    float logFreq = std::log (1000.0f);
    std::array<float, 4> modeWeights { 1.0f, 0.0f, 0.0f, 0.0f };   // full, low, band, high

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransformerGateProcessor)
};
