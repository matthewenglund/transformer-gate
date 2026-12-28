#pragma once

#include <JuceHeader.h>

// Linear slider tuned for mouse use. A drag moves the value with the mouse from
// wherever you click (no jump to the click point), Shift-drag moves 5x finer,
// double-click returns to the parameter's default, and the value box can be
// clicked to type a number ("1.2k", "50%", "-6" all work).
class FaderSlider : public juce::Slider
{
public:
    explicit FaderSlider (bool vertical = false)
        : juce::Slider (vertical ? LinearVertical : LinearHorizontal, vertical ? TextBoxBelow : TextBoxRight)
    {
        setSliderSnapsToMousePosition (false);
        setVelocityModeParameters (1.0, 1, 0.0, false);   // no modifier switches to velocity mode
        setColour (textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (textBoxBackgroundColourId, juce::Colours::transparentBlack);
    }

    // Call after the SliderAttachment is made (the attachment sets its own text parser)
    void setupFrom (juce::RangedAudioParameter& param)
    {
        const auto range = param.getNormalisableRange();
        setDoubleClickReturnValue (true, param.convertFrom0to1 (param.getDefaultValue()));
        getProperties().set ("bipolar", range.start < 0.0f && juce::approximatelyEqual (-range.start, range.end));   // fill from zero

        valueFromTextFunction = [&param] (const juce::String& typed) { return (double) parseTyped (param, typed); };
    }

    // Reads the first number in typed text, then applies the units the parameter displays
    // ("k" multiplies by 1000, "ms" divides by 1000, and on a "%" display 50 means 0.5).
    // Returns a value in parameter units.
    static float parseTyped (juce::RangedAudioParameter& param, const juce::String& typed)
    {
        const auto text = typed.trim().toLowerCase();
        const auto r = param.getNormalisableRange();
        const int start = text.indexOfAnyOf ("0123456789.-+");
        if (start < 0)
            return param.convertFrom0to1 (param.getValue());
        double value = text.substring (start).getDoubleValue();
        const auto shown = param.getCurrentValueAsText().toLowerCase();
        if (text.containsChar ('k'))
            value *= 1000.0;
        if (text.contains ("ms") || (shown.contains ("ms") && ! text.containsChar ('s')))
            value /= 1000.0;   // "200 ms", or a bare "200" while the display is in ms
        if (shown.containsChar ('%'))
            value /= 100.0;
        return r.snapToLegalValue (juce::jlimit (r.start, r.end, (float) value));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        // One full sweep of the track covers the whole range, so the thumb follows the mouse
        const int track = isHorizontal() ? getWidth() - getTextBoxWidth() : getHeight() - getTextBoxHeight();
        setMouseDragSensitivity (juce::jmax (60, track) * (e.mods.isShiftDown() ? 5 : 1));
        juce::Slider::mouseDown (e);
    }
};

// Draws FaderSliders as a thick rounded track with a filled bar and a large thumb.
// Bipolar ranges (like -3 to +3) fill from zero instead of from the left.
struct FaderDrawing
{
    static constexpr int thumbRadius = 8;

    static void draw (juce::Graphics& g, int x, int y, int width, int height, float sliderPos, juce::Slider& slider)
    {
        const bool horizontal = slider.isHorizontal();
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
        const float thickness = 6.0f;
        const auto track = horizontal ? bounds.withSizeKeepingCentre (bounds.getWidth() + 2.0f * thumbRadius, thickness)
                                      : bounds.withSizeKeepingCentre (thickness, bounds.getHeight() + 2.0f * thumbRadius);

        g.setColour (slider.findColour (juce::Slider::backgroundColourId));
        g.fillRoundedRectangle (track, thickness * 0.5f);

        float from = horizontal ? bounds.getX() : bounds.getBottom();
        if ((bool) slider.getProperties()["bipolar"])
        {
            const auto zero = (float) slider.valueToProportionOfLength (0.0);
            from = horizontal ? bounds.getX() + zero * bounds.getWidth() : bounds.getBottom() - zero * bounds.getHeight();
        }
        const float lo = juce::jmin (from, sliderPos), hi = juce::jmax (from, sliderPos);
        const auto fill = horizontal ? juce::Rectangle<float> (lo, track.getY(), hi - lo, thickness)
                                     : juce::Rectangle<float> (track.getX(), lo, thickness, hi - lo);
        g.setColour (slider.findColour (juce::Slider::trackColourId));
        g.fillRoundedRectangle (fill, thickness * 0.5f);

        const auto thumb = horizontal ? juce::Rectangle<float> (12.0f, 20.0f).withCentre ({ sliderPos, bounds.getCentreY() })
                                      : juce::Rectangle<float> (22.0f, 12.0f).withCentre ({ bounds.getCentreX(), sliderPos });
        g.setColour (slider.findColour (juce::Slider::thumbColourId));
        g.fillRoundedRectangle (thumb, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawRoundedRectangle (thumb.reduced (0.5f), 3.0f, 1.0f);
    }
};
