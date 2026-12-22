#pragma once

// Console-style ("skeuomorphic") look of Our360 Strip, drawn entirely in code so it scales:
// knurled knobs with coloured caps per section, illuminated square push buttons,
// LED-segment meters and a dark brushed-metal plate. An original design in the spirit of
// a large-format console; no third-party artwork or logos.
//
// Knob / button colours come from the component ID (the logical parameter ID).
//
// Images (plugins/OwnStrip/Assets):
//   knobs  - top-view bodies without a pointer; the pointer and an extra drop shadow are
//            drawn in code, so only the pointer turns and the body keeps its lighting;
//   buttons- off / lit pairs, the text is drawn in code;
//   LEDs   - one meter cell off / red / yellow / green, used for every meter segment.
// Without the images (OWNSTRIP_KNOB_IMAGES=0) everything is drawn in code.

#include <JuceHeader.h>
#include "Our360LookAndFeel.h"

#ifndef OWNSTRIP_KNOB_IMAGES
 #define OWNSTRIP_KNOB_IMAGES 1
#endif

#if OWNSTRIP_KNOB_IMAGES
 #include "BinaryData.h"
#endif

namespace ownstrip
{
    namespace colours
    {
        const juce::Colour plateTop    { 0xff404145 };   // anodised dark aluminium, lit from above
        const juce::Colour plateBottom { 0xff222326 };
        const juce::Colour engraveDark { 0xff101113 };
        const juce::Colour engraveLight{ 0x2effffff };
        const juce::Colour print       { 0xfff0f0ec };   // white panel print
        const juce::Colour printDim    { 0xffb8bab6 };
        const juce::Colour window      { 0xff050506 };   // meter window

        const juce::Colour ledGreen  { 0xff52e05c };
        const juce::Colour ledYellow { 0xffffd23c };
        const juce::Colour ledRed    { 0xffff3b30 };
        const juce::Colour ledAmber  { 0xffffa21f };

        // Knob caps by section.
        inline juce::Colour capFor (const juce::String& id)
        {
            if (id.startsWith ("eq.hf"))  return juce::Colour (0xffc8262b);   // red
            if (id.startsWith ("eq.hmf")) return juce::Colour (0xff2f8f45);   // green
            if (id.startsWith ("eq.lmf")) return juce::Colour (0xff2a5fb8);   // blue
            if (id.startsWith ("eq.lf"))  return juce::Colour (0xff5a3a26);   // brown
            if (id.startsWith ("eq.hp") || id.startsWith ("eq.lp"))
                                          return juce::Colour (0xffd8d6cf);   // light grey
            if (id.startsWith ("comp."))  return juce::Colour (0xff8c8f94);   // grey
            if (id.startsWith ("gate."))  return juce::Colour (0xff3f9a4c);   // green
            return juce::Colour (0xff1c1d20);                                 // black (trims)
        }

        // Light of a push button when on.
        inline juce::Colour lightFor (const juce::String& id)
        {
            if (id.startsWith ("comp."))   return ledYellow;
            if (id.startsWith ("gate."))   return ledGreen;
            if (id == "dyn.in" || id == "global.phase" || id == "bus.in") return ledRed;
            if (id == "sat.in") return ledAmber;
            if (id == "hub.play" || id == "hub.rewind" || id == "hub.forward" || id == "hub.stop")
                return ledGreen;   // Our360 hub transport: dark caps, lit green
            if (id == "hub.rec") return ledRed;
            return ledAmber;
        }
    }

    // Knob body image and where its cap is (fractions of the image size, measured when the
    // images were cut): cap centre, cap radius / width, body radius / width.
    struct KnobImage
    {
        juce::Image image;
        float capX = 0.5f, capY = 0.48f, capR = 0.33f, bodyR = 0.438f;
    };

    struct ButtonImages { juce::Image off, on; bool darkOff = true; };

    class LookAndFeel : public our360::LookAndFeel
    {
    public:
        LookAndFeel()
        {
            setColour (juce::Label::textColourId, colours::print);

           #if OWNSTRIP_KNOB_IMAGES
            auto img = [] (const void* data, int size) { return juce::ImageCache::getFromMemory (data, size); };
            auto knob = [&] (const void* data, int size, float cx, float cy, float r)
            {
                return KnobImage { img (data, size), cx, cy, r, 0.438f };
            };
            using namespace BinaryData;
            knobRed    = knob (knob_red_png,    knob_red_pngSize,    0.4985f, 0.4796f, 0.3240f);
            knobBlack  = knob (knob_black_png,  knob_black_pngSize,  0.4964f, 0.4719f, 0.3318f);
            knobBlue   = knob (knob_blue_png,   knob_blue_pngSize,   0.5030f, 0.4785f, 0.3266f);
            knobGreen  = knob (knob_green_png,  knob_green_pngSize,  0.5059f, 0.4793f, 0.3251f);
            knobBrown  = knob (knob_brown_png,  knob_brown_pngSize,  0.5055f, 0.4803f, 0.3242f);
            knobSilver = knob (knob_silver_png, knob_silver_pngSize, 0.5040f, 0.4672f, 0.3316f);

            rectAmber = { img (button_grey_off_png, button_grey_off_pngSize), img (button_amber_on_png, button_amber_on_pngSize), false };
            rectRed   = { img (button_dark_off_png, button_dark_off_pngSize), img (button_red_on_png, button_red_on_pngSize), true };
            rectGreen = { img (button_dark_off_png, button_dark_off_pngSize), img (button_green_on_png, button_green_on_pngSize), true };
            squareAmber = { img (square_off_png, square_off_pngSize), img (square_amber_on_png, square_amber_on_pngSize), true };
            squareRed   = { img (square_off_png, square_off_pngSize), img (square_red_on_png, square_red_on_pngSize), true };
            squareGreen = { img (square_off_png, square_off_pngSize), img (square_green_on_png, square_green_on_pngSize), true };

            ledOff = img (led_off_png, led_off_pngSize);
            ledRed = img (led_red_png, led_red_pngSize);
            ledYellow = img (led_yellow_png, led_yellow_pngSize);
            ledGreen = img (led_green_png, led_green_pngSize);
           #endif
        }

        // Which knob body a parameter gets.
        const KnobImage& knobImageFor (const juce::String& id) const
        {
            if (id.startsWith ("eq.hf"))  return knobRed;
            if (id.startsWith ("eq.hmf")) return knobGreen;
            if (id.startsWith ("eq.lmf")) return knobBlue;
            if (id.startsWith ("eq.lf"))  return knobBlack;   // as S/C HPF on the bus
            if (id.startsWith ("eq.hp") || id.startsWith ("eq.lp")) return knobBlack;
            if (id.startsWith ("comp."))  return knobBlack;
            if (id.startsWith ("gate."))  return knobGreen;

            // Our360 Bus
            if (id == "bus.threshold" || id == "bus.ratio") return knobRed;
            if (id == "bus.attack" || id == "bus.release")  return knobBlack;
            if (id == "bus.makeup")                         return knobBlue;
            if (id == "bus.mix")                            return knobGreen;
            if (id == "sat.drive")                          return knobBrown;
            return knobBlack;
        }

        // One meter LED (any size). colour: 0 red, 1 yellow, 2 green.
        // Returns false when there are no images (the caller draws it itself).
        bool drawLed (juce::Graphics& g, juce::Rectangle<float> r, int colour, bool lit) const
        {
            const auto& image = ! lit ? ledOff : colour == 0 ? ledRed : colour == 1 ? ledYellow : ledGreen;
            if (! image.isValid())
                return false;
            g.setOpacity (1.0f);   // images take the current colour's alpha
            g.drawImage (image, r, juce::RectanglePlacement::stretchToFit);
            return true;
        }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                               float sliderPos, float startAngle, float endAngle,
                               juce::Slider& slider) override
        {
            const auto& knob = knobImageFor (slider.getComponentID());

            if (knob.image.isValid())
            {
                drawImageKnob (g, knob, x, y, width, height, sliderPos, startAngle, endAngle, slider);
                return;
            }

            const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (1.0f);
            const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
            const auto c = bounds.getCentre();
            const float alpha = slider.isEnabled() ? 1.0f : 0.45f;

            // Printed scale: dots, bigger at both ends and the centre.
            g.setColour (colours::print.withMultipliedAlpha (0.9f * alpha));
            for (int i = 0; i <= 10; ++i)
            {
                const float a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
                const float size = (i == 0 || i == 5 || i == 10) ? radius * 0.085f : radius * 0.06f;
                g.fillEllipse (juce::Rectangle<float> (size, size).withCentre (c.getPointOnCircumference (radius - size, a)));
            }

            const float skirtR = radius * 0.74f;
            const float capR = skirtR * 0.66f;
            const auto skirt = juce::Rectangle<float> (skirtR * 2.0f, skirtR * 2.0f).withCentre (c);

            // Bell / special rim (rotarySliderOutlineColourId changed): an amber glow ring.
            const auto rim = slider.findColour (juce::Slider::rotarySliderOutlineColourId);
            const bool rimLit = rim != findColour (juce::Slider::rotarySliderOutlineColourId);
            if (rimLit)
            {
                for (int i = 3; i >= 1; --i)
                {
                    g.setColour (rim.withAlpha (0.12f * (float) i * alpha));
                    g.drawEllipse (skirt.expanded ((float) i * radius * 0.035f), radius * 0.05f);
                }
            }

            // Drop shadow.
            g.setColour (juce::Colours::black.withAlpha (0.35f * alpha));
            g.fillEllipse (skirt.translated (0.0f, skirtR * 0.12f).expanded (skirtR * 0.06f));
            g.setColour (juce::Colours::black.withAlpha (0.5f * alpha));
            g.fillEllipse (skirt.translated (0.0f, skirtR * 0.06f));

            // Knurled skirt.
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4b4e53).withMultipliedAlpha (alpha), c.x - skirtR * 0.5f, c.y - skirtR,
                                                     juce::Colour (0xff111214).withMultipliedAlpha (alpha), c.x + skirtR * 0.4f, c.y + skirtR, false));
            g.fillEllipse (skirt);

            const float angle = startAngle + sliderPos * (endAngle - startAngle);
            for (int i = 0; i < 40; ++i)
            {
                const float a = angle + juce::MathConstants<float>::twoPi * (float) i / 40.0f;
                const auto p1 = c.getPointOnCircumference (skirtR * 0.97f, a);
                const auto p2 = c.getPointOnCircumference (capR * 1.12f, a);
                g.setColour ((i % 2 == 0 ? juce::Colours::black : juce::Colours::white).withAlpha (0.16f * alpha));
                g.drawLine ({ p1, p2 }, juce::jmax (0.8f, radius * 0.018f));
            }

            g.setColour (juce::Colours::black.withAlpha (0.8f * alpha));
            g.drawEllipse (skirt, 1.0f);

            // Coloured cap with a soft dome highlight.
            const auto capColour = colours::capFor (slider.getComponentID());
            const auto cap = juce::Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c);

            g.setColour (juce::Colours::black.withAlpha (0.55f * alpha));
            g.fillEllipse (cap.translated (0.0f, capR * 0.08f).expanded (capR * 0.05f));

            g.setGradientFill (juce::ColourGradient (capColour.brighter (0.45f).withMultipliedAlpha (alpha), c.x - capR * 0.4f, c.y - capR,
                                                     capColour.darker (0.55f).withMultipliedAlpha (alpha), c.x + capR * 0.3f, c.y + capR, false));
            g.fillEllipse (cap);

            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.32f * alpha), c.x - capR * 0.25f, c.y - capR * 0.75f,
                                                     juce::Colours::white.withAlpha (0.0f), c.x, c.y + capR * 0.1f, true));
            g.fillEllipse (cap.reduced (capR * 0.12f).translated (-capR * 0.08f, -capR * 0.12f));

            g.setColour (juce::Colours::black.withAlpha (0.5f * alpha));
            g.drawEllipse (cap, juce::jmax (0.8f, radius * 0.02f));

            // White pointer line across the cap and onto the skirt.
            juce::Path pointer;
            const float w = juce::jmax (1.6f, radius * 0.075f);
            pointer.addRoundedRectangle (-w * 0.5f, -skirtR * 0.96f, w, skirtR * 0.96f - capR * 0.15f, w * 0.5f);
            const auto transform = juce::AffineTransform::rotation (angle).translated (c.x, c.y);

            g.setColour (juce::Colours::black.withAlpha (0.45f * alpha));
            g.fillPath (pointer, transform.translated (0.0f, 1.0f));
            g.setColour (juce::Colour (0xfffafaf6).withMultipliedAlpha (alpha));
            g.fillPath (pointer, transform);
        }

        void drawImageKnob (juce::Graphics& g, const KnobImage& knob, int x, int y, int width, int height,
                            float sliderPos, float startAngle, float endAngle, juce::Slider& slider)
        {
            const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (1.0f);
            const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
            const auto c = bounds.getCentre().translated (0.0f, -radius * 0.04f);
            const float alpha = slider.isEnabled() ? 1.0f : 0.45f;

            // Printed scale around the cap centre. A stepped knob (interval, e.g. bus ratio
            // 2 / 4 / 10) gets one big dot per position; others 11 dots, ends and middle bigger.
            const double span = slider.getMaximum() - slider.getMinimum();
            const double step = slider.getInterval();
            const int positions = step > 0.0 ? juce::roundToInt (span / step) : 0;
            const bool stepped = positions >= 1 && positions <= 10;
            const int divisions = stepped ? positions : 10;

            g.setColour (colours::print.withMultipliedAlpha (0.9f * alpha));
            for (int i = 0; i <= divisions; ++i)
            {
                const float a = startAngle + (endAngle - startAngle) * (float) i / (float) divisions;
                const bool big = stepped || i == 0 || i == 5 || i == 10;
                const float size = big ? radius * 0.085f : radius * 0.06f;
                g.fillEllipse (juce::Rectangle<float> (size, size).withCentre (c.getPointOnCircumference (radius - size, a)));
            }

            // Body image: body radius 0.8 x radius, cap centre on c.
            const float iw = (float) knob.image.getWidth();
            const float ih = (float) knob.image.getHeight();
            const float scale = radius * 0.80f / (knob.bodyR * iw);
            const float capR = knob.capR * iw * scale;
            const float bodyR = knob.bodyR * iw * scale;

            const auto place = juce::AffineTransform::scale (scale)
                                   .translated (c.x - knob.capX * iw * scale, c.y - knob.capY * ih * scale);

            // Soft ambient shadow all around the body, a little longer towards the bottom.
            {
                const auto sc = c.translated (0.0f, bodyR * 0.10f);
                const float outer = bodyR * 1.42f;
                juce::ColourGradient shadow (juce::Colours::black.withAlpha (0.62f * alpha), sc.x, sc.y,
                                             juce::Colours::transparentBlack, sc.x + outer, sc.y, true);
                shadow.addColour (0.62, juce::Colours::black.withAlpha (0.55f * alpha));
                shadow.addColour (0.80, juce::Colours::black.withAlpha (0.22f * alpha));
                g.setGradientFill (shadow);
                g.fillEllipse (juce::Rectangle<float> (outer * 2.0f, outer * 2.0f).withCentre (sc));
            }

            // Bell / special rim: amber glow around the body.
            const auto rim = slider.findColour (juce::Slider::rotarySliderOutlineColourId);
            if (rim != findColour (juce::Slider::rotarySliderOutlineColourId))
            {
                const auto ring = juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (c);
                for (int i = 3; i >= 1; --i)
                {
                    g.setColour (rim.withAlpha (0.16f * (float) i * alpha));
                    g.drawEllipse (ring.expanded ((float) i * radius * 0.035f), radius * 0.05f);
                }
            }

            g.setOpacity (alpha);
            g.drawImageTransformed (knob.image, place, false);

            // Pointer: white line on the cap, turning about the cap centre.
            const float angle = startAngle + sliderPos * (endAngle - startAngle);
            const float w = juce::jmax (1.6f, capR * 0.13f);
            juce::Path pointer;
            pointer.addRoundedRectangle (-w * 0.5f, -capR * 1.02f, w, capR * 0.95f, w * 0.5f);
            const auto turn = juce::AffineTransform::rotation (angle).translated (c.x, c.y);

            g.setColour (juce::Colours::black.withAlpha (0.35f * alpha));
            g.fillPath (pointer, turn.translated (0.6f, 1.0f));
            g.setColour (juce::Colour (0xfffbfbf7).withMultipliedAlpha (alpha));
            g.fillPath (pointer, turn);
        }

        void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                               bool isHighlighted, bool isDown) override
        {
            if (drawImageButton (g, button, isHighlighted, isDown))
                return;

            const auto outer = button.getLocalBounds().toFloat().reduced (1.0f);
            const bool on = button.getToggleState();
            const float corner = juce::jmin (outer.getWidth(), outer.getHeight()) * 0.08f;
            const float inset = juce::jmax (2.0f, outer.getHeight() * 0.09f);
            const auto light = colours::lightFor (button.getComponentID());
            const float alpha = button.isEnabled() ? 1.0f : 0.45f;

            // Glow around a lit button.
            if (on)
            {
                for (int i = 3; i >= 1; --i)
                {
                    g.setColour (light.withAlpha (0.07f * (float) i * alpha));
                    g.fillRoundedRectangle (outer.expanded ((float) i * 1.2f), corner + (float) i);
                }
            }

            // Recessed bezel.
            g.setColour (juce::Colour (0xff09090a));
            g.fillRoundedRectangle (outer, corner);
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.drawLine (outer.getX() + corner, outer.getBottom() - 0.5f, outer.getRight() - corner, outer.getBottom() - 0.5f, 1.0f);

            // Cap: plastic when off, lit from inside when on.
            auto cap = outer.reduced (inset);
            if (isDown)
                cap = cap.translated (0.0f, 0.8f);

            if (on)
            {
                g.setGradientFill (juce::ColourGradient (light.brighter (0.55f), cap.getCentreX(), cap.getCentreY(),
                                                         light.darker (0.25f), cap.getX(), cap.getY(), true));
            }
            else
            {
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff45484d), cap.getCentreX(), cap.getY(),
                                                         juce::Colour (0xff1d1e21), cap.getCentreX(), cap.getBottom(), false));
            }
            g.fillRoundedRectangle (cap, corner * 0.7f);

            if (isHighlighted && ! on)
            {
                g.setColour (juce::Colours::white.withAlpha (0.05f));
                g.fillRoundedRectangle (cap, corner * 0.7f);
            }

            // Top edge highlight of the cap.
            g.setColour (juce::Colours::white.withAlpha (on ? 0.45f : 0.18f));
            g.drawLine (cap.getX() + 2.0f, cap.getY() + 0.8f, cap.getRight() - 2.0f, cap.getY() + 0.8f, 1.0f);

            g.setColour (on ? juce::Colour (0xff1a1206) : colours::print.withMultipliedAlpha (0.9f * alpha));
            g.setFont (juce::FontOptions (juce::jlimit (9.0f, 15.0f, cap.getHeight() * 0.42f), juce::Font::bold));
            g.drawFittedText (button.getButtonText(), cap.toNearestInt().reduced (2, 0),
                              juce::Justification::centred, 1, 0.6f);
        }

        bool drawImageButton (juce::Graphics& g, juce::ToggleButton& button, bool isHighlighted, bool isDown)
        {
            const auto bounds = button.getLocalBounds().toFloat();
            const bool square = bounds.getWidth() < bounds.getHeight() * 1.3f;
            const auto light = colours::lightFor (button.getComponentID());
            const bool red = light == colours::ledRed;
            const bool green = light == colours::ledGreen;

            const auto& set = square ? (red ? squareRed : green ? squareGreen : squareAmber)
                                     : (red ? rectRed : green ? rectGreen : rectAmber);
            const bool on = button.getToggleState();
            const auto& image = on ? set.on : set.off;

            if (! image.isValid())
                return false;

            const float alpha = button.isEnabled() ? 1.0f : 0.45f;
            auto area = bounds;
            if (isDown)
                area = area.translated (0.0f, 1.0f);

            g.setOpacity (alpha);
            g.drawImage (image, area, juce::RectanglePlacement::stretchToFit);

            if (isHighlighted && ! on)
            {
                g.setColour (juce::Colours::white.withAlpha (0.06f));
                g.fillRoundedRectangle (area.reduced (area.getHeight() * 0.18f), 3.0f);
            }

            // Text sits on the cap (the images have a bezel and a shadow around it).
            const auto cap = area.reduced (area.getWidth() * 0.12f, area.getHeight() * 0.2f).translated (0.0f, -area.getHeight() * 0.03f);
            const bool darkText = on || ! set.darkOff;
            g.setColour ((darkText ? juce::Colour (0xff1c1408) : colours::print).withMultipliedAlpha (alpha));
            g.setFont (juce::FontOptions (juce::jlimit (8.5f, 15.0f, cap.getHeight() * 0.5f), juce::Font::bold));
            g.drawFittedText (button.getButtonText(), cap.toNearestInt(), juce::Justification::centred, 1, 0.55f);
            return true;
        }

    private:
        KnobImage knobBlack, knobBlue, knobGreen, knobRed, knobBrown, knobSilver;
        ButtonImages rectAmber, rectRed, rectGreen, squareAmber, squareRed, squareGreen;
        juce::Image ledOff, ledRed, ledYellow, ledGreen;
    };
}
