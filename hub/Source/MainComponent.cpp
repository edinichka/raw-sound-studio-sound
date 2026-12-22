#include "MainComponent.h"
#include "Our360Protocol.h"
#include <cmath>
#include <climits>
#include <map>

namespace
{
    namespace col = ownstrip::colours;

    constexpr int margin = 10;         // between the wood, the panels and each other
    constexpr int cheekWidth = 44;     // wooden end cheeks
    constexpr int busWidth = 300;      // bus panel at busBaseHeight
    constexpr int busBaseHeight = 870;
    constexpr int statusHeight = 40;
    constexpr int transportHeight = 84;

    constexpr int waitTicks = 8;             // ~250 ms for Studio One to answer a bank change
    constexpr int autoScanDelayTicks = 45;   // ORDER scan 1.5 s after the Mackie ports open

    const juce::Colour lcdAmber { 0xffffb03a };
    const juce::Colour lcdGreen { 0xff7dff8a };

    // A plug-in's track name is the Mackie LCD name (7 characters) it was given,
    // so names are compared as they are (spaces at the ends and case aside).
    bool sameTrackName(const juce::String& a, const juce::String& b)
    {
        const auto x = a.trim(), y = b.trim();
        return x.isNotEmpty() && x.equalsIgnoreCase(y);
    }

    void setUpSwitch(juce::ToggleButton& button, const juce::String& id)
    {
        button.setComponentID(id);
        button.setClickingTogglesState(false);
    }
}

// ============================================================
// CHANNEL STRIP
// ============================================================

namespace
{
    // Strip sections at scale 1 (the panel's own height is in between).
    // VU meter as wide as the strip (image 537 x 308) + caption.
    constexpr float vuImageAspect = 308.0f / 537.0f;
    constexpr int baseVuCaption = 16;
    int baseVuSectionHeight()
    {
        return juce::roundToInt((float)(our360::ChannelStripPanel::baseWidth(true) - 8) * vuImageAspect) + baseVuCaption + 4;
    }
    constexpr int baseGrSection = 40;       // COMP / GATE reduction LEDs
    constexpr int baseButtons = 40;         // LINK, ST
    constexpr int baseNameSection = 46;     // LCD: number + name
    constexpr int basePadding = 6;
    constexpr int baseFaderSection = 310;   // silver fader | pan section
    constexpr int baseFaderTiles = 58;      // folded: two value tiles
    constexpr float stripNarrowing = 1.0f;

    constexpr int baseFoldedBar = 34;       // "COMP / GATE / FILTER" when folded

    int baseDynamicsHeight()   // COMP / GATE / FILTER: the panel down to its middle line
    {
        return juce::roundToInt(our360::ChannelStripPanel::baseHalvesDividerY());
    }

    int baseEqHeight()
    {
        return our360::ChannelStripPanel::baseHeight(true) - baseDynamicsHeight();
    }

    int baseFixedParts()   // everything but the panel and the fader section
    {
        return baseVuSectionHeight() + baseGrSection + baseButtons + baseNameSection + 2 * basePadding;
    }

    // One half of the panel at a time (the taller of the two, with the switch bar).
    int baseOneHalf()
    {
        return juce::jmax(baseDynamicsHeight(), baseFoldedBar + baseEqHeight());
    }

    // The strips' size is set by this layout (one half + full fader), never larger than
    // this scale; it does not change when something is folded or switched.
    constexpr float maximumScale = 0.85f;

    const float grSteps[] = { -1, -2, -3, -4, -6, -8, -10, -12, -14, -16, -18, -20 };
    const float gateSteps[] = { -2, -4, -6, -8, -10, -14, -18, -24, -30, -36, -42, -48 };
}

int MainComponent::ChannelStrip::widthForScale(float layoutScale)
{
    return juce::roundToInt((float)our360::ChannelStripPanel::baseWidth(true) * stripNarrowing * layoutScale);
}


void MainComponent::ChannelStrip::setSections(bool showDynamics, bool showEq, bool canSwitch, bool showFader,
                                              float layoutScale)
{
    if (dynamicsShown != showDynamics || eqShown != showEq || switchable != canSwitch || faderShown != showFader
        || std::abs(scale - layoutScale) > 1.0e-4f)
    {
        dynamicsShown = showDynamics;
        eqShown = showEq;
        switchable = canSwitch;
        faderShown = showFader;
        scale = layoutScale;
        panel.setClickableTitle("COMP", switchable);
        fader.setCompact(!faderShown);
        resized();
        repaint();
    }
}

MainComponent::ChannelStrip::ChannelStrip(Hub& hub, const LinkState& link)
    : linkId(link.id)
{
    const auto id = link.id;

    panel.setStacked(true);
    panel.setColour(our360::ChannelStripPanel::backgroundColourId, juce::Colours::transparentBlack);
    panel.setColour(our360::ChannelStripPanel::frameColourId, juce::Colours::transparentBlack);
    panel.setColour(our360::ChannelStripPanel::lineColourId, col::engraveDark);
    panel.setColour(our360::ChannelStripPanel::lineShadowColourId, col::engraveLight);
    panel.setColour(our360::ChannelStripPanel::titleColourId, col::print);
    panel.onParameterChange = [this, &hub, id](const juce::String& logicalId, float value)
    {
        hub.setParameter(id, logicalId, value);

        if (onControlTouched != nullptr)
            onControlTouched(logicalId);
    };
    panelClip.setInterceptsMouseClicks(false, true);
    panelClip.addAndMakeVisible(panel);
    panel.setClickableTitle("COMP", false);
    panel.onTitleClicked = [this](const juce::String& title)
    {
        if (title == "COMP" && onDynamicsClicked != nullptr)
            onDynamicsClicked();
    };
    addAndMakeVisible(panelClip);

    addAndMakeVisible(fader);
    addAndMakeVisible(vu);

    setUpSwitch(linkButton, "hub.link");
    linkButton.setTooltip("Name this strip by hand: select the track in Studio One, then press LINK. "
                          "Usually not needed: while audio plays, the hub finds the track by itself.");
    linkButton.onClick = [this]()
    {
        if (onLinkClicked != nullptr)
            onLinkClicked();
    };
    addAndMakeVisible(linkButton);

    setUpSwitch(busButton, "hub.bus");
    busButton.setTooltip("Show this channel with a bus compressor: the bus comes right after its channels.");
    busButton.onClick = [this]()
    {
        if (onBusClicked != nullptr)
            onBusClicked();
    };
    addAndMakeVisible(busButton);

    updateFrom(link, 0);
}

void MainComponent::ChannelStrip::setLinkInProgress(bool inProgress)
{
    linkButton.setToggleState(inProgress, juce::dontSendNotification);
    linkButton.setButtonText(inProgress ? "SEARCH" : "LINK");
}

void MainComponent::ChannelStrip::updateFrom(const LinkState& link, int trackNumber)
{
    name = link.name;
    plugin = link.plugin;
    number = trackNumber;
    daw = link.daw;
    fader.setValues(daw.valid ? daw.volume : -1.0, daw.valid ? daw.pan : -1.0, daw.mute);

    for (const auto& [logicalId, value] : link.params)
        panel.setParameter(logicalId, value.value, value.text);

    repaint();
}

void MainComponent::ChannelStrip::updateParameters(const LinkState& link, const juce::StringArray& ids)
{
    for (const auto& logicalId : ids)
    {
        const auto it = link.params.find(logicalId);

        if (it != link.params.end())
            panel.setParameter(logicalId, it->second.value, it->second.text);
    }
}

void MainComponent::ChannelStrip::updateLevels(const LinkState& link)
{
    daw.volume = link.daw.volume;
    daw.pan = link.daw.pan;
    daw.mute = link.daw.mute;
    fader.setValues(daw.valid ? daw.volume : -1.0, daw.valid ? daw.pan : -1.0, daw.mute);
    rms[0] = link.rms[0];
    rms[1] = link.rms[1];
    peak = juce::jmax(link.peak[0], link.peak[1]);
    hasGr = link.hasGr;
    gr[0] = link.gr[0];
    gr[1] = link.gr[1];
}

void MainComponent::ChannelStrip::tickMeters()
{
    // Post-fader: the plug-in's level times Studio One's fader (PreSonus extensions);
    // without those, Studio One's Mackie meter when the track is in the Mackie view;
    // otherwise the plug-in's own level (before the fader), marked PRE.
    // The needle shows peak dBFS (as Studio One's meters): 0 dBFS = the "0" mark.
    const float levelDb = juce::Decibels::gainToDecibels(peak, -100.0f);

    if (daw.valid && daw.volume >= 0.0)
    {
        const float fader = daw.mute ? -100.0f : juce::Decibels::gainToDecibels((float)daw.volume, -100.0f);
        vu.setLevel(levelDb + fader, false, true);
        vu.setCaption(daw.mute ? "POST FADER - MUTE" : "POST FADER");
    }
    else if (mackieChannel >= 0)
    {
        vu.setLevel(mackieMeterDb, false, true);
        vu.setCaption("POST FADER");
    }
    else
    {
        vu.setLevel(levelDb, false, true);
        vu.setCaption("PRE (PLUG-IN)");
    }

    if (hasGr)
        repaint(grArea);
}

void MainComponent::ChannelStrip::setMackieChannel(int channel, float meterDb)
{
    const float newMeter = channel >= 0 ? meterDb : -60.0f;

    if (channel == mackieChannel && std::abs(newMeter - mackieMeterDb) < 0.05f)
        return;

    const bool viewChanged = channel != mackieChannel;
    mackieChannel = channel;
    mackieMeterDb = newMeter;

    if (viewChanged)
        repaint(nameArea);
}

void MainComponent::ChannelStrip::setSelected(bool shouldBeSelected)
{
    if (selected == shouldBeSelected)
        return;

    selected = shouldBeSelected;
    repaint();
}

void MainComponent::ChannelStrip::resized()
{
    // The scale is set by the hub for all strips (it does not change when sections fold).
    auto area = getLocalBounds();
    const auto px = [this](int v) { return juce::roundToInt((float)v * scale); };

    area.reduce(0, px(basePadding));
    vu.setBounds(area.removeFromTop(px(baseVuSectionHeight())).reduced(px(4), px(2)));
    grArea = area.removeFromTop(px(baseGrSection)).reduced(px(8), px(3));
    nameArea = area.removeFromBottom(px(baseNameSection)).reduced(px(7), px(4));

    auto buttons = area.removeFromBottom(px(baseButtons)).reduced(px(8), px(1));
    linkButton.setBounds(buttons.removeFromLeft(buttons.getWidth() / 2).withTrimmedRight(px(3)));
    busButton.setBounds(buttons.withTrimmedLeft(px(3)));

    // EQ shown alone: a bar to switch back to COMP / GATE / FILTER.
    foldedBarArea = dynamicsShown ? juce::Rectangle<int>() : area.removeFromTop(px(baseFoldedBar)).reduced(px(8), px(4));

    // Fader section at the bottom (full, or the folded tiles), the panel from the top.
    fader.setBounds(area.removeFromBottom(px(faderShown ? baseFaderSection : baseFaderTiles)).reduced(px(4), px(2)));
    const int panelHeight = (dynamicsShown ? px(baseDynamicsHeight()) : 0) + (eqShown ? px(baseEqHeight()) : 0);
    auto panelArea = area.removeFromTop(juce::jmin(panelHeight, area.getHeight()));

    // The panel keeps its full size; the clip shows what is not folded.
    area = panelArea;
    panelClip.setBounds(area);
    panel.setBounds(0, dynamicsShown ? 0 : -px(baseDynamicsHeight()), area.getWidth(),
                    px(our360::ChannelStripPanel::baseHeight(true)));
    panelClip.setVisible(dynamicsShown || eqShown);
}

void MainComponent::ChannelStrip::mouseDown(const juce::MouseEvent& e)
{
    if (foldedBarArea.contains(e.getPosition()))
    {
        if (onDynamicsClicked != nullptr)
            onDynamicsClicked();

        return;
    }

    if (nameArea.contains(e.getPosition()) && onFocusClicked != nullptr)
        onFocusClicked();
}

void MainComponent::ChannelStrip::setBusName(const juce::String& busName)
{
    busButton.setToggleState(busName.isNotEmpty(), juce::dontSendNotification);
    busButton.setButtonText(busName.isNotEmpty() ? busName.substring(0, 8).toUpperCase() : juce::String("BUS"));
    busButton.setTooltip(busName.isNotEmpty() ? "Shown with bus \"" + busName + "\" - click to change"
                                              : "Show this channel with a bus compressor: the bus comes right after its channels.");
}

int MainComponent::ChannelStrip::getDividerY() const
{
    return dynamicsShown ? panelClip.getY() + juce::roundToInt(panel.getHalvesDividerY())
                         : panelClip.getBottom();   // EQ alone: under it, clear of the switch bar
}

void MainComponent::ChannelStrip::paint(juce::Graphics& g)
{
    hubwidgets::drawInset(g, getLocalBounds().toFloat().reduced(1.0f), scale);
    hubwidgets::drawJoint(g, getLocalBounds());

    // Folded COMP / GATE / FILTER: a tab to unfold them.
    if (!foldedBarArea.isEmpty())
    {
        const auto tab = foldedBarArea.toFloat();
        g.setColour(juce::Colours::white.withAlpha(0.09f));
        g.fillRoundedRectangle(tab, 4.0f * scale);
        g.setColour(col::ledAmber.withAlpha(0.75f));
        g.drawRoundedRectangle(tab, 4.0f * scale, 1.2f);

        const float a = tab.getHeight() * 0.2f;
        juce::Path arrow;   // pointing right: folded
        arrow.addTriangle(tab.getRight() - 2.6f * a, tab.getCentreY() - a,
                          tab.getRight() - 2.6f * a, tab.getCentreY() + a,
                          tab.getRight() - 1.2f * a, tab.getCentreY());
        g.setColour(col::ledAmber);
        g.fillPath(arrow);

        g.setColour(col::print);
        g.setFont(juce::FontOptions(juce::jmax(9.0f, 12.0f * scale), juce::Font::bold));
        g.drawFittedText("COMP / GATE / FILTER", foldedBarArea.reduced(juce::roundToInt(8.0f * scale), 0)
                                                     .withTrimmedRight(juce::roundToInt(3.0f * a)),
                         juce::Justification::centredLeft, 1, 0.6f);
    }

    // Studio One's track colour: a thin stripe along the top of the strip.
    if (daw.valid && daw.hasColour)
    {
        g.setColour(daw.colour);
        g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(4.0f * scale, 2.5f).withHeight(3.0f * scale), 1.5f);
    }

    // ---- COMP / GATE reduction (RSR Strip) ----
    if (hasGr)
    {
        auto area = grArea.toFloat();
        const float rowHeight = (area.getHeight() - 2.0f) * 0.5f;
        const float labelWidth = 40.0f * scale;
        g.setFont(juce::FontOptions(juce::jmax(9.0f, 11.0f * scale), juce::Font::bold));

        auto row = area.removeFromTop(rowHeight);
        g.setColour(col::printDim);
        g.drawText("COMP", row.removeFromLeft(labelWidth), juce::Justification::centredLeft);
        hubwidgets::drawLedRow(g, row, grSteps, 12, gr[0], true, 1);

        area.removeFromTop(2.0f);
        row = area.removeFromTop(rowHeight);
        g.setColour(col::printDim);
        g.drawText("GATE", row.removeFromLeft(labelWidth), juce::Justification::centredLeft);
        hubwidgets::drawLedRow(g, row, gateSteps, 12, gr[1], true, 2);
    }
    else
    {
        g.setColour(col::printDim.withAlpha(0.6f));
        g.setFont(juce::FontOptions(juce::jmax(8.0f, 10.0f * scale), juce::Font::bold));
        g.drawFittedText(plugin.isNotEmpty() ? plugin.toUpperCase() : juce::String("NO PLUG-IN"),
                         grArea, juce::Justification::centred, 1, 0.6f);
    }

    // ---- LCD: number and name ----
    auto lcd = nameArea.toFloat();
    const auto numberText = number > 0 ? juce::String(number) : juce::String("--");
    const auto shownName = daw.valid && daw.name.isNotEmpty() ? daw.name : name;
    const auto nameText = shownName.isNotEmpty() ? shownName : juce::String("?");

    auto numberBox = lcd.removeFromLeft(lcd.getHeight() * 1.15f);
    hubwidgets::drawLcd(g, numberBox, numberText, lcdGreen, juce::Justification::centred);
    lcd.removeFromLeft(3.0f * scale);
    hubwidgets::drawLcd(g, lcd, nameText, shownName.isNotEmpty() ? lcdAmber : lcdAmber.withAlpha(0.45f),
                        juce::Justification::centred);

    // Small dot: green = post-fader level is live (from Studio One), dark = not.
    const float r = juce::jmax(2.0f, 3.0f * scale);
    const auto dot = juce::Rectangle<float>(r * 2.0f, r * 2.0f)
                         .withCentre({ lcd.getRight() - r * 2.2f, lcd.getY() + r * 2.2f });
    g.setColour(mackieChannel >= 0 || (daw.valid && daw.volume >= 0.0) ? col::ledGreen : juce::Colour(0xff2a2c2a));
    g.fillEllipse(dot);
}


void MainComponent::ChannelStrip::paintOverChildren(juce::Graphics& g)
{
    // Selected in Studio One: amber frame around the whole strip.
    if (selected)
    {
        const auto area = getLocalBounds().toFloat().reduced(1.5f);
        g.setColour(col::ledAmber.withAlpha(0.25f));
        g.drawRoundedRectangle(area, 6.0f * scale, 5.0f);
        g.setColour(col::ledAmber);
        g.drawRoundedRectangle(area, 6.0f * scale, 1.8f);
    }
}

// ============================================================
// BUS PANEL
// ============================================================

MainComponent::BusPanel::BusPanel(Hub& h)
    : hub(h)
{
    addAndMakeVisible(grMeter);
    addAndMakeVisible(outMeter);
    addChildComponent(fader);
    grMeter.setCaption("GAIN REDUCTION");
    outMeter.setCaption("OUT POST FADER");

    for (auto& k : knobs)
    {
        k.slider.setComponentID(k.id);
        k.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        // Stepped like in RSR Bus (ratio 2 / 4 / 10, attack 6, release 5 positions).
        const juce::String id(k.id);
        k.slider.setRange(0.0, 1.0, id == "bus.ratio" ? 0.5 : id == "bus.attack" ? 0.2 : id == "bus.release" ? 0.25 : 0.0);
        k.slider.onValueChange = [this, &k]()
        {
            if (!updating && linkId.isNotEmpty())
                hub.setParameter(linkId, k.id, (float)k.slider.getValue());
        };

        k.title_.setText(k.title, juce::dontSendNotification);
        k.title_.setJustificationType(juce::Justification::centred);
        k.title_.setInterceptsMouseClicks(false, false);
        k.value.setJustificationType(juce::Justification::centred);
        k.value.setInterceptsMouseClicks(false, false);
        k.value.setColour(juce::Label::textColourId, col::printDim);

        addAndMakeVisible(k.slider);
        addAndMakeVisible(k.title_);
        addAndMakeVisible(k.value);
    }

    for (auto* button : { &compIn, &tube })
    {
        setUpSwitch(*button, button == &compIn ? "bus.in" : "sat.in");
        button->onClick = [this, button]()
        {
            if (linkId.isNotEmpty())
                hub.setParameter(linkId, button->getComponentID(), button->getToggleState() ? 0.0f : 1.0f);
        };
        addAndMakeVisible(*button);
    }

    setLink(nullptr);
}

void MainComponent::BusPanel::setFaderShown(bool shouldShow)
{
    if (faderShown != shouldShow)
    {
        faderShown = shouldShow;
        resized();
    }
}

juce::String MainComponent::BusPanel::displayName() const
{
    return daw.valid && daw.name.isNotEmpty() ? daw.name : name;
}

int MainComponent::BusPanel::widthForHeight(int height)
{
    return juce::roundToInt((float)busWidth * (float)height / (float)busBaseHeight);
}

void MainComponent::BusPanel::setValue(const juce::String& id, float v, const juce::String& text)
{
    const juce::ScopedValueSetter<bool> guard(updating, true);

    for (auto& k : knobs)
    {
        if (id == k.id)
        {
            if (!k.slider.isMouseButtonDown())
                k.slider.setValue(v, juce::dontSendNotification);

            k.value.setText(text, juce::dontSendNotification);
        }
    }

    if (id == "bus.in")
        compIn.setToggleState(v >= 0.5f, juce::dontSendNotification);
    else if (id == "sat.in")
        tube.setToggleState(v >= 0.5f, juce::dontSendNotification);
}

void MainComponent::BusPanel::setLink(const LinkState* link)
{
    linkId = link != nullptr ? link->id : juce::String();
    name = link != nullptr ? link->name : juce::String();
    daw = link != nullptr ? link->daw : LinkState::Daw();
    fader.setValues(daw.valid ? daw.volume : -1.0, daw.valid ? daw.pan : -1.0, daw.mute);

    for (auto& k : knobs)
    {
        const bool known = link != nullptr && link->params.count(k.id) > 0;
        k.slider.setEnabled(known);
        k.value.setText(known ? juce::String() : juce::String("-"), juce::dontSendNotification);
    }

    compIn.setEnabled(link != nullptr && link->params.count("bus.in") > 0);
    tube.setEnabled(link != nullptr && link->params.count("sat.in") > 0);

    if (link != nullptr)
    {
        for (const auto& [id, value] : link->params)
            setValue(id, value.value, value.text);

        updateLevels(*link);
    }
    else
    {
        hasGr = false;
        grDb = 0.0f;
        rms = 0.0f;
    }

    repaint();
}

void MainComponent::BusPanel::updateParameters(const LinkState& link, const juce::StringArray& ids)
{
    for (const auto& id : ids)
    {
        const auto it = link.params.find(id);

        if (it != link.params.end())
            setValue(id, it->second.value, it->second.text);
    }
}

void MainComponent::BusPanel::updateLevels(const LinkState& link)
{
    daw.volume = link.daw.volume;
    daw.pan = link.daw.pan;
    daw.mute = link.daw.mute;
    fader.setValues(daw.valid ? daw.volume : -1.0, daw.valid ? daw.pan : -1.0, daw.mute);
    hasGr = link.hasGr;
    grDb = juce::jmin(link.gr[0], link.gr[1]);
    rms = juce::jmax(link.peak[0], link.peak[1]);   // peak: the needle shows dBFS
}

void MainComponent::BusPanel::setMackieChannel(int channel, float meterDb)
{
    if (channel != mackieChannel)
        repaint(lcdArea);

    mackieChannel = channel;
    mackieMeterDb = channel >= 0 ? meterDb : -60.0f;
}

void MainComponent::BusPanel::tick()
{
    // The meters stay lit while a bus is connected (COMP IN shows on its own switch).
    const bool connected = linkId.isNotEmpty();
    grMeter.setLevel(hasGr ? grDb : 0.0f, true, connected);

    const float levelDb = juce::Decibels::gainToDecibels(rms, -100.0f);

    if (daw.valid && daw.volume >= 0.0)
    {
        const float fader = daw.mute ? -100.0f : juce::Decibels::gainToDecibels((float)daw.volume, -100.0f);
        outMeter.setLevel(levelDb + fader, false, connected);
        outMeter.setCaption("OUT POST FADER");
    }
    else if (mackieChannel >= 0)
    {
        outMeter.setLevel(mackieMeterDb, false, connected);
        outMeter.setCaption("OUT POST FADER");
    }
    else
    {
        outMeter.setLevel(levelDb, false, connected);
        outMeter.setCaption("OUT PRE (PLUG-IN)");
    }
}

void MainComponent::BusPanel::resized()
{
    // Everything scales with the panel (it is as high as the strips), so the layout
    // stays the same on any screen.
    scale = juce::jmin((float)getWidth() / (float)busWidth, (float)getHeight() / (float)busBaseHeight);
    const auto px = [this](float v) { return juce::roundToInt(v * scale); };

    auto area = getLocalBounds().reduced(px(10.0f), px(8.0f));
    area.removeFromTop(px(26.0f));                                   // BUS title
    lcdArea = area.removeFromTop(px(30.0f)).reduced(px(8.0f), px(2.0f));
    area.removeFromTop(px(8.0f));

    grMeter.setBounds(area.removeFromTop(px(178.0f)));
    area.removeFromTop(px(6.0f));
    outMeter.setBounds(area.removeFromTop(px(178.0f)));
    area.removeFromTop(px(12.0f));

    // Knob grid: 4 rows x 2, fixed row height; the switches right under it.
    const auto font = juce::FontOptions(juce::jmax(9.0f, 11.0f * scale), juce::Font::bold);
    const auto valueFont = juce::FontOptions(juce::jmax(8.5f, 10.0f * scale));

    for (int row = 0; row < 4; ++row)
    {
        auto line = area.removeFromTop(px(88.0f));

        for (int c = 0; c < 2; ++c)
        {
            auto& k = knobs[(size_t)(row * 2 + c)];
            auto cell = c == 0 ? line.removeFromLeft(line.getWidth() / 2) : line;

            k.title_.setFont(font);
            k.value.setFont(valueFont);
            k.title_.setBounds(cell.removeFromTop(px(16.0f)));
            k.value.setBounds(cell.removeFromBottom(px(14.0f)));

            const int side = juce::jmin(cell.getWidth(), cell.getHeight());
            k.slider.setBounds(cell.withSizeKeepingCentre(side, side));
        }
    }

    area.removeFromTop(px(8.0f));
    auto switches = area.removeFromTop(px(44.0f));
    compIn.setBounds(switches.removeFromLeft(switches.getWidth() / 2).reduced(px(8.0f), px(4.0f)));
    tube.setBounds(switches.reduced(px(8.0f), px(4.0f)));

    // The bus fader in the room that is left (a low window: none).
    area.removeFromTop(px(10.0f));
    fader.setVisible(faderShown && area.getHeight() > px(150.0f));
    fader.setBounds(area.withSizeKeepingCentre(juce::jmin(area.getWidth(), px(260.0f)), juce::jmin(area.getHeight(), px(330.0f))));
}

void MainComponent::BusPanel::paint(juce::Graphics& g)
{
    hubwidgets::drawInset(g, getLocalBounds().toFloat().reduced(1.0f), scale);
    hubwidgets::drawJoint(g, getLocalBounds());

    g.setColour(col::print);
    g.setFont(juce::FontOptions(juce::jmax(11.0f, 15.0f * scale), juce::Font::bold));
    g.drawText("BUS COMPRESSOR", getLocalBounds().reduced(juce::roundToInt(10.0f * scale), 0)
                                     .withTrimmedTop(juce::roundToInt(8.0f * scale))
                                     .withHeight(juce::roundToInt(26.0f * scale)),
               juce::Justification::centred);

    const auto shownName = daw.valid && daw.name.isNotEmpty() ? daw.name : name;
    const auto text = linkId.isEmpty() ? juce::String("NOT CONNECTED")
                    : shownName.isNotEmpty() ? shownName : juce::String("?");
    hubwidgets::drawLcd(g, lcdArea.toFloat(), text,
                        linkId.isEmpty() ? lcdAmber.withAlpha(0.4f) : lcdAmber, juce::Justification::centred);

    if (linkId.isNotEmpty())
    {
        const float r = juce::jmax(2.0f, 3.0f * scale);
        const auto lcd = lcdArea.toFloat();
        g.setColour(mackieChannel >= 0 || (daw.valid && daw.volume >= 0.0) ? col::ledGreen : juce::Colour(0xff2a2c2a));
        g.fillEllipse(juce::Rectangle<float>(r * 2.0f, r * 2.0f)
                          .withCentre({ lcd.getRight() - r * 2.2f, lcd.getY() + r * 2.2f }));
    }
}

// ============================================================
// MAIN COMPONENT
// ============================================================

MainComponent::MainComponent()
{
    setLookAndFeel(&lookAndFeel);
    lookAndFeel.setColour(juce::ScrollBar::thumbColourId, ownstrip::colours::printDim.withAlpha(0.55f));
    lookAndFeel.setColour(juce::ScrollBar::trackColourId, juce::Colours::black.withAlpha(0.25f));

    viewport.setViewedComponent(&stripsContainer, false);
    viewport.setScrollBarsShown(false, true);
    viewport.setScrollBarThickness(8);
    addAndMakeVisible(viewport);


    hub.addListener(this);

    if (hub.start())
        statusText = "Waiting for RSR Strip / Bus... (localhost:" + juce::String(our360::protocol::port) + ")";
    else
        statusText = "ERROR: port " + juce::String(our360::protocol::port) + " is busy. Is RSR Hub already running?";

    // ---- settings: Mackie ports, remembered track order ----
    juce::PropertiesFile::Options options;
    // Still "Our360": the settings file (ports, controller map, track order) keeps its place.
    options.applicationName = "Our360";
    options.filenameSuffix = ".settings";
    options.folderName = "Our360";
    options.osxLibrarySubFolder = "Application Support";
    settings.setStorageParameters(options);
    trackOrder.fromString(settings.getUserSettings()->getValue("trackOrder"));
    dynamicsSelected = settings.getUserSettings()->getBoolValue("dynamicsSelected", true);
    faderShown = settings.getUserSettings()->getBoolValue("faderShown", true);

    // ---- transport (Mackie buttons, LEDs from Studio One) ----
    const auto setUpButton = [this](juce::ToggleButton& button, const juce::String& id, int note)
    {
        setUpSwitch(button, id);
        button.onClick = [this, note]() { mackie.pressButton(note); };
        addAndMakeVisible(button);
    };

    setUpButton(rewindButton, "hub.rewind", MackieControl::rewind);
    setUpButton(forwardButton, "hub.forward", MackieControl::fastForward);
    setUpButton(stopButton, "hub.stop", MackieControl::stop);
    setUpButton(playButton, "hub.play", MackieControl::play);
    setUpButton(recordButton, "hub.rec", MackieControl::record);

    setUpButton(bankLeftButton, "hub.bank", MackieControl::bankLeft);
    setUpButton(bankRightButton, "hub.bank", MackieControl::bankRight);
    bankLeftButton.setTooltip("Mackie bank: previous 8 tracks");
    bankRightButton.setTooltip("Mackie bank: next 8 tracks");

    setUpSwitch(orderButton, "hub.order");
    orderButton.setTooltip("Learn Studio One's track order: the hub pages through all Mackie banks once "
                           "and comes back. Also done by itself when the Mackie ports open.");
    orderButton.onClick = [this]() { startOrderScan(); };
    addAndMakeVisible(orderButton);

    addAndMakeVisible(timeDisplay);
    timeDisplay.setText("----------");

    for (auto* label : { &inputLabel, &outputLabel })
    {
        label->setFont(juce::FontOptions(11.0f, juce::Font::bold));
        label->setColour(juce::Label::textColourId, col::printDim);
        label->setJustificationType(juce::Justification::centredRight);
        addAndMakeVisible(*label);
    }

    for (auto* box : { &inputBox, &outputBox })
    {
        box->setTextWhenNothingSelected("(none)");
        box->onChange = [this]() { openMackiePorts(); };
        addAndMakeVisible(*box);
    }

    mackie.onStateChanged = [this]() { mackieStateChanged(); };

    for (auto& extender : extenders)
    {
        extender = std::make_unique<MackieControl>();
        extender->onStateChanged = [this]() { mackieStateChanged(); };
    }

    refreshPortLists();

    // ---- hardware controller ----
    controllerLabel.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    controllerLabel.setColour(juce::Label::textColourId, col::printDim);
    controllerLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(controllerLabel);

    controllerBox.setTextWhenNothingSelected("(none)");
    controllerBox.addItemList(HardwareController::getInputNames(), 1);
    controllerBox.setSelectedItemIndex(HardwareController::getInputNames()
                                           .indexOf(settings.getUserSettings()->getValue("controllerIn")),
                                       juce::dontSendNotification);
    controllerBox.onChange = [this]() { openController(); };
    addAndMakeVisible(controllerBox);

    setUpSwitch(learnButton, "hub.learn");
    learnButton.setTooltip("Teach the controller: the hub rings one control after the other - turn / press the "
                           "same one on the controller. Moving a control in the hub jumps there. LEARN again stops.");
    learnButton.onClick = [this]() { learnClicked(); };
    addAndMakeVisible(learnButton);

    setUpSwitch(viewButton, "hub.view");
    viewButton.setTooltip("Faders and pan: shown, or folded to two value tiles per strip (more room for the knobs)");
    viewButton.onClick = [this]()
    {
        faderShown = !faderShown;
        settings.getUserSettings()->setValue("faderShown", faderShown);
        settings.getUserSettings()->saveIfNeeded();
        layoutStrips();
    };
    addAndMakeVisible(viewButton);

    setUpSwitch(clearButton, "hub.clear");
    clearButton.setTooltip("Back to the controller's default map (from its sketch). While learning: skip this control.");
    clearButton.onClick = [this]()
    {
        if (controller.isLearning())
        {
            controller.skip();
            return;
        }

        controller.setDefaultBindings();
        settings.getUserSettings()->setValue("controllerMap", controller.bindingsToString());
        settings.getUserSettings()->saveIfNeeded();
        showMessage("CONTROLLER: default map (CC 1-18 encoders, CC 20-24 buttons).");
        sendControllerValues();
    };
    addAndMakeVisible(clearButton);

    const auto savedMap = settings.getUserSettings()->getValue("controllerMap");

    if (savedMap.isNotEmpty())
        controller.bindingsFromString(savedMap);
    else
        controller.setDefaultBindings();

    controller.buttonTargets = { { "eq.hf_frequency", "eq.hf_bell" }, { "eq.lf_frequency", "eq.lf_bell" } };
    controller.onLearned = [this](const HardwareController::Binding& b)
    {
        settings.getUserSettings()->setValue("controllerMap", controller.bindingsToString());
        settings.getUserSettings()->saveIfNeeded();
        showMessage("LEARN: " + HardwareController::describe(b));
    };
    controller.onLearnTargetChanged = [this](const juce::String& id)
    {
        for (auto& strip : strips)
            strip->setHighlight(strip->linkId == learnStripId() ? id : juce::String());

        if (id.isEmpty())
        {
            learnButton.setToggleState(false, juce::dontSendNotification);
            clearButton.setButtonText("RESET");
            showMessage("LEARN done: " + juce::String((int)controller.getBindings().size()) + " controls bound.");
            sendControllerValues();
            return;
        }

        clearButton.setButtonText("SKIP");
        showMessage("LEARN: turn / press  " + id + "  on the controller   (SKIP: next, LEARN: stop)");
    };
    clearButton.setButtonText("RESET");
    openController();

    setSize(1480, 1000);
    startTimerHz(30);
}

MainComponent::~MainComponent()
{
    mackie.onStateChanged = nullptr;
    mackie.close();
    controller.close();

    for (auto& extender : extenders)
    {
        extender->onStateChanged = nullptr;
        extender->close();
    }

    stopTimer();
    hub.removeListener(this);
    strips.clear();
    setLookAndFeel(nullptr);
}

void MainComponent::paint(juce::Graphics& g)
{
    const float scale = 1.0f;

    if (background.isNull() || background.getWidth() != getWidth() || background.getHeight() != getHeight())
        background = hubwidgets::makePowderCoat(getWidth(), getHeight());

    g.drawImageAt(background, 0, 0);

    if (leftWood.isNull() || leftWood.getHeight() != leftCheek.getHeight())
    {
        leftWood = hubwidgets::makeWood(leftCheek.getWidth(), leftCheek.getHeight(), 11);
        rightWood = hubwidgets::makeWood(rightCheek.getWidth(), rightCheek.getHeight(), 29);
    }

    for (const auto& [cheek, wood] : { std::pair { leftCheek, &leftWood }, std::pair { rightCheek, &rightWood } })
    {
        // Shadow of the wood on the panel, then the cheek.
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillRect(cheek.expanded(3, 0));
        g.setOpacity(1.0f);   // images take the current colour's alpha
        g.drawImageAt(*wood, cheek.getX(), cheek.getY());
    }

    hubwidgets::drawInset(g, transportArea.toFloat(), scale);
    hubwidgets::drawInset(g, statusArea.toFloat(), scale);

    // Captions over the transport groups.
    g.setColour(col::printDim);
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    const auto caption = [&](juce::Component& from, juce::Component& to, const char* text)
    {
        const auto r = from.getBounds().getUnion(to.getBounds());
        g.drawText(text, r.withY(r.getY() - 14).withHeight(13), juce::Justification::centred);
    };
    caption(rewindButton, recordButton, "TRANSPORT");
    caption(bankLeftButton, orderButton, "MACKIE BANK");
    caption(learnButton, clearButton, "CONTROLLER");
    caption(viewButton, viewButton, "FADER");

    // Status line (printed on the plate).
    g.setColour(col::printDim);
    g.setFont(juce::FontOptions(11.5f));
    const auto line = messageTicks > 0 ? messageText + "\n" + describeMackieBank() : statusText;
    g.drawFittedText(line, statusArea.reduced(12, 4), juce::Justification::centredLeft, 2, 0.8f);

    if (strips.empty())
    {
        g.setColour(col::printDim);
        g.setFont(juce::FontOptions(16.0f, juce::Font::bold));
        g.drawFittedText("NO CHANNELS YET\nInsert RSR Strip on a track in Studio One.",
                         viewport.getBounds(), juce::Justification::centred, 2);
    }
}

void MainComponent::resized()
{
    background = {};
    auto area = getLocalBounds();
    leftCheek = area.removeFromLeft(cheekWidth);
    rightCheek = area.removeFromRight(cheekWidth);

    // The same margin everywhere: wood - panels, panel - panel, window edges.
    area.reduce(margin, margin);
    transportArea = area.removeFromTop(transportHeight);
    area.removeFromTop(margin);
    statusArea = area.removeFromBottom(statusHeight);
    area.removeFromBottom(4);   // the scroll bar sits right above the status line

    auto bar = transportArea.reduced(12, 10);
    timeDisplay.setBounds(bar.removeFromLeft(280));
    bar.removeFromLeft(20);
    bar = bar.withTrimmedTop(14);                     // room for the captions
    bar = bar.withHeight(juce::jmin(bar.getHeight(), 40));

    for (auto* button : { &rewindButton, &forwardButton, &stopButton, &playButton, &recordButton })
        button->setBounds(bar.removeFromLeft(64).reduced(2, 0));

    bar.removeFromLeft(16);
    bankLeftButton.setBounds(bar.removeFromLeft(48).reduced(2, 0));
    bankRightButton.setBounds(bar.removeFromLeft(48).reduced(2, 0));
    orderButton.setBounds(bar.removeFromLeft(84).reduced(2, 0));
    bar.removeFromLeft(16);
    learnButton.setBounds(bar.removeFromLeft(80).reduced(2, 0));
    clearButton.setBounds(bar.removeFromLeft(72).reduced(2, 0));
    bar.removeFromLeft(16);
    viewButton.setBounds(bar.removeFromLeft(64).reduced(2, 0));

    // Ports: MCU IN / MCU OUT / CONTROLLER, one row each (the full bar height).
    auto ports = transportArea.reduced(12, 8).removeFromRight(270);
    const int rowHeight = ports.getHeight() / 3;

    for (auto [label, box] : { std::pair { &inputLabel, &inputBox }, std::pair { &outputLabel, &outputBox },
                               std::pair { &controllerLabel, &controllerBox } })
    {
        auto line = ports.removeFromTop(rowHeight).reduced(0, 1);
        label->setBounds(line.removeFromLeft(84));
        box->setBounds(line.withTrimmedLeft(4));
    }

    viewport.setBounds(area);

    layoutStrips();
}

void MainComponent::layoutStrips()
{
    const int height = juce::jmax(viewport.getHeight() - viewport.getScrollBarThickness(), 400);
    // The strips' size depends only on the window height: one half of the panel and the
    // full fader section must fit (capped at maximumScale). Folding the faders or
    // switching halves never changes it.
    const float layoutScale = juce::jmin(maximumScale,
                                         (float)height / (float)(baseFixedParts() + baseOneHalf() + baseFaderSection));

    // Both halves when they fit at that size, else one of them (COMP / the bar switch).
    const int faderPart = faderShown ? baseFaderSection : baseFaderTiles;
    const bool bothHalves = layoutScale * (float)(baseFixedParts() + baseDynamicsHeight() + baseEqHeight() + faderPart)
                         <= (float)height;
    const bool showDynamics = bothHalves || dynamicsSelected;
    const bool showEq = bothHalves || !dynamicsSelected;

    viewButton.setToggleState(faderShown, juce::dontSendNotification);

    for (auto& strip : strips)
        strip->setSections(showDynamics, showEq, !bothHalves, faderShown, layoutScale);

    for (auto& bus : busPanels)
        bus->setFaderShown(faderShown);

    const int stripWidth = ChannelStrip::widthForScale(layoutScale);
    // A bus is a bit wider than one and a half channels.
    const int busPanelWidth = juce::roundToInt((float)stripWidth * 1.75f);

    // Channels and buses side by side, like modules in a frame.
    int x = 0;

    for (auto* item : row)
    {
        if (item == nullptr)   // between groups
        {
            x += margin;
            continue;
        }

        const bool isBus = dynamic_cast<BusPanel*>(item) != nullptr;
        item->setBounds(x, 0, isBus ? busPanelWidth : stripWidth, height);
        x += item->getWidth();
    }

    // StereoLink (chain) between neighbouring channels of the same group:
    // on their joint, on the COMP/GATE - EQ line.
    const int side = juce::jmax(20, juce::roundToInt((float)stripWidth * 0.19f));

    for (size_t i = 0; i < pairButtons.size() && i + 1 < strips.size(); ++i)
    {
        const auto& left = *strips[i];
        const auto& right = *strips[i + 1];
        const bool neighbours = left.getRight() == right.getX();

        pairButtons[i]->setVisible(neighbours);
        pairButtons[i]->setBounds(juce::Rectangle<int>(side, side)
                                      .withCentre({ left.getRight(), left.getY() + left.getDividerY() }));
        pairButtons[i]->toFront(false);
    }

    stripsContainer.setSize(juce::jmax(x, viewport.getWidth()), height);
}

MainComponent::ChannelStrip* MainComponent::findStrip(const juce::String& linkId)
{
    for (auto& strip : strips)
        if (strip->linkId == linkId)
            return strip.get();

    return nullptr;
}

void MainComponent::rebuildStrips()
{
    auto links = hub.getLinks("channel");

    // Studio One's order (remembered); tracks the hub has not seen yet go last,
    // in the order their plug-ins connected.
    std::stable_sort(links.begin(), links.end(), [this](const LinkState* a, const LinkState* b)
    {
        const int ia = orderOf(*a), ib = orderOf(*b);
        return (ia < 0 ? INT_MAX : ia) < (ib < 0 ? INT_MAX : ib);
    });

    // Layout: each bus after its own channels, then the channels without a bus.
    const auto buses = orderedBuses();
    const auto busIndexOf = [&buses](const LinkState& channel)
    {
        if (channel.bus.isEmpty())
            return -1;

        for (int b = 0; b < (int)buses.size(); ++b)
            if (displayNameOf(*buses[(size_t)b]).equalsIgnoreCase(channel.bus))
                return b;

        return -1;   // that bus is not open (or was renamed): shown without
    };

    std::stable_sort(links.begin(), links.end(), [&busIndexOf](const LinkState* a, const LinkState* b)
    {
        const int ia = busIndexOf(*a), ib = busIndexOf(*b);
        return (ia < 0 ? INT_MAX : ia) < (ib < 0 ? INT_MAX : ib);
    });

    std::vector<std::unique_ptr<ChannelStrip>> updated;

    for (const auto* link : links)
    {
        const int number = orderOf(*link) + 1;   // 0: not known
        std::unique_ptr<ChannelStrip> strip;

        for (auto& existing : strips)
        {
            if (existing != nullptr && existing->linkId == link->id)
            {
                strip = std::move(existing);
                break;
            }
        }

        if (strip == nullptr)
        {
            strip = std::make_unique<ChannelStrip>(hub, *link);

            const auto id = link->id;
            strip->onLinkClicked = [this, id]() { requestLink(id); };
            strip->onBusClicked = [this, id]() { busClicked(id); };
            strip->onFocusClicked = [this, id]() { setControllerTarget(id); };
            strip->onDynamicsClicked = [this]()
            {
                dynamicsSelected = !dynamicsSelected;
                settings.getUserSettings()->setValue("dynamicsSelected", dynamicsSelected);
                settings.getUserSettings()->saveIfNeeded();
                layoutStrips();
            };
            strip->onControlTouched = [this](const juce::String& logicalId)
            {
                if (controller.isLearning())
                    controller.setLearnTarget(logicalId);   // jump to that control
            };
            stripsContainer.addAndMakeVisible(*strip);
        }

        strip->updateFrom(*link, number);
        strip->setBusName(busIndexOf(*link) >= 0 ? link->bus : juce::String());
        updated.push_back(std::move(strip));
    }

    strips = std::move(updated);   // strips of disconnected links are deleted here

    // Bus panels, one per bus.
    std::vector<std::unique_ptr<BusPanel>> updatedBuses;

    for (const auto* bus : buses)
    {
        std::unique_ptr<BusPanel> panel;

        for (auto& existing : busPanels)
        {
            if (existing != nullptr && existing->linkId == bus->id)
            {
                panel = std::move(existing);
                break;
            }
        }

        if (panel == nullptr)
        {
            panel = std::make_unique<BusPanel>(hub);
            stripsContainer.addAndMakeVisible(*panel);
        }

        panel->setLink(bus);
        updatedBuses.push_back(std::move(panel));
    }

    busPanels = std::move(updatedBuses);

    // The row: [channels of bus 1][bus 1] gap [channels of bus 2][bus 2] gap ... [free channels].
    // nullptr = a gap between groups.
    row.clear();

    for (size_t b = 0; b < busPanels.size(); ++b)
    {
        if (!row.empty())
            row.push_back(nullptr);

        for (size_t i = 0; i < strips.size(); ++i)
            if (busIndexOf(*links[i]) == (int)b)
                row.push_back(strips[i].get());

        row.push_back(busPanels[b].get());
    }

    bool freeGroupStarted = false;

    for (size_t i = 0; i < strips.size(); ++i)
    {
        if (busIndexOf(*links[i]) >= 0)
            continue;

        if (!freeGroupStarted && !row.empty())
            row.push_back(nullptr);

        freeGroupStarted = true;
        row.push_back(strips[i].get());
    }

    // One ST button per pair of neighbours.
    const size_t pairs = strips.size() > 1 ? strips.size() - 1 : 0;

    while (pairButtons.size() > pairs)
        pairButtons.pop_back();

    while (pairButtons.size() < pairs)
    {
        const size_t index = pairButtons.size();
        auto button = std::make_unique<hubwidgets::ChainButton>();
        setUpSwitch(*button, "hub.stereo");
        button->setTooltip("StereoLink these two channels: the right one takes the left one's settings, "
                           "then both move together (all but phase). Press again to unlink.");
        button->onClick = [this, index]() { pairClicked(index); };
        stripsContainer.addAndMakeVisible(*button);
        pairButtons.push_back(std::move(button));
    }

    refreshStereoButtons();

    if (pendingLinkId.isNotEmpty() && findStrip(pendingLinkId) == nullptr)
    {
        pendingLinkId.clear();
        bankSearch = BankSearch::idle;
    }

    layoutStrips();
    updateMackieChannels();
    updateSelection();
    updateStatus();
    repaint();
}

// ============================================================
// HUB EVENTS
// ============================================================

void MainComponent::linksChanged()
{
    rebuildStrips();
}

void MainComponent::parametersChanged(const juce::String& linkId, const juce::StringArray& logicalIds)
{
    const auto* link = hub.findLink(linkId);

    if (link == nullptr)
        return;

    if (auto* bus = findBus(linkId))
        bus->updateParameters(*link, logicalIds);
    else if (auto* strip = findStrip(linkId))
        strip->updateParameters(*link, logicalIds);

    // Changed elsewhere (plug-in window, automation, the hub): the controller follows.
    if (linkId == controllerTarget && controller.isOpen())
    {
        const auto now = juce::Time::getMillisecondCounter();

        for (const auto& id : logicalIds)
        {
            const auto sent = controllerValues.find(linkId + "|" + id);

            if (sent != controllerValues.end() && now - sent->second.time < 500)
                continue;   // our own turn coming back

            if (const auto it = link->params.find(id); it != link->params.end())
                controller.sendValue(id, it->second.value);
        }
    }
}

void MainComponent::levelsChanged(const juce::String& linkId)
{
    const auto* link = hub.findLink(linkId);

    if (link == nullptr)
        return;

    if (auto* bus = findBus(linkId))
        bus->updateLevels(*link);
    else if (auto* strip = findStrip(linkId))
        strip->updateLevels(*link);
}

void MainComponent::timerCallback()
{
    bool metersMoved = mackie.decayMeters();

    for (auto& extender : extenders)
        metersMoved = extender->decayMeters() || metersMoved;

    if (metersMoved)
        updateMackieChannels();

    for (auto& strip : strips)
        strip->tickMeters();

    for (auto& bus : busPanels)
        bus->tick();

    if (bankSearch != BankSearch::idle)
        stepBankSearch();
    else if (orderScan != OrderScan::idle)
        stepOrderScan();
    else if (autoScanCountdown > 0 && --autoScanCountdown == 0)
        startOrderScan();
    else
        autoMatchTick();

    controllerTick();

    if (messageTicks > 0 && --messageTicks == 0)
        updateStatus();
}

// ============================================================
// NAMES FROM MACKIE CONTROL (automatic)
// ============================================================

int MainComponent::orderOf(const LinkState& link) const
{
    if (link.daw.valid && link.daw.index >= 0)
        return link.daw.index;

    return trackOrder.indexOf(link.name);
}

bool MainComponent::needsName(const LinkState& link) const
{
    // Studio One reports the track itself: nothing to find over Mackie.
    if (link.daw.valid && link.daw.name.isNotEmpty())
        return false;

    if (link.name.isEmpty())
        return true;

    // Shown on a Mackie channel: named.
    if (findMackieChannelFor(link.name) >= 0)
        return false;

    // A track the hub knows, just out of view: keep its name.
    // Not known at all (renamed in Studio One, or named before the hub remembered
    // the order): find it again.
    return !trackOrder.contains(link.name);
}

int MainComponent::findMackieChannelFor(const juce::String& trackName) const
{
    const int channelCount = (int)mackieUnits().size() * 8;

    for (int channel = 0; channel < channelCount; ++channel)
        if (sameTrackName(trackName, mackieChannel(channel)->name))
            return channel;

    return -1;
}

void MainComponent::autoMatchTick()
{
    if (!mackie.isInputOpen())
        return;

    const int channelCount = (int)mackieUnits().size() * 8;

    // Channels already taken by a named plug-in, and empty channels, are not candidates.
    std::vector<float> meters((size_t)channelCount);

    for (int c = 0; c < channelCount; ++c)
    {
        const auto* channel = mackieChannel(c);
        meters[(size_t)c] = channel->name.trim().isEmpty() ? std::nanf("") : channel->meterDb;
    }

    std::map<juce::String, float> peaks;
    std::map<juce::String, bool> strict;

    for (const auto& kind : { juce::String("channel"), juce::String("bus") })
    {
        for (const auto* link : hub.getLinks(kind))
        {
            if (needsName(*link))
            {
                peaks[link->id] = juce::jmax(link->peak[0], link->peak[1]);
                strict[link->id] = link->name.isNotEmpty();
            }
            else
            {
                const int c = findMackieChannelFor(link->name);

                if (c >= 0)
                    meters[(size_t)c] = std::nanf("");
            }
        }
    }

    matcher.tick(peaks, strict, meters);

    for (const auto& proposal : matcher.takeProposals())
    {
        const auto* channel = mackieChannel(proposal.channel);
        const auto* link = hub.findLink(proposal.linkId);

        if (channel == nullptr || link == nullptr || channel->name.trim().isEmpty())
            continue;

        hub.assignTrackName(proposal.linkId, channel->name.trim());
        showMessage("AUTO: " + (link->kind == "bus" ? juce::String("bus") : juce::String("strip"))
                    + " -> \"" + channel->name.trim() + "\" (match "
                    + juce::String(juce::roundToInt(proposal.score * 100.0f)) + "%)");
    }
}

// ============================================================
// TRACK ORDER
// ============================================================

juce::StringArray MainComponent::visibleNames() const
{
    juce::StringArray names;

    for (const auto* unit : mackieUnits())
        for (const auto& channel : unit->getBank())
            names.add(channel.name.trim());

    return names;
}

juce::String MainComponent::bankSignature() const
{
    return visibleNames().joinIntoString("|");
}

void MainComponent::saveTrackOrder()
{
    auto* store = settings.getUserSettings();
    store->setValue("trackOrder", trackOrder.toString());
    store->saveIfNeeded();
}

void MainComponent::bankMaybeChanged()
{
    const auto signature = bankSignature();

    if (signature == shownSignature)
        return;

    shownSignature = signature;
    matcher.resetChannels();

    // During the ORDER scan the scan merges (it knows where the first bank is).
    if (orderScan == OrderScan::idle && trackOrder.merge(visibleNames(), false))
    {
        saveTrackOrder();
        rebuildStrips();
    }
}

void MainComponent::startOrderScan()
{
    autoScanCountdown = -1;

    if (orderScan != OrderScan::idle || bankSearch != BankSearch::idle)
        return;

    if (!mackie.isInputOpen() || !mackie.isOutputOpen())
    {
        showMessage("ORDER needs Mackie Control: choose MCU IN / MCU OUT.");
        return;
    }

    orderScanStart = bankSignature();
    orderButton.setToggleState(true, juce::dontSendNotification);

    for (int i = 0; i < 32; ++i)        // Studio One stops at the first bank
        mackie.pressButton(MackieControl::bankLeft);

    orderScan = OrderScan::rewinding;
    orderScanWait = waitTicks;
    orderScanPosition = 0;
    orderScanHome = -1;
    orderScanSteps = 0;
}

void MainComponent::stepOrderScan()
{
    if (--orderScanWait > 0)
        return;

    const auto signature = bankSignature();

    if (orderScan == OrderScan::returning)
    {
        orderScan = OrderScan::idle;
        orderButton.setToggleState(false, juce::dontSendNotification);
        shownSignature.clear();
        bankMaybeChanged();
        rebuildStrips();
        showMessage("ORDER: " + juce::String(trackOrder.getNames().size()) + " tracks in Studio One's order.");
        return;
    }

    bool atEnd = false;

    if (orderScan == OrderScan::rewinding)
    {
        trackOrder.merge(visibleNames(), true);     // first bank: the order starts here
        orderScan = OrderScan::stepping;
    }
    else if (signature == orderScanLast || ++orderScanSteps > 128)
    {
        atEnd = true;                               // "bank right" did not move: last bank
    }
    else
    {
        ++orderScanPosition;
        trackOrder.merge(visibleNames(), false);
    }

    if (!atEnd && signature == orderScanStart && orderScanHome < 0)
        orderScanHome = orderScanPosition;

    if (atEnd)
    {
        saveTrackOrder();

        // Back to the bank that was shown before the scan.
        const int back = orderScanHome >= 0 ? orderScanPosition - orderScanHome : 0;

        for (int i = 0; i < back; ++i)
            mackie.pressButton(MackieControl::bankLeft);

        orderScan = OrderScan::returning;
        orderScanWait = waitTicks;
        return;
    }

    orderScanLast = signature;
    mackie.pressButton(MackieControl::bankRight);
    orderScanWait = waitTicks;
}

// ============================================================
// MACKIE CONTROL
// ============================================================

void MainComponent::refreshPortLists()
{
    auto* store = settings.getUserSettings();

    const auto pick = [](const juce::StringArray& names, const juce::String& saved, const char* hint)
    {
        if (saved.isNotEmpty())
            return saved;

        for (const auto& name : names)
            if (name.containsIgnoreCase("Our360") && name.containsIgnoreCase(hint))
                return name;

        return juce::String();
    };

    const auto inputs = MackieControl::getInputNames();
    const auto outputs = MackieControl::getOutputNames();

    inputBox.clear(juce::dontSendNotification);
    outputBox.clear(juce::dontSendNotification);
    inputBox.addItemList(inputs, 1);
    outputBox.addItemList(outputs, 1);

    const auto inputName = pick(inputs, store->getValue("mackieIn"), "from");
    const auto outputName = pick(outputs, store->getValue("mackieOut"), "to");

    inputBox.setSelectedItemIndex(inputs.indexOf(inputName), juce::dontSendNotification);
    outputBox.setSelectedItemIndex(outputs.indexOf(outputName), juce::dontSendNotification);

    openMackiePorts();
}

void MainComponent::openMackiePorts()
{
    const auto inputName = inputBox.getText();
    const auto outputName = outputBox.getText();

    auto* store = settings.getUserSettings();
    store->setValue("mackieIn", inputName);
    store->setValue("mackieOut", outputName);
    store->saveIfNeeded();

    mackie.open(inputName, outputName);

    // Extenders: found by port name, "Our360 X1 to S1" / "Our360 X1 from S1" ... X3.
    const auto inputs = MackieControl::getInputNames();
    const auto outputs = MackieControl::getOutputNames();

    for (int n = 0; n < (int)extenders.size(); ++n)
    {
        const auto tag = "Our360 X" + juce::String(n + 1);
        juce::String extenderIn, extenderOut;

        for (const auto& name : inputs)
            if (name.containsIgnoreCase(tag) && name.containsIgnoreCase("from"))
                extenderIn = name;

        for (const auto& name : outputs)
            if (name.containsIgnoreCase(tag) && name.containsIgnoreCase("to"))
                extenderOut = name;

        if (extenderIn.isNotEmpty() && extenderOut.isNotEmpty())
            extenders[(size_t)n]->open(extenderIn, extenderOut);
        else
            extenders[(size_t)n]->close();
    }

    shownSignature.clear();
    matcher.resetChannels();

    // Learn the order once the Mackie device in Studio One has sent its names.
    autoScanCountdown = mackie.isInputOpen() && mackie.isOutputOpen() ? autoScanDelayTicks : -1;

    rebuildStrips();
}

void MainComponent::mackieStateChanged()
{
    rewindButton.setToggleState(mackie.isLedOn(MackieControl::rewind), juce::dontSendNotification);
    forwardButton.setToggleState(mackie.isLedOn(MackieControl::fastForward), juce::dontSendNotification);
    stopButton.setToggleState(mackie.isLedOn(MackieControl::stop), juce::dontSendNotification);
    playButton.setToggleState(mackie.isLedOn(MackieControl::play), juce::dontSendNotification);
    recordButton.setToggleState(mackie.isLedOn(MackieControl::record), juce::dontSendNotification);

    bankMaybeChanged();
    updateMackieChannels();
    updateSelection();
    timeDisplay.setText(mackie.isInputOpen() ? mackie.getTimeDisplay() : juce::String("----------"));
    updateStatus();
}

std::vector<const MackieControl*> MainComponent::mackieUnits() const
{
    std::vector<const MackieControl*> units { &mackie };

    for (const auto& extender : extenders)
        if (extender->isInputOpen())
            units.push_back(extender.get());

    return units;
}

const MackieControl::BankStrip* MainComponent::mackieChannel(int index) const
{
    const auto units = mackieUnits();
    const int unit = index / 8;

    if (index < 0 || unit >= (int)units.size())
        return nullptr;

    return &units[(size_t)unit]->getBank()[(size_t)(index % 8)];
}

juce::String MainComponent::mackieSelectedName() const
{
    for (const auto* unit : mackieUnits())
    {
        const auto name = unit->getSelectedName();

        if (name.isNotEmpty())
            return name;
    }

    return {};
}

int MainComponent::openExtenderCount() const
{
    return (int)mackieUnits().size() - 1;
}

void MainComponent::updateMackieChannels()
{
    for (auto& strip : strips)
    {
        int channel = findMackieChannelFor(strip->getName());

        if (channel < 0)
            if (const auto* link = hub.findLink(strip->linkId); link != nullptr && link->daw.valid)
                channel = findMackieChannelFor(link->daw.name);

        strip->setMackieChannel(channel, channel >= 0 ? mackieChannel(channel)->meterDb : -60.0f);
    }

    for (auto& bus : busPanels)
    {
        const int busChannel = findMackieChannelFor(bus->name);
        bus->setMackieChannel(busChannel, busChannel >= 0 ? mackieChannel(busChannel)->meterDb : -60.0f);
    }
}

void MainComponent::updateSelection()
{
    // Studio One's selected track (its own report, else the Mackie select LEDs).
    juce::String selectedId;

    for (auto& strip : strips)
    {
        const auto* link = hub.findLink(strip->linkId);
        bool selected = false;

        if (link != nullptr && link->daw.valid)
        {
            selected = link->daw.selected;
        }
        else
        {
            const auto* channel = mackieChannel(strip->getMackieChannel());
            selected = channel != nullptr && channel->selected;
        }

        if (selected && selectedId.isEmpty())
            selectedId = strip->linkId;
    }

    // The controller follows a new selection in Studio One; a click on a strip's
    // name in the hub picks a strip too.
    if (selectedId.isNotEmpty() && selectedId != lastStudioOneSelection)
        setControllerTarget(selectedId);

    lastStudioOneSelection = selectedId;

    for (auto& strip : strips)
        strip->setSelected(strip->linkId == controllerTarget);
}

void MainComponent::setControllerTarget(const juce::String& linkId)
{
    controllerTarget = linkId;

    for (auto& strip : strips)
        strip->setSelected(strip->linkId == controllerTarget);

    // The controller's counters and LEDs take this strip's values.
    sendControllerValues();

    if (controller.isLearning())
        for (auto& strip : strips)
            strip->setHighlight(strip->linkId == learnStripId() ? controller.getLearnTarget() : juce::String());
}

void MainComponent::openController()
{
    const auto name = controllerBox.getText();
    auto* store = settings.getUserSettings();
    store->setValue("controllerIn", name);
    store->saveIfNeeded();

    if (name.isNotEmpty() && controller.open(name))
        sendControllerValues();
    else if (name.isNotEmpty())
        showMessage("CONTROLLER: cannot open \"" + name + "\" - is it used by Studio One? "
                    "Remove it there (Options > External Devices), then choose it here again.");
    else if (name.isEmpty())
        controller.close();
}

void MainComponent::learnClicked()
{
    if (controller.isLearning())
    {
        controller.stopLearning();
        return;
    }

    if (!controller.isOpen())
    {
        showMessage("LEARN: choose the controller's MIDI port (CONTROLLER) first.");
        return;
    }

    learnButton.setToggleState(true, juce::dontSendNotification);

    // The controller's layout: dynamics and filters, then the EQ, top to bottom.
    controller.startLearning({ "comp.ratio", "comp.threshold", "comp.release", "comp.fast_attack",
                               "gate.range", "gate.threshold", "gate.release", "gate.expand",
                               "eq.hp_frequency", "eq.lp_frequency",
                               "eq.hf_gain", "eq.hf_frequency", "eq.hf_bell",
                               "eq.hmf_gain", "eq.hmf_frequency", "eq.hmf_q", "eq.in",
                               "eq.lmf_gain", "eq.lmf_frequency", "eq.lmf_q",
                               "eq.lf_gain", "eq.lf_frequency", "eq.lf_bell" });
}

juce::String MainComponent::learnStripId() const
{
    if (controllerTarget.isNotEmpty())
        return controllerTarget;

    return strips.empty() ? juce::String() : strips.front()->linkId;
}

void MainComponent::sendControllerValues()
{
    const auto* link = hub.findLink(controllerTarget);

    if (link == nullptr || !controller.isOpen())
        return;

    for (const auto& b : controller.getBindings())
        if (const auto it = link->params.find(b.id); it != link->params.end())
            controller.sendValue(b.id, it->second.value);
}

void MainComponent::controllerTick()
{
    const auto events = controller.poll();

    if (controllerTarget.isEmpty() || events.empty())
        return;

    const auto* link = hub.findLink(controllerTarget);

    if (link == nullptr)
        return;

    const auto now = juce::Time::getMillisecondCounter();

    for (const auto& event : events)
    {
        const auto key = controllerTarget + "|" + event.id;

        // Current value: what was just sent (the plug-in reports back a little later),
        // else what the plug-in reported.
        float current = 0.0f;
        const auto sent = controllerValues.find(key);
        const auto reported = link->params.find(event.id);

        if (sent != controllerValues.end() && now - sent->second.time < 500)
            current = sent->second.value;
        else if (reported != link->params.end())
            current = reported->second.value;
        else
            continue;   // the plug-in has no such parameter

        // Buttons toggle; encoders move by what the controller reports (the sketch's
        // counter: 1/127 of the range per step).
        const float value = event.press ? (current >= 0.5f ? 0.0f : 1.0f)
                                        : juce::jlimit(0.0f, 1.0f, current + event.delta);

        controllerValues[key] = { value, now };
        hub.setParameter(controllerTarget, event.id, value);
        controller.sendValue(event.id, value);   // counter / LED in the controller
    }
}

std::vector<const LinkState*> MainComponent::orderedBuses() const
{
    auto buses = hub.getLinks("bus");

    std::stable_sort(buses.begin(), buses.end(), [this](const LinkState* a, const LinkState* b)
    {
        const int ia = orderOf(*a), ib = orderOf(*b);
        return (ia < 0 ? INT_MAX : ia) < (ib < 0 ? INT_MAX : ib);
    });

    return buses;
}

juce::String MainComponent::displayNameOf(const LinkState& link)
{
    return link.daw.valid && link.daw.name.isNotEmpty() ? link.daw.name : link.name;
}

MainComponent::BusPanel* MainComponent::findBus(const juce::String& linkId)
{
    for (auto& bus : busPanels)
        if (bus->linkId == linkId)
            return bus.get();

    return nullptr;
}

void MainComponent::busClicked(const juce::String& channelLinkId)
{
    const auto* channel = hub.findLink(channelLinkId);

    if (channel == nullptr)
        return;

    juce::PopupMenu menu;
    menu.addSectionHeader("Show this channel with");
    menu.addItem(1, "No bus", true, channel->bus.isEmpty());

    const auto buses = orderedBuses();
    juce::StringArray names;

    for (const auto* bus : buses)
    {
        const auto name = displayNameOf(*bus);

        if (name.isEmpty() || names.contains(name))
            continue;   // a bus without a name cannot be bound yet

        names.add(name);
        menu.addItem(names.size() + 1, name, true, channel->bus.equalsIgnoreCase(name));
    }

    if (names.isEmpty())
        menu.addItem(-1, "(no RSR Bus with a name is open)", false, false);

    auto* strip = findStrip(channelLinkId);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(strip),
                       [this, channelLinkId, names](int result)
                       {
                           if (result == 1)
                               hub.assignBus(channelLinkId, {});
                           else if (result >= 2 && result - 2 < names.size())
                               hub.assignBus(channelLinkId, names[result - 2]);
                       });
}

void MainComponent::showMessage(const juce::String& text)
{
    messageText = text;
    messageTicks = 30 * 6;
    repaint(statusArea);
}

void MainComponent::updateStatus()
{
    if (!hub.isListening())
    {
        repaint(statusArea);
        return;   // keeps the "port busy" error
    }

    const auto links = hub.getLinks("channel");
    int named = 0, inView = 0;

    for (auto& strip : strips)
    {
        const auto* link = hub.findLink(strip->linkId);
        named += strip->getName().isNotEmpty() || (link != nullptr && link->daw.valid) ? 1 : 0;
        inView += strip->getMackieChannel() >= 0 ? 1 : 0;
    }

    juce::String line = "STRIPS " + juce::String((int)links.size()) + "  (named " + juce::String(named)
                      + ", post-fader " + juce::String(inView) + ")     BUS " + juce::String((int)hub.getLinks("bus").size())
                      + "     ORDER " + juce::String(trackOrder.getNames().size()) + " tracks";

    if (named < (int)links.size())
        line << "     - unnamed strips get their names while audio plays";

    statusText = line + "\n" + describeMackieBank();
    repaint(statusArea);
}

juce::String MainComponent::describeMackieBank() const
{
    if (!mackie.isInputOpen())
        return "Mackie: not connected (choose MCU IN / MCU OUT)";

    const auto units = mackieUnits();
    juce::String text = "Mackie " + juce::String((int)units.size() * 8) + " ch (main + "
                      + juce::String(openExtenderCount()) + " ext):";

    for (const auto* unit : units)
        for (const auto& channel : unit->getBank())
            text << " [" << (channel.name.isNotEmpty() ? channel.name : juce::String("-"))
                 << (channel.selected ? "*" : "") << "]";

    return text;
}

// ============================================================
// MANUAL LINK (fallback)
// ============================================================

void MainComponent::requestLink(const juce::String& linkId)
{
    if (bankSearch != BankSearch::idle || orderScan != OrderScan::idle)
        return;

    if (!mackie.isInputOpen() || !mackie.isOutputOpen())
    {
        showMessage("LINK needs Mackie Control: choose MCU IN / MCU OUT.");
        return;
    }

    pendingLinkId = linkId;

    const auto selectedName = mackieSelectedName();

    if (selectedName.isNotEmpty())
    {
        finishLink(selectedName);
        return;
    }

    if (auto* strip = findStrip(linkId))
        strip->setLinkInProgress(true);

    for (int i = 0; i < 32; ++i)
        mackie.pressButton(MackieControl::bankLeft);

    bankSearch = BankSearch::rewinding;
    bankSearchWaitTicks = waitTicks;
    bankSearchSteps = 0;
    lastBankSignature.clear();
}

void MainComponent::stepBankSearch()
{
    if (--bankSearchWaitTicks > 0)
        return;

    const auto selectedName = mackieSelectedName();

    if (selectedName.isNotEmpty())
    {
        bankSearch = BankSearch::idle;
        finishLink(selectedName);
        return;
    }

    const auto signature = bankSignature();

    if (bankSearch == BankSearch::stepping && signature == lastBankSignature)
    {
        endBankSearch("LINK: no track is selected in Studio One. Select the track first, then press LINK.");
        return;
    }

    if (++bankSearchSteps > 64)
    {
        endBankSearch("LINK: the selected track was not found in the Mackie banks.");
        return;
    }

    lastBankSignature = signature;
    mackie.pressButton(MackieControl::bankRight);
    bankSearch = BankSearch::stepping;
    bankSearchWaitTicks = waitTicks;
}

void MainComponent::endBankSearch(const juce::String& failureMessage)
{
    bankSearch = BankSearch::idle;

    if (auto* strip = findStrip(pendingLinkId))
        strip->setLinkInProgress(false);

    pendingLinkId.clear();
    showMessage(failureMessage);
}

void MainComponent::finishLink(const juce::String& trackName)
{
    bankSearch = BankSearch::idle;

    if (auto* strip = findStrip(pendingLinkId))
        strip->setLinkInProgress(false);

    // The plug-in stores the name in the project and reports it back.
    hub.assignTrackName(pendingLinkId, trackName.trim());
    pendingLinkId.clear();
}

// ============================================================
// STEREOLINK
// ============================================================

void MainComponent::pairClicked(size_t leftIndex)
{
    if (leftIndex + 1 >= strips.size())
        return;

    const auto leftId = strips[leftIndex]->linkId;
    const auto rightId = strips[leftIndex + 1]->linkId;
    const auto* left = hub.findLink(leftId);
    const auto* right = hub.findLink(rightId);

    if (left == nullptr || right == nullptr)
        return;

    // A channel left alone in its group is unlinked too.
    const auto leaveGroup = [this](const juce::String& id)
    {
        const auto* link = hub.findLink(id);

        if (link == nullptr || link->group.isEmpty())
            return;

        const auto group = link->group;
        hub.setStereoGroup(id, {});

        std::vector<juce::String> rest;

        for (const auto* other : hub.getLinks("channel"))
            if (other->id != id && other->group == group)
                rest.push_back(other->id);

        if (rest.size() == 1)
            hub.setStereoGroup(rest.front(), {});
    };

    // Linked together: unlink the pair.
    if (left->group.isNotEmpty() && left->group == right->group)
    {
        hub.setStereoGroup(leftId, {});
        hub.setStereoGroup(rightId, {});
        return;   // buttons update when the plug-ins report back
    }

    // Link: each leaves its old pair, the right one takes the left one's settings.
    leaveGroup(leftId);
    leaveGroup(rightId);

    const auto group = juce::Uuid().toString().substring(0, 8);
    hub.setStereoGroup(leftId, group);
    hub.setStereoGroup(rightId, group);
    hub.copyParameters(leftId, rightId);
}

void MainComponent::refreshStereoButtons()
{
    // Lit: the two neighbours are in the same StereoLink group.
    for (size_t i = 0; i < pairButtons.size() && i + 1 < strips.size(); ++i)
    {
        const auto* left = hub.findLink(strips[i]->linkId);
        const auto* right = hub.findLink(strips[i + 1]->linkId);
        const bool linked = left != nullptr && right != nullptr
                         && left->group.isNotEmpty() && left->group == right->group;
        pairButtons[i]->setToggleState(linked, juce::dontSendNotification);
    }
}
