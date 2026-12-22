#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    namespace col = ownstrip::colours;

    constexpr float levelBottom = -60.0f;

    // VU scale of the meter image: printed mark (dB) -> needle angle (degrees from vertical),
    // measured on vu_unlit.png. The needle shows gain reduction: 0 at the "0" mark,
    // 1 dB of reduction at "-1" ... 20 dB at "-20".
    constexpr float vuMarks[][2] = {
        { -20.0f, -62.0f }, { -10.0f, -48.5f }, { -7.0f, -36.5f }, { -5.0f, -23.5f },
        { -3.0f, -9.2f }, { -2.0f, 3.8f }, { -1.0f, 17.8f }, { 0.0f, 31.0f },
        { 1.0f, 42.0f }, { 2.0f, 53.5f }, { 3.0f, 64.0f } };

    float vuAngle (float db)
    {
        constexpr int n = (int) (sizeof (vuMarks) / sizeof (vuMarks[0]));
        if (db <= vuMarks[0][0])
            return vuMarks[0][1] - 4.0f * juce::jmin (1.0f, (vuMarks[0][0] - db) / 10.0f);   // pin a little past -20
        for (int i = 1; i < n; ++i)
            if (db <= vuMarks[i][0])
            {
                const float f = (db - vuMarks[i - 1][0]) / (vuMarks[i][0] - vuMarks[i - 1][0]);
                return vuMarks[i - 1][1] + f * (vuMarks[i][1] - vuMarks[i - 1][1]);
            }
        return vuMarks[n - 1][1];
    }

    float toDb (float gain) { return juce::Decibels::gainToDecibels (gain, -100.0f); }
}

// ==================================================================== LED meter (IN / OUT)

void OwnBusLedMeter::update (float peakL, float peakR, float frameSeconds)
{
    const float peaks[2] = { toDb (peakL), toDb (peakR) };

    for (int ch = 0; ch < 2; ++ch)
    {
        auto& b = bars[ch];
        const float db = peaks[ch];
        b.shown = db > b.shown ? db : juce::jmax (db, b.shown - 26.0f * frameSeconds);
        b.holdAge += frameSeconds;
        if (db >= b.hold || b.holdAge > 1.5f) { b.hold = db; b.holdAge = 0.0f; }
    }
    repaint();
}

void OwnBusLedMeter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    const float s = juce::jmax (0.6f, area.getWidth() / 48.0f);

    const auto labelArea = area.removeFromBottom (16.0f * s);
    const auto readArea = area.removeFromTop (16.0f * s);
    area.removeFromTop (3.0f * s);

    // Window.
    g.setColour (col::engraveLight);
    g.drawRoundedRectangle (area.translated (0.0f, 1.0f), 3.0f * s, 1.0f);
    g.setColour (col::window);
    g.fillRoundedRectangle (area, 3.0f * s);

    static const float steps[] = { 6, 3, 0, -2, -4, -6, -8, -10, -12, -15, -18, -21, -24, -30, -36, -42, -48, -54, -60 };
    const int n = (int) std::size (steps);

    auto* lnf = dynamic_cast<ownstrip::LookAndFeel*> (&getLookAndFeel());
    const auto inner = area.reduced (4.0f * s, 5.0f * s);
    const float gap = 2.0f * s;
    const float bw = (inner.getWidth() - gap) * 0.5f;
    const float pitch = inner.getHeight() / (float) n;

    for (int ch = 0; ch < 2; ++ch)
    {
        const auto& b = bars[ch];
        for (int k = 0; k < n; ++k)
        {
            const auto seg = juce::Rectangle<float> (inner.getX() + (float) ch * (bw + gap), inner.getY() + (float) k * pitch, bw, pitch);
            const float t = steps[k];
            const bool holdHere = b.hold > levelBottom && b.hold >= t && (k == 0 || b.hold < steps[k - 1]);
            const bool lit = b.shown >= t || holdHere;
            const int colour = t > 0.0f ? 0 : t > -6.0f ? 1 : 2;

            if (lnf == nullptr || ! lnf->drawLed (g, seg, colour, lit))
            {
                const auto c = colour == 0 ? col::ledRed : colour == 1 ? col::ledYellow : col::ledGreen;
                g.setColour (lit ? c : c.withMultipliedBrightness (0.16f));
                g.fillRect (seg.reduced (0.0f, pitch * 0.15f));
            }
        }
    }

    const float peak = juce::jmax (bars[0].hold, bars[1].hold);
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (readArea.reduced (1.0f), 2.0f * s);
    g.setColour (peak > 0.0f ? col::ledRed : col::ledAmber);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), juce::jmax (8.5f, 10.5f * s), juce::Font::bold));
    g.drawFittedText (peak <= levelBottom ? juce::String ("-inf") : juce::String (peak, 1), readArea.toNearestInt(),
                      juce::Justification::centred, 1, 0.5f);

    g.setColour (col::print);
    g.setFont (juce::FontOptions (juce::jmax (9.0f, 11.0f * s), juce::Font::bold));
    g.drawFittedText (title, labelArea.toNearestInt(), juce::Justification::centred, 1, 0.6f);
}

// ==================================================================== VU meter (gain reduction)

void OwnBusVuMeter::update (float grDb, bool isOn, float frameSeconds)
{
    if (unlit.isNull())   // images are loaded once, lazily
    {
        lit = juce::ImageCache::getFromMemory (BinaryData::vu_lit_png, BinaryData::vu_lit_pngSize);
        unlit = juce::ImageCache::getFromMemory (BinaryData::vu_unlit_png, BinaryData::vu_unlit_pngSize);
    }

    // Always lit: an unlit scale looked like a meter that is switched off.
    isLit = true;
    juce::ignoreUnused (isOn);

    // VU-like ballistics: critically damped needle, ~300 ms to settle.
    const float target = juce::jlimit (-24.0f, 0.0f, grDb);
    const float omega = 2.0f * juce::MathConstants<float>::pi * 2.1f;
    const int steps = 8;
    const float dt = frameSeconds / (float) steps;
    for (int i = 0; i < steps; ++i)
    {
        const float acc = omega * omega * (target - needle) - 2.0f * omega * velocity;
        velocity += acc * dt;
        needle += velocity * dt;
    }

    peakAge += frameSeconds;
    if (grDb <= peakGr || peakAge > 1.5f) { peakGr = grDb; peakAge = 0.0f; }

    repaint();
}

void OwnBusVuMeter::paint (juce::Graphics& g)
{
    const auto& image = isLit ? lit : unlit;
    const auto area = getLocalBounds().toFloat();

    if (! image.isValid())
        return;

    // Fit the image, keep its aspect.
    const float iw = (float) image.getWidth(), ih = (float) image.getHeight();
    const float sc = juce::jmin (area.getWidth() / iw, (area.getHeight() - 18.0f) / ih);
    const auto box = juce::Rectangle<float> (iw * sc, ih * sc).withCentre ({ area.getCentreX(), area.getY() + ih * sc * 0.5f });

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (box.translated (0.0f, 4.0f * sc).reduced (6.0f * sc), 10.0f * sc);
    g.setOpacity (1.0f);   // drawImage uses the current colour's alpha: the shadow's 0.45 dimmed the meter
    g.drawImage (image, box);

    // Needle: pivot in the meter's hole, in front of the scale.
    const float pivotX = box.getX() + box.getWidth() * (isLit ? 0.4970f : 0.4946f);
    const float pivotY = box.getY() + box.getHeight() * (isLit ? 0.8179f : 0.8167f);
    const float length = box.getHeight() * 0.57f;
    const float angle = juce::degreesToRadians (vuAngle (needle));

    juce::Path p;
    const float w = juce::jmax (1.2f, length * 0.012f);
    p.startNewSubPath (-w, 0.0f);
    p.lineTo (-w * 0.35f, -length);
    p.lineTo (w * 0.35f, -length);
    p.lineTo (w, 0.0f);
    p.closeSubPath();

    const auto turn = juce::AffineTransform::rotation (angle).translated (pivotX, pivotY);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillPath (p, turn.translated (2.0f * sc, 3.0f * sc));
    g.setColour (juce::Colour (0xff1b1b1b));
    g.fillPath (p, turn);

    // Cap over the pivot.
    const float capR = box.getHeight() * 0.035f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a6d72), pivotX - capR, pivotY - capR,
                                             juce::Colour (0xff141416), pivotX + capR, pivotY + capR, false));
    g.fillEllipse (pivotX - capR, pivotY - capR, capR * 2.0f, capR * 2.0f);

    // Readout under the meter.
    const auto read = juce::Rectangle<float> (area.getCentreX() - 60.0f, box.getBottom() + 2.0f, 120.0f, 16.0f);
    g.setColour (col::printDim);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("GR " + juce::String (peakGr, 1) + " dB", read, juce::Justification::centred);
}

// ==================================================================== editor

OwnBusEditor::OwnBusEditor (OwnBusProcessor& p)
    : AudioProcessorEditor (p), ownProcessor (p)
{
    setLookAndFeel (&lookAndFeel);
    auto& state = ownProcessor.getState();

    addAndMakeVisible (vu);
    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);

    for (auto& k : knobs)
    {
        k.slider.setComponentID (k.id);
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.attachment = std::make_unique<SliderAttachment> (state, k.id, k.slider);
        k.slider.onAltClick = [this, id = juce::String (k.id)]
        {
            if (auto* param = ownProcessor.getState().getParameter (id))
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (param->getDefaultValue());
                param->endChangeGesture();
            }
        };
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (k.slider);
        addAndMakeVisible (k.label);
    }

    // A click on the TUBE knob switches the tube.
    knobs.back().slider.onPush = [this]
    {
        if (auto* param = ownProcessor.getState().getParameter ("sat.in"))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->getValue() >= 0.5f ? 0.0f : 1.0f);
            param->endChangeGesture();
        }
    };

    for (auto& sw : switches)
    {
        sw.button.setComponentID (sw.id);
        sw.button.setButtonText (sw.text);
        sw.button.setClickingTogglesState (true);
        sw.attachment = std::make_unique<ButtonAttachment> (state, sw.id, sw.button);
        addAndMakeVisible (sw.button);
    }

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (baseWidth * 0.6f), juce::roundToInt (baseHeight * 0.6f), baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);

    syncLabels();
    startTimerHz (30);
}

OwnBusEditor::~OwnBusEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void OwnBusEditor::syncLabels()
{
    for (auto& k : knobs)
    {
        if (auto* param = ownProcessor.getState().getParameter (k.id))
        {
            const auto unit = param->getLabel();
            auto text = param->getCurrentValueAsText();
            if (juce::String (k.id) == "bus.sc_hpf" && text == "Out")
                text = "OUT";
            const bool noUnit = unit.isEmpty() || text == "OUT" || text == "Auto";
            k.label.setText (juce::String (k.title) + "\n" + text
                                 + (noUnit ? juce::String() : (unit.startsWith (":") ? unit : " " + unit)),
                             juce::dontSendNotification);
        }
    }

    // TUBE knob: Off in the label and an orange ring when on.
    if (auto* on = ownProcessor.getState().getParameter ("sat.in"))
    {
        const bool tubeOn = on->getValue() >= 0.5f;
        auto& tube = knobs.back();
        if (! tubeOn)
            tube.label.setText ("TUBE\nOff", juce::dontSendNotification);

        if (tubeOn != tubeShownOn)
        {
            tubeShownOn = tubeOn;
            if (tubeOn)
                tube.slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xffff7a1a));
            else
                tube.slider.removeColour (juce::Slider::rotarySliderOutlineColourId);
            tube.slider.repaint();
        }
    }
}

void OwnBusEditor::timerCallback()
{
    syncLabels();
    const auto m = ownProcessor.takeMeters();
    const float frame = 1.0f / 30.0f;
    const bool compOn = ownProcessor.getState().getParameter ("bus.in")->getValue() >= 0.5f
                        && ownProcessor.getState().getParameter ("bus.bypass")->getValue() < 0.5f;
    vu.update (m.grDb, compOn, frame);
    inMeter.update (m.inPeak[0], m.inPeak[1], frame);
    outMeter.update (m.outPeak[0], m.outPeak[1], frame);
}

void OwnBusEditor::paint (juce::Graphics& g)
{
    if (background.isNull() || background.getWidth() != getWidth() || background.getHeight() != getHeight())
        background = makePlate (getWidth(), getHeight());

    g.drawImageAt (background, 0, 0);

    for (auto r : { meterPlate, knobPlate, barPlate })
    {
        const auto f = r.toFloat().reduced (2.0f * scale);
        g.setColour (col::engraveLight);
        g.drawRoundedRectangle (f.translated (0.0f, 1.2f), 5.0f * scale, 1.2f);
        g.setColour (col::engraveDark);
        g.drawRoundedRectangle (f, 5.0f * scale, 1.2f);
    }

    // Engraved line between the two knob rows, and the title.
    const float y = (float) knobPlate.getCentreY();
    g.setColour (col::engraveLight);
    g.drawLine ((float) knobPlate.getX() + 14.0f * scale, y + 1.2f, (float) knobPlate.getRight() - 14.0f * scale, y + 1.2f, 1.5f);
    g.setColour (col::engraveDark);
    g.drawLine ((float) knobPlate.getX() + 14.0f * scale, y, (float) knobPlate.getRight() - 14.0f * scale, y, 1.5f);

    g.setColour (col::print);
    g.setFont (juce::FontOptions (juce::jmax (10.0f, 13.0f * scale), juce::Font::bold));
    g.drawText ("RSR BUS COMPRESSOR", barPlate.reduced (juce::roundToInt (14.0f * scale), 0), juce::Justification::centredRight);
}

juce::Image OwnBusEditor::makePlate (int width, int height) const
{
    juce::Image image (juce::Image::RGB, juce::jmax (1, width), juce::jmax (1, height), false);
    juce::Graphics g (image);

    g.setGradientFill (juce::ColourGradient (col::plateTop, 0.0f, 0.0f, col::plateBottom, 0.0f, (float) height, false));
    g.fillAll();

    juce::Random random (360);
    {
        const int nw = juce::jmax (8, width / 40);
        juce::Image streaks (juce::Image::ARGB, nw, juce::jmax (1, height), true);
        for (int yy = 0; yy < streaks.getHeight(); ++yy)
            for (int xx = 0; xx < nw; ++xx)
                streaks.setPixelAt (xx, yy, (random.nextBool() ? juce::Colours::white : juce::Colours::black)
                                                .withAlpha (random.nextFloat() * 0.05f));
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (streaks, juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height), juce::RectanglePlacement::stretchToFit);

        juce::Image tile (juce::Image::ARGB, 128, 128, true);
        for (int yy = 0; yy < 128; ++yy)
            for (int xx = 0; xx < 128; ++xx)
                tile.setPixelAt (xx, yy, (random.nextBool() ? juce::Colours::white : juce::Colours::black)
                                             .withAlpha (random.nextFloat() * 0.025f));
        g.setTiledImageFill (tile, 0, 0, 1.0f);
        g.fillAll();
    }

    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.05f), (float) width * 0.5f, 0.0f,
                                             juce::Colours::transparentWhite, (float) width * 0.5f, (float) height * 0.6f, true));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, (float) width * 0.5f, (float) height * 0.45f,
                                             juce::Colours::black.withAlpha (0.18f), 0.0f, 0.0f, true));
    g.fillAll();

    g.setColour (juce::Colours::black.withAlpha (0.16f));
    g.fillRoundedRectangle (meterPlate.toFloat().reduced (2.0f * scale), 5.0f * scale);
    g.fillRoundedRectangle (barPlate.toFloat().reduced (2.0f * scale), 5.0f * scale);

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
    }

    return image;
}

void OwnBusEditor::resized()
{
    background = {};
    scale = (float) getWidth() / (float) baseWidth;
    auto px = [this] (float v) { return juce::roundToInt (v * scale); };

    auto area = getLocalBounds();
    meterPlate = area.removeFromTop (px (230.0f));
    barPlate = area.removeFromBottom (px (58.0f));
    knobPlate = area;

    // Meters: IN | VU | OUT
    auto m = meterPlate.reduced (px (16.0f), px (12.0f));
    inMeter.setBounds (m.removeFromLeft (px (48.0f)));
    outMeter.setBounds (m.removeFromRight (px (48.0f)));
    vu.setBounds (m.reduced (px (14.0f), 0));

    // Knobs: two rows of four.
    auto k = knobPlate.reduced (px (14.0f), px (8.0f));
    const int rowH = k.getHeight() / 2;
    for (int row = 0; row < 2; ++row)
    {
        auto r = k.removeFromTop (rowH);
        const int colW = r.getWidth() / 4;
        for (int c = 0; c < 4; ++c)
        {
            auto cell = r.removeFromLeft (colW);
            auto& knob = knobs[(size_t) (row * 4 + c)];
            knob.label.setFont (juce::FontOptions (juce::jmax (10.0f, 12.0f * scale), juce::Font::bold));
            knob.label.setBounds (cell.removeFromTop (px (34.0f)));
            const int side = juce::jmin (cell.getWidth(), cell.getHeight());
            knob.slider.setBounds (cell.withSizeKeepingCentre (side, side));
        }
    }

    // Switches.
    auto b = barPlate.reduced (px (16.0f), px (12.0f));
    for (auto& sw : switches)
    {
        sw.button.setBounds (b.removeFromLeft (px (86.0f)).withSizeKeepingCentre (px (80.0f), px (30.0f)));
        b.removeFromLeft (px (10.0f));
    }
}
