#pragma once

#include "PluginProcessor.h"
#include "Faders.h"

class TransformerGateLook : public juce::LookAndFeel_V4
{
public:
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos, float, float,
                           juce::Slider::SliderStyle, juce::Slider& slider) override
    {
        FaderDrawing::draw (g, x, y, width, height, sliderPos, slider);
    }
    int getSliderThumbRadius (juce::Slider&) override { return FaderDrawing::thumbRadius; }
};

// Bar graph of every step's filter frequency (log scale, 20 Hz to 20 kHz).
// Click or drag across it to draw frequencies, Shift-drag to fine-tune the step
// under the mouse, double-click a step to reset it to 1 kHz. Each stroke is sent
// to the host as gestures, so it can be undone and recorded as automation.
class StepFreqLane : public juce::Component,
                     public juce::SettableTooltipClient,
                     private juce::Timer
{
public:
    explicit StepFreqLane (TransformerGateProcessor&);
    ~StepFreqLane() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    // Shared with the editor so the value boxes line up with the bars
    static float freqToProportion (float freq) { return std::log (freq / 20.0f) / std::log (1000.0f); }
    static float proportionToFreq (float p)    { return 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, p)); }

private:
    void timerCallback() override;
    int stepAt (float x) const;
    float freqAt (float y) const;
    float yFor (float freq) const;
    float currentFreq (int step) const;
    void setStep (int step, float freq);
    void endStroke();

    TransformerGateProcessor& proc;
    std::array<juce::RangedAudioParameter*, TransformerGateProcessor::numSteps> freqParams {};
    std::array<bool, TransformerGateProcessor::numSteps> inGesture {};

    juce::Point<float> lastDrag;
    bool fineMode = false;
    int fineStep = 0;
    float fineStartFreq = 1000.0f, fineStartY = 0.0f;

    // What was last painted, so the timer only repaints on change
    std::array<float, TransformerGateProcessor::numSteps * 3> shownValues {};
    float shownShift = 0.0f;
    int shownLength = -1;
};

class TransformerGateEditor : public juce::AudioProcessorEditor,
                              private juce::Timer
{
public:
    explicit TransformerGateEditor (TransformerGateProcessor&);
    ~TransformerGateEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void addFader (FaderSlider& fader, juce::Label& label, const juce::String& paramId, const juce::String& name);

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    TransformerGateProcessor& proc;
    TransformerGateLook lnf;

    // Global controls
    juce::ComboBox rateBox;
    juce::Label rateLabel;
    FaderSlider lengthFader, swingFader, shiftFader, gateFader, depthFader, smoothFader, resoFader, mixFader;
    juce::Label lengthLabel, swingLabel, shiftLabel, gateLabel, depthLabel, smoothLabel, resoLabel, mixLabel;

    // Toolbar: set the filter mode of every "on" step, and randomize parts of the pattern
    juce::Label setAllLabel, randomLabel;
    std::array<juce::TextButton, 4> setAllButtons;   // Full / Low / Band / High
    std::array<juce::TextButton, 4> randomButtons;   // All / On-Off / Type / Freq
    juce::Random rng;
    juce::TooltipWindow tooltipWindow { this, 600 };

    // Step grid: on/off and filter type buttons above the drawable frequency lane,
    // with a value box under each step that can be clicked to type a frequency
    struct StepColumn
    {
        juce::TextButton onButton;
        juce::TextButton modeButton;   // click to cycle Full / Low / Band / High
        juce::Label freqValue;
        std::unique_ptr<juce::ParameterAttachment> modeAttachment, freqAttachment;
    };
    std::array<StepColumn, TransformerGateProcessor::numSteps> steps;
    StepFreqLane freqLane;

    std::vector<std::unique_ptr<SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<ButtonAttachment>> buttonAttachments;
    std::vector<std::unique_ptr<ComboAttachment>> comboAttachments;

    juce::Rectangle<int> gridArea;
    int shownStep = -1;
    int shownLength = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransformerGateEditor)
};
