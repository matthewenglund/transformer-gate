#include "PluginEditor.h"

namespace
{
    constexpr int margin = 16;
    constexpr int headerHeight = 110;
    constexpr int toolbarHeight = 34;
    constexpr int columnWidth = 56;
    const juce::Colour background { 0xff1d1f24 };
    const juce::Colour accent { 0xffff8a3d };
}

TransformerGateEditor::TransformerGateEditor (TransformerGateProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    auto& apvts = proc.apvts;

    rateBox.addItemList (TransformerGateProcessor::rateNames(), 1);
    addAndMakeVisible (rateBox);
    comboAttachments.push_back (std::make_unique<ComboAttachment> (apvts, "rate", rateBox));
    rateLabel.setText ("Rate", juce::dontSendNotification);
    rateLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (rateLabel);

    addKnob (lengthKnob, lengthLabel, "length", "Steps");
    addKnob (swingKnob, swingLabel, "swing", "Swing");
    addKnob (shiftKnob, shiftLabel, "shift", "Shift");
    shiftKnob.setDoubleClickReturnValue (true, 0.0);
    shiftKnob.setTooltip ("Moves every step's frequency up or down together. Double-click to reset");
    addKnob (gateKnob, gateLabel, "gate", "Gate");
    addKnob (depthKnob, depthLabel, "depth", "Depth");
    addKnob (smoothKnob, smoothLabel, "smooth", "Smooth");
    addKnob (resoKnob, resoLabel, "reso", "Reso");
    addKnob (mixKnob, mixLabel, "mix", "Mix");

    auto setupLabel = [this] (juce::Label& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.6f));
        label.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (label);
    };
    setupLabel (setAllLabel, "SET ALL ON STEPS");
    setupLabel (randomLabel, "RANDOMIZE");

    for (int m = 0; m < 4; ++m)
    {
        auto& b = setAllButtons[(size_t) m];
        b.setButtonText (TransformerGateProcessor::modeNames()[m]);
        b.setTooltip ("Set every step that is on to " + TransformerGateProcessor::modeNames()[m]);
        b.onClick = [this, m] { proc.setModeForActiveSteps (m); };
        addAndMakeVisible (b);
    }

    const std::pair<const char*, int> randomChoices[] = {
        { "All", TransformerGateProcessor::randomAll },
        { "On/Off", TransformerGateProcessor::randomOnOff },
        { "Type", TransformerGateProcessor::randomModes },
        { "Freq", TransformerGateProcessor::randomFreqs } };
    const char* randomTips[] = {
        "New random on/off, filter type and frequency for every step",
        "Randomize only which steps are on (step 1 stays on)",
        "Randomize only the filter type of every step",
        "Randomize only the step frequencies (80 Hz to 8 kHz)" };
    for (size_t i = 0; i < randomButtons.size(); ++i)
    {
        auto& b = randomButtons[i];
        b.setButtonText (randomChoices[i].first);
        b.setTooltip (randomTips[i]);
        b.onClick = [this, flags = randomChoices[i].second] { proc.randomisePattern (rng, flags); };
        addAndMakeVisible (b);
    }

    for (int s = 0; s < TransformerGateProcessor::numSteps; ++s)
    {
        auto& col = steps[(size_t) s];

        col.onButton.setButtonText (juce::String (s + 1));
        col.onButton.setClickingTogglesState (true);
        col.onButton.setColour (juce::TextButton::buttonOnColourId, accent);
        addAndMakeVisible (col.onButton);
        buttonAttachments.push_back (std::make_unique<ButtonAttachment> (apvts, TransformerGateProcessor::stepId (s, "on"), col.onButton));

        auto* modeParam = apvts.getParameter (TransformerGateProcessor::stepId (s, "mode"));
        auto* modeButton = &col.modeButton;
        col.modeAttachment = std::make_unique<juce::ParameterAttachment> (*modeParam, [modeButton] (float index)
        {
            modeButton->setButtonText (TransformerGateProcessor::modeNames()[juce::roundToInt (index)]);
        });
        col.modeAttachment->sendInitialUpdate();
        col.modeButton.onClick = [modeParam, attachment = col.modeAttachment.get()]
        {
            const int next = (juce::roundToInt (modeParam->convertFrom0to1 (modeParam->getValue())) + 1) % TransformerGateProcessor::modeNames().size();
            attachment->setValueAsCompleteGesture ((float) next);
        };
        addAndMakeVisible (col.modeButton);

        col.freqKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        col.freqKnob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, columnWidth - 8, 18);
        col.freqKnob.setColour (juce::Slider::rotarySliderFillColourId, accent);
        addAndMakeVisible (col.freqKnob);
        sliderAttachments.push_back (std::make_unique<SliderAttachment> (apvts, TransformerGateProcessor::stepId (s, "freq"), col.freqKnob));
    }

    setSize (margin * 2 + columnWidth * TransformerGateProcessor::numSteps, 300 + toolbarHeight);
    startTimerHz (30);
}

void TransformerGateEditor::addKnob (juce::Slider& knob, juce::Label& label, const juce::String& paramId, const juce::String& name)
{
    knob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    knob.setColour (juce::Slider::rotarySliderFillColourId, accent);
    addAndMakeVisible (knob);
    sliderAttachments.push_back (std::make_unique<SliderAttachment> (proc.apvts, paramId, knob));

    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (label);
}

void TransformerGateEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("TRANSFORMER GATE", margin, 8, 300, 24, juce::Justification::centredLeft);

    // Dim steps beyond the pattern length, highlight the playing step
    const int length = (int) proc.apvts.getRawParameterValue ("length")->load();
    for (int s = 0; s < TransformerGateProcessor::numSteps; ++s)
    {
        auto column = juce::Rectangle<int> (gridArea.getX() + s * columnWidth, gridArea.getY(), columnWidth, gridArea.getHeight()).reduced (2, 0);
        if (s == shownStep)
            g.setColour (accent.withAlpha (0.35f));
        else if (s >= length)
            g.setColour (juce::Colours::black.withAlpha (0.35f));
        else
            g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRoundedRectangle (column.toFloat(), 4.0f);
    }
}

void TransformerGateEditor::resized()
{
    auto area = getLocalBounds().reduced (margin);
    auto header = area.removeFromTop (headerHeight).withTrimmedTop (28);

    const int knobWidth = header.getWidth() / 9;
    auto place = [&] (juce::Component& control, juce::Label& label, bool isCombo)
    {
        auto slot = header.removeFromLeft (knobWidth).reduced (6, 0);
        label.setBounds (slot.removeFromTop (18));
        control.setBounds (isCombo ? slot.withSizeKeepingCentre (slot.getWidth(), 26) : slot);
    };
    place (rateBox, rateLabel, true);
    place (lengthKnob, lengthLabel, false);
    place (swingKnob, swingLabel, false);
    place (gateKnob, gateLabel, false);
    place (depthKnob, depthLabel, false);
    place (smoothKnob, smoothLabel, false);
    place (shiftKnob, shiftLabel, false);
    place (resoKnob, resoLabel, false);
    place (mixKnob, mixLabel, false);

    auto toolbar = area.removeFromTop (toolbarHeight).withTrimmedTop (6);
    setAllLabel.setBounds (toolbar.removeFromLeft (120));
    toolbar.removeFromLeft (6);
    for (auto& b : setAllButtons)
    {
        b.setBounds (toolbar.removeFromLeft (58));
        toolbar.removeFromLeft (4);
    }
    for (auto it = randomButtons.rbegin(); it != randomButtons.rend(); ++it)
    {
        it->setBounds (toolbar.removeFromRight (58));
        toolbar.removeFromRight (4);
    }
    toolbar.removeFromRight (2);
    randomLabel.setBounds (toolbar.removeFromRight (90));

    gridArea = area.withTrimmedTop (4);
    for (int s = 0; s < TransformerGateProcessor::numSteps; ++s)
    {
        auto col = juce::Rectangle<int> (gridArea.getX() + s * columnWidth, gridArea.getY(), columnWidth, gridArea.getHeight()).reduced (4, 6);
        steps[(size_t) s].onButton.setBounds (col.removeFromTop (36));
        col.removeFromTop (6);
        steps[(size_t) s].modeButton.setBounds (col.removeFromTop (24));
        col.removeFromTop (6);
        steps[(size_t) s].freqKnob.setBounds (col);
    }
}

void TransformerGateEditor::timerCallback()
{
    const int step = proc.currentStep.load (std::memory_order_relaxed);
    const int length = (int) proc.apvts.getRawParameterValue ("length")->load();
    if (step != shownStep || length != shownLength)
    {
        shownStep = step;
        shownLength = length;
        repaint();
    }
}
