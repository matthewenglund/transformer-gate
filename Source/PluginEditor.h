#pragma once

#include "PluginProcessor.h"

class TransformerGateEditor : public juce::AudioProcessorEditor,
                              private juce::Timer
{
public:
    explicit TransformerGateEditor (TransformerGateProcessor&);
    ~TransformerGateEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void addKnob (juce::Slider&, juce::Label&, const juce::String& paramId, const juce::String& name);

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    TransformerGateProcessor& proc;

    // Global controls
    juce::ComboBox rateBox;
    juce::Label rateLabel;
    juce::Slider lengthKnob, gateKnob, depthKnob, smoothKnob, resoKnob, mixKnob;
    juce::Label lengthLabel, gateLabel, depthLabel, smoothLabel, resoLabel, mixLabel;
    juce::TextButton randomButton { "Randomize" };
    juce::Random rng;

    // Step grid
    struct StepColumn
    {
        juce::TextButton onButton;
        juce::TextButton modeButton;   // click to cycle Full / Low / Band / High
        juce::Slider freqKnob;
        std::unique_ptr<juce::ParameterAttachment> modeAttachment;
    };
    std::array<StepColumn, TransformerGateProcessor::numSteps> steps;

    std::vector<std::unique_ptr<SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<ButtonAttachment>> buttonAttachments;
    std::vector<std::unique_ptr<ComboAttachment>> comboAttachments;

    juce::Rectangle<int> gridArea;
    int shownStep = -1;
    int shownLength = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransformerGateEditor)
};
