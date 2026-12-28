#include "PluginEditor.h"

namespace
{
    constexpr int margin = 16;
    constexpr int headerHeight = 116;
    constexpr int toolbarHeight = 34;
    constexpr int columnWidth = 56;
    constexpr int valueRowHeight = 22;
    const juce::Colour background { 0xff1d1f24 };
    const juce::Colour accent { 0xffff8a3d };
    const juce::Colour trackBack { 0xff34373f };

    // Bar colour for each filter mode: Full, Low, Band, High
    juce::Colour modeColour (int mode)
    {
        static const juce::Colour colours[] = { juce::Colour (0xffb8bcc6), juce::Colour (0xff5aa0ff),
                                                accent, juce::Colour (0xff3ed3b4) };
        return colours[juce::jlimit (0, 3, mode)];
    }
}

//==============================================================================

StepFreqLane::StepFreqLane (TransformerGateProcessor& p) : proc (p)
{
    for (int s = 0; s < TransformerGateProcessor::numSteps; ++s)
        freqParams[(size_t) s] = proc.apvts.getParameter (TransformerGateProcessor::stepId (s, "freq"));
    setTooltip ("Click or drag to draw step frequencies. Shift-drag fine-tunes one step. Double-click resets a step to 1 kHz");
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
    startTimerHz (30);
}

StepFreqLane::~StepFreqLane()
{
    endStroke();
}

int StepFreqLane::stepAt (float x) const
{
    return juce::jlimit (0, TransformerGateProcessor::numSteps - 1, (int) (x / (float) columnWidth));
}

float StepFreqLane::freqAt (float y) const
{
    const auto plot = getLocalBounds().toFloat().reduced (0.0f, 6.0f);
    return proportionToFreq ((plot.getBottom() - y) / plot.getHeight());
}

float StepFreqLane::yFor (float freq) const
{
    const auto plot = getLocalBounds().toFloat().reduced (0.0f, 6.0f);
    return plot.getBottom() - freqToProportion (freq) * plot.getHeight();
}

float StepFreqLane::currentFreq (int step) const
{
    auto* param = freqParams[(size_t) step];
    return param->convertFrom0to1 (param->getValue());
}

void StepFreqLane::setStep (int step, float freq)
{
    auto* param = freqParams[(size_t) step];
    if (! inGesture[(size_t) step])
    {
        param->beginChangeGesture();
        inGesture[(size_t) step] = true;
    }
    param->setValueNotifyingHost (param->convertTo0to1 (juce::jlimit (20.0f, 20000.0f, freq)));
    repaint();
}

void StepFreqLane::endStroke()
{
    for (int s = 0; s < TransformerGateProcessor::numSteps; ++s)
        if (std::exchange (inGesture[(size_t) s], false))
            freqParams[(size_t) s]->endChangeGesture();
}

void StepFreqLane::mouseDown (const juce::MouseEvent& e)
{
    fineMode = e.mods.isShiftDown();
    lastDrag = e.position;

    if (fineMode)
    {
        fineStep = stepAt (e.position.x);
        fineStartFreq = currentFreq (fineStep);
        fineStartY = e.position.y;
        setStep (fineStep, fineStartFreq);
        return;
    }
    setStep (stepAt (e.position.x), freqAt (e.position.y));
}

void StepFreqLane::mouseDrag (const juce::MouseEvent& e)
{
    if (fineMode)
    {
        // A fifth of the normal speed: the whole 10-octave range takes 5 lane heights
        const float octavesPerPixel = std::log2 (1000.0f) / ((float) getHeight() * 5.0f);
        setStep (fineStep, fineStartFreq * std::exp2 ((fineStartY - e.position.y) * octavesPerPixel));
        return;
    }

    // Fill every step the mouse crossed since the last event, so fast strokes leave no gaps
    const int from = stepAt (lastDrag.x), to = stepAt (e.position.x);
    const int dir = to >= from ? 1 : -1;
    for (int s = from; s != to + dir; s += dir)
    {
        const float centre = ((float) s + 0.5f) * (float) columnWidth;
        float y = e.position.y;
        if (s != to && std::abs (e.position.x - lastDrag.x) > 0.5f)
        {
            const float t = juce::jlimit (0.0f, 1.0f, (centre - lastDrag.x) / (e.position.x - lastDrag.x));
            y = lastDrag.y + t * (e.position.y - lastDrag.y);
        }
        setStep (s, freqAt (y));
    }
    lastDrag = e.position;
}

void StepFreqLane::mouseUp (const juce::MouseEvent&)
{
    endStroke();
}

void StepFreqLane::mouseDoubleClick (const juce::MouseEvent& e)
{
    setStep (stepAt (e.position.x), 1000.0f);
    endStroke();
}

void StepFreqLane::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (bounds, 4.0f);

    // Frequency grid
    g.setFont (juce::FontOptions (10.0f));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float y = yFor (f);
        const bool major = juce::exactlyEqual (f, 100.0f) || juce::exactlyEqual (f, 1000.0f) || juce::exactlyEqual (f, 10000.0f);
        g.setColour (juce::Colours::white.withAlpha (major ? 0.12f : 0.05f));
        g.drawHorizontalLine ((int) y, 0.0f, bounds.getWidth());
    }

    const int length = (int) proc.apvts.getRawParameterValue ("length")->load();
    const float shift = proc.apvts.getRawParameterValue ("shift")->load();

    for (int s = 0; s < TransformerGateProcessor::numSteps; ++s)
    {
        const bool on = proc.apvts.getRawParameterValue (TransformerGateProcessor::stepId (s, "on"))->load() > 0.5f;
        const int mode = juce::roundToInt (proc.apvts.getRawParameterValue (TransformerGateProcessor::stepId (s, "mode"))->load());
        const float freq = currentFreq (s);

        float alpha = on ? 0.9f : 0.3f;
        if (s >= length)
            alpha *= 0.4f;

        const float x = (float) (s * columnWidth) + 6.0f, w = (float) columnWidth - 12.0f;
        const float top = yFor (freq);
        g.setColour (modeColour (mode).withAlpha (alpha * 0.45f));
        g.fillRect (x, top, w, bounds.getBottom() - top);
        g.setColour (modeColour (mode).withAlpha (alpha));
        g.fillRoundedRectangle (x - 2.0f, top - 2.5f, w + 4.0f, 5.0f, 2.5f);

        // With Shift active, a thin marker shows the frequency you actually hear
        if (std::abs (shift) > 0.005f)
        {
            const float shifted = TransformerGateProcessor::shiftedFreq (freq, shift, 20000.0f);
            g.setColour (juce::Colours::white.withAlpha (alpha * 0.8f));
            g.drawHorizontalLine ((int) yFor (shifted), x + 4.0f, x + w - 4.0f);
        }
    }

    // Grid labels go on top of the bars
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    for (float f : { 100.0f, 1000.0f, 10000.0f })
        g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f),
                    3, (int) yFor (f) - 12, 30, 11, juce::Justification::left);
}

void StepFreqLane::timerCallback()
{
    bool changed = false;
    auto check = [&] (float& shown, float now) { if (! juce::exactlyEqual (shown, now)) { shown = now; changed = true; } };

    for (int s = 0; s < TransformerGateProcessor::numSteps; ++s)
    {
        check (shownValues[(size_t) s * 3], currentFreq (s));
        check (shownValues[(size_t) s * 3 + 1], proc.apvts.getRawParameterValue (TransformerGateProcessor::stepId (s, "on"))->load());
        check (shownValues[(size_t) s * 3 + 2], proc.apvts.getRawParameterValue (TransformerGateProcessor::stepId (s, "mode"))->load());
    }
    check (shownShift, proc.apvts.getRawParameterValue ("shift")->load());
    const int length = (int) proc.apvts.getRawParameterValue ("length")->load();
    if (length != shownLength)
    {
        shownLength = length;
        changed = true;
    }
    if (changed)
        repaint();
}

//==============================================================================

TransformerGateEditor::TransformerGateEditor (TransformerGateProcessor& p)
    : AudioProcessorEditor (&p), proc (p), freqLane (p)
{
    lnf.setColour (juce::Slider::trackColourId, accent);
    lnf.setColour (juce::Slider::backgroundColourId, trackBack);
    lnf.setColour (juce::Slider::thumbColourId, juce::Colour (0xffeeeeee));
    setLookAndFeel (&lnf);

    auto& apvts = proc.apvts;

    rateBox.addItemList (TransformerGateProcessor::rateNames(), 1);
    addAndMakeVisible (rateBox);
    comboAttachments.push_back (std::make_unique<ComboAttachment> (apvts, "rate", rateBox));
    rateLabel.setText ("Rate", juce::dontSendNotification);
    addAndMakeVisible (rateLabel);

    addFader (lengthFader, lengthLabel, "length", "Steps");
    addFader (swingFader, swingLabel, "swing", "Swing");
    addFader (shiftFader, shiftLabel, "shift", "Shift");
    shiftFader.setTooltip ("Moves every step's frequency up or down together. Double-click to reset");
    addFader (gateFader, gateLabel, "gate", "Gate");
    addFader (depthFader, depthLabel, "depth", "Depth");
    addFader (smoothFader, smoothLabel, "smooth", "Smooth");
    addFader (resoFader, resoLabel, "reso", "Reso");
    addFader (mixFader, mixLabel, "mix", "Mix");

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
            const int mode = juce::roundToInt (index);
            modeButton->setButtonText (TransformerGateProcessor::modeNames()[mode]);
            modeButton->setColour (juce::TextButton::textColourOffId, modeColour (mode));
        });
        col.modeAttachment->sendInitialUpdate();
        col.modeButton.onClick = [modeParam, attachment = col.modeAttachment.get()]
        {
            const int next = (juce::roundToInt (modeParam->convertFrom0to1 (modeParam->getValue())) + 1) % TransformerGateProcessor::modeNames().size();
            attachment->setValueAsCompleteGesture ((float) next);
        };
        addAndMakeVisible (col.modeButton);

        // Value box under each step: shows the frequency, click it to type one
        auto* freqParam = apvts.getParameter (TransformerGateProcessor::stepId (s, "freq"));
        auto* freqValue = &col.freqValue;
        freqValue->setJustificationType (juce::Justification::centred);
        freqValue->setFont (juce::FontOptions (12.0f));
        freqValue->setEditable (true, true, false);
        freqValue->setTooltip ("Click to type a frequency, like 250 or 1.2k");
        col.freqAttachment = std::make_unique<juce::ParameterAttachment> (*freqParam, [freqParam, freqValue] (float hz)
        {
            freqValue->setText (freqParam->getText (freqParam->convertTo0to1 (hz), 8), juce::dontSendNotification);
        });
        col.freqAttachment->sendInitialUpdate();
        freqValue->onTextChange = [freqParam, freqValue, attachment = col.freqAttachment.get()]
        {
            attachment->setValueAsCompleteGesture (FaderSlider::parseTyped (*freqParam, freqValue->getText()));
            freqValue->setText (freqParam->getCurrentValueAsText(), juce::dontSendNotification);
        };
        addAndMakeVisible (col.freqValue);
    }
    addAndMakeVisible (freqLane);

    setSize (margin * 2 + columnWidth * TransformerGateProcessor::numSteps, 506);
    startTimerHz (30);
}

TransformerGateEditor::~TransformerGateEditor()
{
    setLookAndFeel (nullptr);
}

void TransformerGateEditor::addFader (FaderSlider& fader, juce::Label& label, const juce::String& paramId, const juce::String& name)
{
    fader.setTextBoxStyle (juce::Slider::TextBoxRight, false, 72, 22);
    addAndMakeVisible (fader);
    sliderAttachments.push_back (std::make_unique<SliderAttachment> (proc.apvts, paramId, fader));
    fader.setupFrom (*proc.apvts.getParameter (paramId));

    label.setText (name, juce::dontSendNotification);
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
    auto header = area.removeFromTop (headerHeight).withTrimmedTop (30);

    // Three columns of three rows: label on the left, slider with its value on the right
    const int colGap = 24;
    const int colWidth = (header.getWidth() - 2 * colGap) / 3;
    const int rowHeight = 26, rowGap = 3;
    juce::Component* controls[] = { &rateBox, &lengthFader, &swingFader, &gateFader, &depthFader, &smoothFader, &shiftFader, &resoFader, &mixFader };
    juce::Label* labels[] = { &rateLabel, &lengthLabel, &swingLabel, &gateLabel, &depthLabel, &smoothLabel, &shiftLabel, &resoLabel, &mixLabel };
    for (int i = 0; i < 9; ++i)
    {
        auto row = juce::Rectangle<int> (header.getX() + (i / 3) * (colWidth + colGap), header.getY() + (i % 3) * (rowHeight + rowGap),
                                         colWidth, rowHeight);
        labels[i]->setBounds (row.removeFromLeft (58));
        controls[i]->setBounds (i == 0 ? row.withSizeKeepingCentre (row.getWidth(), 24) : row);
    }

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
    auto grid = gridArea.reduced (0, 6);
    auto buttons = grid.removeFromTop (36 + 6 + 24);
    auto values = grid.removeFromBottom (valueRowHeight);
    grid.removeFromBottom (4);

    for (int s = 0; s < TransformerGateProcessor::numSteps; ++s)
    {
        auto col = juce::Rectangle<int> (buttons.getX() + s * columnWidth, buttons.getY(), columnWidth, buttons.getHeight()).reduced (4, 0);
        steps[(size_t) s].onButton.setBounds (col.removeFromTop (36));
        col.removeFromTop (6);
        steps[(size_t) s].modeButton.setBounds (col.removeFromTop (24));
        steps[(size_t) s].freqValue.setBounds (values.getX() + s * columnWidth, values.getY(), columnWidth, values.getHeight());
    }
    freqLane.setBounds (grid.withTrimmedTop (6).withWidth (columnWidth * TransformerGateProcessor::numSteps));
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
