#pragma once

#include <JuceHeader.h>
#include <functional>

// Shared Our360 look (hub). Same drawing as Channel Link's editor:
// black panel, SSL-style black knobs with a white pointer and dotted scale,
// square switches that light amber. The plug-in still has its own copy
// (ChannelLinkLookAndFeel); it can move to this file later.

namespace our360
{

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, juce::Colours::black);
        setColour(juce::Label::textColourId, juce::Colour(0xffd8d8d8));
        setColour(juce::Slider::rotarySliderFillColourId, juce::Colours::white);       // pointer
        setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff6e6e6e)); // knob rim
        setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e1e1e));
        setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xfff5a623));
        setColour(juce::TextButton::textColourOffId, juce::Colour(0xffd0d0d0));
        setColour(juce::TextButton::textColourOnId, juce::Colours::black);
        setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff3a3a3a));
        setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff0c0c0c));
        setColour(juce::TextEditor::textColourId, juce::Colour(0xffd0d0d0));
        setColour(juce::TextEditor::outlineColourId, juce::Colour(0xff2a2a2a));
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float startAngle, float endAngle,
                          juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<float>((float)x, (float)y,
                                                   (float)width, (float)height).reduced(2.0f);
        const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float knobRadius = radius * 0.72f;
        const float alpha = slider.isEnabled() ? 1.0f : 0.4f;

        // Dotted scale, as printed around SSL knobs
        g.setColour(juce::Colour(0xff9a9a9a).withMultipliedAlpha(alpha));

        for (int i = 0; i <= 10; ++i)
        {
            const float angle = startAngle + (endAngle - startAngle) * (float)i / 10.0f;
            const auto dot = centre.getPointOnCircumference(radius - 2.0f, angle);
            const float size = (i == 0 || i == 5 || i == 10) ? 3.0f : 2.2f;
            g.fillEllipse(juce::Rectangle<float>(size, size).withCentre(dot));
        }

        const auto knob = juce::Rectangle<float>(knobRadius * 2.0f, knobRadius * 2.0f)
                              .withCentre(centre);

        // Shadow
        g.setColour(juce::Colours::black.withAlpha(0.6f * alpha));
        g.fillEllipse(knob.translated(0.0f, 2.0f).expanded(1.0f));

        // Black knob body with a soft top highlight
        g.setGradientFill(juce::ColourGradient(
            juce::Colour(0xff3c3c3c).withMultipliedAlpha(alpha), centre.x, knob.getY(),
            juce::Colour(0xff050505).withMultipliedAlpha(alpha), centre.x, knob.getBottom(),
            false));
        g.fillEllipse(knob);

        // Knurled skirt rim and cap. The rim lights amber where a knob's
        // rotarySliderOutlineColourId is changed (HF/LF in Bell mode).
        const auto rim = slider.findColour(juce::Slider::rotarySliderOutlineColourId);
        const bool rimLit = rim != findColour(juce::Slider::rotarySliderOutlineColourId);

        g.setColour(rim.withMultipliedAlpha(alpha));
        g.drawEllipse(knob, rimLit ? 2.4f : 1.2f);

        const auto cap = knob.reduced(knobRadius * 0.22f);
        g.setGradientFill(juce::ColourGradient(
            juce::Colour(0xff2a2a2a).withMultipliedAlpha(alpha), centre.x, cap.getY(),
            juce::Colour(0xff0a0a0a).withMultipliedAlpha(alpha), centre.x, cap.getBottom(),
            false));
        g.fillEllipse(cap);

        // Pointer line (colour: rotarySliderFillColourId)
        const float angle = startAngle + sliderPos * (endAngle - startAngle);
        juce::Path pointer;
        pointer.addRoundedRectangle(-1.5f, -knobRadius + 2.0f, 3.0f, knobRadius * 0.6f, 1.5f);

        g.setColour(slider.findColour(juce::Slider::rotarySliderFillColourId)
                        .withMultipliedAlpha(alpha));
        g.fillPath(pointer, juce::AffineTransform::rotation(angle)
                                .translated(centre.x, centre.y));
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                          bool isHighlighted, bool isDown) override
    {
        const auto area = button.getLocalBounds().toFloat().reduced(1.5f);
        const bool on = button.getToggleState();

        auto fill = on ? juce::Colour(0xfff5a623) : juce::Colour(0xff2a2a2a);

        if (isHighlighted)
            fill = fill.brighter(0.08f);

        if (isDown)
            fill = fill.darker(0.2f);

        if (!button.isEnabled())
            fill = fill.withMultipliedAlpha(0.4f);

        g.setColour(fill);
        g.fillRoundedRectangle(area, 3.0f);

        g.setColour(on ? juce::Colour(0xffffd27a) : juce::Colour(0xff555555));
        g.drawRoundedRectangle(area, 3.0f, 1.0f);

        g.setColour(on ? juce::Colours::black : juce::Colour(0xffd0d0d0));
        g.setFont(juce::Font(12.0f, juce::Font::bold));
        g.drawFittedText(button.getButtonText(), area.toNearestInt(),
                         juce::Justification::centred, 1);
    }
};

// Rotary knob that also acts as a push button (a click without dragging),
// like the encoder push on the hardware controller (HF/LF shelf/bell).
// Alt+click calls onAltClick instead (reset to default) when it is set.
class PushSlider : public juce::Slider
{
public:
    std::function<void()> onPush;
    std::function<void()> onAltClick;

    void mouseDown(const juce::MouseEvent& e) override
    {
        altClicked = e.mods.isAltDown() && onAltClick != nullptr;

        if (altClicked)
        {
            onAltClick();
            return;
        }

        juce::Slider::mouseDown(e);
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!altClicked)
            juce::Slider::mouseDrag(e);
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (altClicked)
        {
            altClicked = false;
            return;
        }

        juce::Slider::mouseUp(e);

        if (e.mouseWasClicked() && onPush != nullptr)
            onPush();
    }

private:
    bool altClicked = false;
};


} // namespace our360
