#include "PluginEditor.h"

namespace
{
    constexpr float levelBottom = -60.0f; // level meters: -60 .. +6 dBFS

    float toDb (float gain) { return juce::Decibels::gainToDecibels (gain, -100.0f); }
}

// ==================================================================== meters

void OwnStripMeters::fall (Bar& b, float db, float frameSeconds, bool reduction)
{
    if (! reduction)
    {
        // Peak meter: instant rise, falls 26 dB/s; hold 1.5 s.
        b.shown = db > b.shown ? db : juce::jmax (db, b.shown - 26.0f * frameSeconds);
        b.holdAge += frameSeconds;
        if (db >= b.hold || b.holdAge > 1.5f) { b.hold = db; b.holdAge = 0.0f; }
    }
    else
    {
        // Reduction (dB <= 0): follows the DSP, which is already smoothed; deepest value held 1.5 s.
        b.shown = db;
        b.holdAge += frameSeconds;
        if (db <= b.hold || b.holdAge > 1.5f) { b.hold = db; b.holdAge = 0.0f; }
    }
}

void OwnStripMeters::update (const OwnStripProcessor::Meters& m, float frameSeconds)
{
    for (int ch = 0; ch < 2; ++ch)
    {
        fall (in[ch], toDb (m.inPeak[ch]), frameSeconds, false);
        fall (out[ch], toDb (m.outPeak[ch]), frameSeconds, false);
    }
    fall (gr, m.compGrDb, frameSeconds, true);
    fall (gate, m.gateDb, frameSeconds, true);
    repaint();
}

void OwnStripMeters::paint (juce::Graphics& g)
{
    namespace col = ownstrip::colours;

    const auto area = getLocalBounds().toFloat();
    const float s = juce::jmax (0.6f, area.getWidth() / 120.0f);   // local scale

    const float titleH = 18.0f * s;
    const float readH = 15.0f * s;
    const float labelH = 16.0f * s;

    g.setColour (col::print);
    g.setFont (juce::FontOptions (juce::jmax (10.0f, 13.0f * s), juce::Font::bold));
    g.drawText ("METERS", area.withHeight (titleH), juce::Justification::centred);

    // Recessed black window with the LED columns.
    auto window = area.withTrimmedTop (titleH + readH + 3.0f * s).withTrimmedBottom (labelH + 2.0f * s);
    g.setColour (col::engraveLight);
    g.drawRoundedRectangle (window.translated (0.0f, 1.0f), 3.0f * s, 1.0f);
    g.setColour (col::window);
    g.fillRoundedRectangle (window, 3.0f * s);
    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (window, 3.0f * s, 1.2f);

    const auto leds = window.reduced (4.0f * s, 5.0f * s);

    const float gap = 6.0f * s;
    const float unit = (leds.getWidth() - 3.0f * gap) / 6.0f;

    // Segment thresholds, top to bottom (equal spacing, like printed LED scales).
    static const float levelSteps[] = { 6, 3, 0, -2, -4, -6, -8, -10, -12, -15, -18, -21, -24, -30, -36, -42, -48, -54, -60 };
    static const float grSteps[]    = { -1, -2, -3, -4, -6, -8, -10, -12, -14, -16, -18, -20 };
    static const float gateSteps[]  = { -2, -4, -6, -8, -10, -14, -18, -24, -30, -36, -42, -48 };

    auto* lnf = dynamic_cast<ownstrip::LookAndFeel*> (&getLookAndFeel());

    auto segment = [&] (juce::Rectangle<float> r, juce::Colour c, bool lit)
    {
        if (lnf != nullptr)
        {
            const int index = c == col::ledRed ? 0 : c == col::ledYellow ? 1 : 2;
            if (lnf->drawLed (g, r, index, lit))
                return;
        }

        if (lit)
        {
            g.setColour (c.withAlpha (0.28f));
            g.fillRoundedRectangle (r.expanded (1.6f * s, 1.2f * s), 2.0f * s);
            g.setGradientFill (juce::ColourGradient (c.brighter (0.6f), r.getCentreX(), r.getCentreY(),
                                                     c, r.getX(), r.getY(), true));
        }
        else
        {
            g.setColour (c.withMultipliedBrightness (0.16f).withMultipliedSaturation (0.7f));
        }
        g.fillRoundedRectangle (r, 1.2f * s);
    };

    // One column of segments. litFn(step index) decides whether a segment is on.
    auto column = [&] (juce::Rectangle<float> r, int count, auto colourFn, auto litFn)
    {
        const float pitch = r.getHeight() / (float) count;
        for (int k = 0; k < count; ++k)
        {
            auto seg = juce::Rectangle<float> (r.getX(), r.getY() + (float) k * pitch, r.getWidth(), pitch);
            if (lnf == nullptr)
                seg = seg.reduced (0.0f, juce::jmax (0.8f, pitch * 0.16f));
            segment (seg, colourFn (k), litFn (k));
        }
    };

    auto levelColour = [] (float db) { return db > 0.0f ? col::ledRed : db > -6.0f ? col::ledYellow : col::ledGreen; };

    auto readout = [&] (juce::Rectangle<float> r, const juce::String& text, juce::Colour c)
    {
        g.setColour (juce::Colours::black);
        g.fillRoundedRectangle (r, 2.0f * s);
        g.setColour (col::engraveLight);
        g.drawRoundedRectangle (r.translated (0.0f, 1.0f), 2.0f * s, 0.8f);
        g.setColour (c);
        g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), juce::jmax (8.5f, 10.5f * s), juce::Font::bold));
        g.drawFittedText (text, r.toNearestInt(), juce::Justification::centred, 1, 0.5f);
    };

    struct Group { const char* name; int bars; };
    const Group groups[] = { { "IN", 2 }, { "GR", 1 }, { "GATE", 1 }, { "OUT", 2 } };

    float x = leds.getX();
    for (int gi = 0; gi < 4; ++gi)
    {
        const float w = unit * (float) groups[gi].bars;
        const auto colRect = juce::Rectangle<float> (x, leds.getY(), w, leds.getHeight());
        const auto readRect = juce::Rectangle<float> (x - gap * 0.4f, area.getY() + titleH, w + gap * 0.8f, readH);

        if (gi == 0 || gi == 3)
        {
            const Bar* bars = gi == 0 ? in : out;
            const float barGap = 2.0f * s;
            const float bw = (w - barGap) * 0.5f;
            const int n = (int) std::size (levelSteps);

            for (int ch = 0; ch < 2; ++ch)
            {
                const auto r = colRect.withX (x + (float) ch * (bw + barGap)).withWidth (bw);
                const Bar& b = bars[ch];
                column (r, n, [&] (int k) { return levelColour (levelSteps[k]); },
                        [&] (int k)
                        {
                            const float t = levelSteps[k];
                            const bool holdHere = b.hold > levelBottom && b.hold >= t
                                                  && (k == 0 || b.hold < levelSteps[k - 1]);
                            return b.shown >= t || holdHere;
                        });
            }

            const float peak = juce::jmax (bars[0].hold, bars[1].hold);
            readout (readRect, peak <= levelBottom ? juce::String ("-inf") : juce::String (peak, 1),
                     peak > 0.0f ? col::ledRed : col::ledAmber);
        }
        else
        {
            const Bar& b = gi == 1 ? gr : gate;
            const float* steps = gi == 1 ? grSteps : gateSteps;
            const int n = gi == 1 ? (int) std::size (grSteps) : (int) std::size (gateSteps);
            const auto c = gi == 1 ? col::ledYellow : col::ledGreen;

            column (colRect, n, [&] (int) { return c; },
                    [&] (int k)
                    {
                        const bool holdHere = b.hold < -0.5f && b.hold <= steps[k] && (k == n - 1 || b.hold > steps[k + 1]);
                        return b.shown <= steps[k] || holdHere;
                    });

            readout (readRect, juce::String (b.hold, gi == 1 ? 1 : 0), col::ledAmber);
        }

        g.setColour (col::print);
        g.setFont (juce::FontOptions (juce::jmax (9.0f, 11.0f * s), juce::Font::bold));
        g.drawFittedText (groups[gi].name,
                          juce::Rectangle<float> (x - gap * 0.5f, area.getBottom() - labelH, w + gap, labelH).toNearestInt(),
                          juce::Justification::centred, 1, 0.6f);

        x += w + gap;
    }

    // Glass reflection over the window.
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), window.getX(), window.getY(),
                                             juce::Colours::white.withAlpha (0.0f), window.getX(), window.getCentreY(), false));
    g.fillRoundedRectangle (window.reduced (1.0f).withHeight (window.getHeight() * 0.45f), 3.0f * s);
}

// ==================================================================== editor

OwnStripEditor::OwnStripEditor (OwnStripProcessor& p)
    : AudioProcessorEditor (p), ownProcessor (p)
{
    setLookAndFeel (&lookAndFeel);

    auto& state = ownProcessor.getState();

    namespace col = ownstrip::colours;
    panel.setColour (our360::ChannelStripPanel::backgroundColourId, juce::Colours::transparentBlack);
    panel.setColour (our360::ChannelStripPanel::frameColourId, juce::Colours::transparentBlack);
    panel.setColour (our360::ChannelStripPanel::lineColourId, col::engraveDark);
    panel.setColour (our360::ChannelStripPanel::lineShadowColourId, col::engraveLight);
    panel.setColour (our360::ChannelStripPanel::titleColourId, col::print);
    addAndMakeVisible (panel);
    panel.onParameterChange = [this] (const juce::String& id, float value)
    {
        if (auto* param = ownProcessor.getState().getParameter (id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (value);
            param->endChangeGesture();
        }
    };

    panel.getDefaultValue = [this] (const juce::String& id)
    {
        auto* param = ownProcessor.getState().getParameter (id);
        return param != nullptr ? param->getDefaultValue() : 0.0f;
    };
    panel.setBellButtons (true);

    addAndMakeVisible (meters);

    for (auto* k : { &inputKnob, &outputKnob, &holdKnob })
    {
        k->slider.setComponentID (k->id);
        k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k->attachment = std::make_unique<SliderAttachment> (state, k->id, k->slider);
        k->slider.onAltClick = [this, id = juce::String (k->id)]
        {
            if (auto* param = ownProcessor.getState().getParameter (id))
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (param->getDefaultValue());
                param->endChangeGesture();
            }
        };
        k->label.setJustificationType (juce::Justification::centred);
        k->label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (k->slider);
        addAndMakeVisible (k->label);
    }

    for (auto& sw : switches)
    {
        sw.button.setComponentID (sw.id);
        sw.button.setClickingTogglesState (true);
        sw.attachment = std::make_unique<ButtonAttachment> (state, sw.id, sw.button);
        auto* button = &sw.button;
        const auto* onText = sw.onText;
        const auto* offText = sw.offText;
        sw.button.onStateChange = [button, onText, offText]
        {
            button->setButtonText (button->getToggleState() ? onText : offText);
        };
        sw.button.setButtonText (sw.button.getToggleState() ? sw.onText : sw.offText);
        addAndMakeVisible (sw.button);
    }

    const int baseW = our360::ChannelStripPanel::baseWidth() + columnBaseWidth;
    const int baseH = our360::ChannelStripPanel::baseHeight() + barBaseHeight;

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (baseW * 0.6f), juce::roundToInt (baseH * 0.6f),
                     baseW * 2, baseH * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize (baseW, baseH);

    syncPanel();
    startTimerHz (30);
}

OwnStripEditor::~OwnStripEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void OwnStripEditor::syncPanel()
{
    // Parameter values / SSL texts -> panel (only what changed).
    for (auto* param : ownProcessor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param);
        if (ranged == nullptr)
            continue;

        const auto id = ranged->paramID;
        const float value = ranged->getValue();
        const auto text = ranged->getCurrentValueAsText();

        auto it = lastSent.find (id);
        if (it != lastSent.end() && it->second.first == value && it->second.second == text)
            continue;

        lastSent[id] = { value, text };
        panel.setParameter (id, value, text);
    }

    for (auto* k : { &inputKnob, &outputKnob, &holdKnob })
    {
        if (auto* param = ownProcessor.getState().getParameter (k->id))
        {
            const auto unit = param->getLabel();
            k->label.setText (juce::String (k->title) + "\n" + param->getCurrentValueAsText()
                                  + (unit.isNotEmpty() ? " " + unit : juce::String()),
                              juce::dontSendNotification);
        }
    }
}

void OwnStripEditor::timerCallback()
{
    syncPanel();
    meters.update (ownProcessor.takeMeters(), 1.0f / 30.0f);
}

void OwnStripEditor::paint (juce::Graphics& g)
{
    namespace col = ownstrip::colours;

    if (background.isNull() || background.getWidth() != getWidth() || background.getHeight() != getHeight())
        background = makePlate (getWidth(), getHeight());

    g.drawImageAt (background, 0, 0);

    // Engraved frames of the three plates (panel, meter column, bottom bar).
    for (auto r : { panelBounds, columnBounds, barBounds })
    {
        const auto f = r.toFloat().reduced (2.0f * scale);
        g.setColour (col::engraveLight);
        g.drawRoundedRectangle (f.translated (0.0f, 1.2f), 5.0f * scale, 1.2f);
        g.setColour (col::engraveDark);
        g.drawRoundedRectangle (f, 5.0f * scale, 1.2f);
    }

    // Divider between meters and trims.
    const float y = (float) inputKnob.label.getY() - 6.0f * scale;
    const float x0 = (float) columnBounds.getX() + 10.0f * scale;
    const float x1 = (float) columnBounds.getRight() - 10.0f * scale;
    g.setColour (col::engraveLight);
    g.drawLine (x0, y + 1.2f, x1, y + 1.2f, 1.5f);
    g.setColour (col::engraveDark);
    g.drawLine (x0, y, x1, y, 1.5f);
}

juce::Image OwnStripEditor::makePlate (int width, int height) const
{
    namespace col = ownstrip::colours;

    juce::Image image (juce::Image::RGB, juce::jmax (1, width), juce::jmax (1, height), false);
    juce::Graphics g (image);

    g.setGradientFill (juce::ColourGradient (col::plateTop, 0.0f, 0.0f, col::plateBottom, 0.0f, (float) height, false));
    g.fillAll();

    // Fine brushed aluminium: a narrow noise image stretched across the width gives long,
    // thin horizontal grain; plus a little per-pixel grain. Fixed seed: never shimmers.
    juce::Random random (360);
    {
        const int nw = juce::jmax (8, width / 40);
        juce::Image streaks (juce::Image::ARGB, nw, juce::jmax (1, height), true);
        for (int yy = 0; yy < streaks.getHeight(); ++yy)
            for (int xx = 0; xx < nw; ++xx)
                streaks.setPixelAt (xx, yy, (random.nextBool() ? juce::Colours::white : juce::Colours::black)
                                                .withAlpha (random.nextFloat() * 0.05f));
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (streaks, juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height),
                     juce::RectanglePlacement::stretchToFit);

        juce::Image tile (juce::Image::ARGB, 128, 128, true);
        for (int yy = 0; yy < 128; ++yy)
            for (int xx = 0; xx < 128; ++xx)
                tile.setPixelAt (xx, yy, (random.nextBool() ? juce::Colours::white : juce::Colours::black)
                                             .withAlpha (random.nextFloat() * 0.025f));
        g.setTiledImageFill (tile, 0, 0, 1.0f);
        g.fillAll();
    }

    // Light falls from the top centre; edges a touch darker.
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.05f), (float) width * 0.5f, 0.0f,
                                             juce::Colours::transparentWhite, (float) width * 0.5f, (float) height * 0.6f, true));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, (float) width * 0.5f, (float) height * 0.45f,
                                             juce::Colours::black.withAlpha (0.18f), 0.0f, 0.0f, true));
    g.fillAll();

    // Meter column and bottom bar sit on slightly darker plates.
    g.setColour (juce::Colours::black.withAlpha (0.16f));
    g.fillRoundedRectangle (columnBounds.toFloat().reduced (2.0f * scale), 5.0f * scale);
    g.fillRoundedRectangle (barBounds.toFloat().reduced (2.0f * scale), 5.0f * scale);

    // Screws in the corners.
    const float r = juce::jmax (4.0f, 6.0f * scale);
    const float m = r + 3.0f * scale;
    for (auto p : { juce::Point<float> (m, m), juce::Point<float> ((float) width - m, m),
                    juce::Point<float> (m, (float) height - m), juce::Point<float> ((float) width - m, (float) height - m) })
    {
        const auto head = juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (p);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (head.translated (0.0f, 1.2f).expanded (0.8f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffa9adb3), head.getX(), head.getY(),
                                                 juce::Colour (0xff3d4045), head.getRight(), head.getBottom(), false));
        g.fillEllipse (head);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawEllipse (head, 0.8f);

        const float angle = random.nextFloat() * juce::MathConstants<float>::pi;
        const auto d = juce::Point<float> (std::cos (angle), std::sin (angle)) * (r * 0.75f);
        g.setColour (juce::Colour (0xff1b1c1e));
        g.drawLine ({ p - d, p + d }, juce::jmax (1.2f, r * 0.28f));
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawLine ({ p - d + juce::Point<float> (0.0f, 1.0f), p + d + juce::Point<float> (0.0f, 1.0f) }, 0.6f);
    }

    return image;
}

void OwnStripEditor::resized()
{
    background = {};
    const int baseW = our360::ChannelStripPanel::baseWidth() + columnBaseWidth;
    scale = (float) getWidth() / (float) baseW;

    auto area = getLocalBounds();
    barBounds = area.removeFromBottom (juce::roundToInt (barBaseHeight * scale));
    columnBounds = area.removeFromRight (juce::roundToInt (columnBaseWidth * scale));
    panelBounds = area;

    panel.setBounds (panelBounds);

    // ---- meter column: meters on top, INPUT / OUTPUT trims below.
    auto col = columnBounds.reduced (juce::roundToInt (8.0f * scale));
    const int labelH = juce::roundToInt (juce::jmax (24.0f, 28.0f * scale));
    const int knobH = juce::roundToInt (62.0f * scale);
    auto trims = col.removeFromBottom (2 * (labelH + knobH));
    col.removeFromBottom (juce::roundToInt (14.0f * scale));
    meters.setBounds (col);

    for (auto* k : { &inputKnob, &outputKnob })
    {
        k->label.setFont (juce::FontOptions (juce::jmax (10.0f, 11.0f * scale)));
        k->label.setBounds (trims.removeFromTop (labelH));
        k->slider.setBounds (trims.removeFromTop (knobH).reduced (juce::roundToInt (6.0f * scale), 0));
    }

    // ---- bottom bar: switches and the gate HOLD knob.
    auto bar = barBounds.reduced (juce::roundToInt (8.0f * scale), juce::roundToInt (6.0f * scale));
    const int side = bar.getHeight();
    const int buttonW = juce::roundToInt (58.0f * scale);
    const int spacing = juce::roundToInt (6.0f * scale);

    for (size_t i = 0; i < switches.size(); ++i)
    {
        if (i == 4)
        {
            // Gate HOLD sits after the gate switches: knob + text.
            holdKnob.slider.setBounds (bar.removeFromLeft (side));
            holdKnob.label.setFont (juce::FontOptions (juce::jmax (9.0f, 10.5f * scale)));
            holdKnob.label.setBounds (bar.removeFromLeft (juce::roundToInt (44.0f * scale)));
            bar.removeFromLeft (spacing);
        }

        const int w = juce::String (switches[i].id) == "eq.style" ? juce::roundToInt (34.0f * scale) : buttonW;
        switches[i].button.setBounds (bar.removeFromLeft (w).withSizeKeepingCentre (w, juce::roundToInt (28.0f * scale)));
        bar.removeFromLeft (spacing);
    }
}
