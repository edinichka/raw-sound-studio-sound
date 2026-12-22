#include "ChannelStripPanel.h"

namespace our360
{

namespace
{
    // Same geometry as the Channel Link panel (PluginEditor.cpp, LAYOUT):
    // 4 columns x 12 half-rows, knobs span 2 half-rows, switches 1.
    constexpr int panelColumns = 4;
    constexpr int panelHalfRows = 12;
    constexpr float baseColumnWidth = 96.0f;
    constexpr float baseHalfRowHeight = 44.0f;
    constexpr float baseHalvesGap = 12.0f;
    constexpr float basePadding = 8.0f;
    constexpr float baseLabelHeight = 28.0f;
    constexpr float baseSwitchHeight = 26.0f;

    struct SectionTitle { int column; int halfRow; const char* text; };

    constexpr SectionTitle sectionTitles[] =
    {
        { 0, 0,  "COMP" },
        { 1, 5,  "GATE" },
        { 0, 11, "FILTER" },
        { 3, 0,  "HF" },
        { 3, 5,  "HMF" },
        { 3, 6,  "LMF" },
        { 3, 11, "LF" }
    };

    struct SectionDivider { int firstColumn; int leftHalfRow; int rightHalfRow; };

    constexpr SectionDivider sectionDividers[] =
    {
        { 0, 5,  4 },    // COMP / GATE
        { 0, 9,  10 },   // GATE / FILTER
        { 2, 2,  3 },    // HF / HMF
        { 2, 6,  6 },    // HMF / LMF
        { 2, 10, 9 }     // LMF / LF
    };

    const juce::Colour bellRim { 0xfff5a623 };
}

const std::vector<ChannelStripPanel::ControlDef>& ChannelStripPanel::controlDefs()
{
    using K = Kind;

    // { logicalId, title, kind, halfRow, column, halfRowSpan, pushId, onText, offText }
    static const std::vector<ControlDef> defs =
    {
        // COMP
        { "comp.fast_attack", "",               K::toggle,   0,  1, 1, nullptr, "F.A", "F.A" },
        { "comp.ratio",       "RATIO",          K::knob,     1,  0, 2, nullptr, nullptr, nullptr },
        { "comp.threshold",   "THRESHOLD",      K::knob,     2,  1, 2, nullptr, nullptr, nullptr },
        { "comp.release",     "RELEASE",        K::knob,     3,  0, 2, nullptr, nullptr, nullptr },

        // GATE / EXPANDER
        { "gate.expand",      "",               K::toggle,   4,  1, 1, nullptr, "E", "G" },
        { "gate.range",       "RANGE",          K::knob,     5,  0, 2, nullptr, nullptr, nullptr },
        { "gate.threshold",   "THRESHOLD",      K::knob,     6,  1, 2, nullptr, nullptr, nullptr },
        { "gate.release",     "RELEASE",        K::knob,     7,  0, 2, nullptr, nullptr, nullptr },

        // FILTER
        { "eq.hp_frequency",  "HPF",            K::knob,     9,  0, 2, nullptr, nullptr, nullptr },
        { "eq.lp_frequency",  "LPF",            K::knob,     10, 1, 2, nullptr, nullptr, nullptr },

        // HF (push = shelf / bell)
        { "eq.hf_gain",       "HF GAIN",        K::knob,     0,  2, 2, nullptr, nullptr, nullptr },
        { "eq.hf_frequency",  "HF kHz",         K::pushKnob, 1,  3, 2, "eq.hf_bell", nullptr, nullptr },

        // HMF
        { "eq.hmf_gain",      "HMF GAIN",       K::knob,     2,  2, 2, nullptr, nullptr, nullptr },
        { "eq.hmf_frequency", "HMF FREQ",       K::knob,     3,  3, 2, nullptr, nullptr, nullptr },
        { "eq.hmf_q",         "HMF Q",          K::knob,     4,  2, 2, nullptr, nullptr, nullptr },
        { "eq.in",            "",               K::toggle,   5,  3, 2, nullptr, "EQ", "EQ" },   // lit = in

        // LMF
        { "eq.lmf_gain",      "LMF GAIN",       K::knob,     6,  2, 2, nullptr, nullptr, nullptr },
        { "eq.lmf_frequency", "LMF FREQ",       K::knob,     7,  3, 2, nullptr, nullptr, nullptr },
        { "eq.lmf_q",         "LMF Q",          K::knob,     8,  2, 2, nullptr, nullptr, nullptr },

        // LF (push = shelf / bell)
        { "eq.lf_frequency",  "LF Hz",          K::pushKnob, 9,  3, 2, "eq.lf_bell", nullptr, nullptr },
        { "eq.lf_gain",       "LF GAIN",        K::knob,     10, 2, 2, nullptr, nullptr, nullptr }
    };

    return defs;
}

int ChannelStripPanel::baseWidth(bool isStacked)
{
    if (isStacked)
        return juce::roundToInt(basePadding * 2.0f + 2.0f * baseColumnWidth);

    return juce::roundToInt(basePadding * 2.0f + (float)panelColumns * baseColumnWidth + baseHalvesGap);
}

float ChannelStripPanel::baseHalvesDividerY()
{
    return basePadding + (float)panelHalfRows * baseHalfRowHeight + baseHalvesGap * 0.5f;
}

int ChannelStripPanel::baseHeight(bool isStacked)
{
    if (isStacked)
        return juce::roundToInt(basePadding * 2.0f + 2.0f * (float)panelHalfRows * baseHalfRowHeight
                                + baseHalvesGap);

    return juce::roundToInt(basePadding * 2.0f + (float)panelHalfRows * baseHalfRowHeight);
}

void ChannelStripPanel::setStacked(bool shouldBeStacked)
{
    if (stacked == shouldBeStacked)
        return;

    stacked = shouldBeStacked;

    for (auto& control : controls)
        updateLabel(*control);

    resized();
    repaint();
}

juce::Rectangle<int> ChannelStripPanel::titleArea(int column, int halfRow) const
{
    const auto origin = cellOrigin(column, halfRow);
    const auto cell = juce::Rectangle<float>(origin.x, origin.y, baseColumnWidth * scaleX, baseHalfRowHeight * scaleY)
                          .toNearestInt();
    return cell.reduced(juce::roundToInt(3.0f * scale), juce::roundToInt(9.0f * scaleY));
}

void ChannelStripPanel::setClickableTitle(const juce::String& title, bool clickable)
{
    if (clickable)
        clickableTitles.addIfNotAlreadyThere(title);
    else
        clickableTitles.removeString(title);

    repaint();
}

void ChannelStripPanel::mouseDown(const juce::MouseEvent& e)
{
    for (const auto& title : sectionTitles)
        if (clickableTitles.contains(title.text) && titleArea(title.column, title.halfRow).contains(e.getPosition())
            && onTitleClicked != nullptr)
            onTitleClicked(title.text);
}

void ChannelStripPanel::setHighlight(const juce::String& logicalId)
{
    if (highlightId != logicalId)
    {
        highlightId = logicalId;
        repaint();
    }
}

void ChannelStripPanel::paintOverChildren(juce::Graphics& g)
{
    if (highlightId.isEmpty())
        return;

    juce::Component* target = nullptr;

    for (auto& control : controls)
    {
        const bool match = highlightId == control->def->logicalId
                        || (control->def->pushId != nullptr && highlightId == control->def->pushId);

        if (match)
            target = control->knob != nullptr ? static_cast<juce::Component*>(control->knob.get())
                                              : static_cast<juce::Component*>(control->button.get());
    }

    if (target == nullptr)
        return;

    const auto ring = target->getBounds().toFloat().expanded(4.0f * scale);
    const auto amber = juce::Colour(0xffffa733);
    g.setColour(amber.withAlpha(0.25f));
    g.drawRoundedRectangle(ring, 6.0f * scale, 6.0f * scale);
    g.setColour(amber);
    g.drawRoundedRectangle(ring, 6.0f * scale, 2.0f);
}

float ChannelStripPanel::getHalvesDividerY() const
{
    return cellOrigin(0, panelHalfRows).y + baseHalvesGap * scaleY * 0.5f;
}

juce::Point<float> ChannelStripPanel::cellOrigin(int column, int halfRow) const
{
    const float columnWidth = baseColumnWidth * scaleX;
    const float halfRowHeight = baseHalfRowHeight * scaleY;
    const float padding = basePadding * scale;
    const float gap = baseHalvesGap * (stacked ? scaleY : scaleX);

    if (stacked)
    {
        // The EQ half (columns 2-3) moves under the COMP/GATE/FILTER half.
        const bool lowerHalf = column >= 2;
        const int c = lowerHalf ? column - 2 : column;
        const int r = lowerHalf ? halfRow + panelHalfRows : halfRow;

        return { (float)panelArea.getX() + padding + (float)c * columnWidth,
                 (float)panelArea.getY() + padding + (float)r * halfRowHeight + (lowerHalf ? gap : 0.0f) };
    }

    return { (float)panelArea.getX() + padding + (float)column * columnWidth + (column >= 2 ? gap : 0.0f),
             (float)panelArea.getY() + padding + (float)halfRow * halfRowHeight };
}

ChannelStripPanel::ChannelStripPanel()
{
    setColour(backgroundColourId, juce::Colours::black);
    setColour(frameColourId, juce::Colour(60, 60, 60));
    setColour(lineColourId, juce::Colour(80, 80, 80));
    setColour(lineShadowColourId, juce::Colours::transparentBlack);
    setColour(titleColourId, juce::Colours::white);

    for (const auto& def : controlDefs())
    {
        auto control = std::make_unique<Control>();
        control->def = &def;
        const juce::String logicalId = def.logicalId;

        if (def.kind == Kind::toggle)
        {
            control->button = std::make_unique<juce::ToggleButton>(def.offText);
            control->button->setComponentID(logicalId);
            control->button->setClickingTogglesState(true);

            auto* button = control->button.get();
            const ControlDef* d = &def;

            button->onClick = [this, button, logicalId, d]()
            {
                const bool on = button->getToggleState();
                button->setButtonText(on ? d->onText : d->offText);

                if (onParameterChange != nullptr)
                    onParameterChange(logicalId, on ? 1.0f : 0.0f);
            };

            addAndMakeVisible(*control->button);
        }
        else
        {
            control->knob = std::make_unique<PushSlider>();
            control->knob->setComponentID(logicalId);
            control->knob->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            control->knob->setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            control->knob->setRange(0.0, 1.0, 0.001);

            auto* knob = control->knob.get();

            knob->onValueChange = [this, knob, logicalId]()
            {
                if (onParameterChange != nullptr)
                    onParameterChange(logicalId, (float)knob->getValue());
            };

            knob->onAltClick = [this, knob, logicalId]()
            {
                if (getDefaultValue == nullptr)
                    return;

                const float value = getDefaultValue(logicalId);
                knob->setValue(value, juce::dontSendNotification);

                if (onParameterChange != nullptr)
                    onParameterChange(logicalId, value);
            };

            if (def.kind == Kind::pushKnob)
            {
                const juce::String pushId = def.pushId;
                pushStates[pushId] = false;

                knob->onPush = [this, pushId]()
                {
                    if (!useBellButtons)
                        setBell(pushId, !pushStates[pushId], true);
                };

                auto button = std::make_unique<juce::ToggleButton>("BELL");
                button->setComponentID(pushId);
                button->setClickingTogglesState(true);
                auto* rawButton = button.get();
                button->onClick = [this, pushId, rawButton]()
                {
                    setBell(pushId, rawButton->getToggleState(), true);
                };
                addChildComponent(*button);
                bellButtons[pushId] = std::move(button);
            }

            control->label = std::make_unique<juce::Label>();
            control->label->setJustificationType(juce::Justification::centred);
            control->label->setFont(juce::Font(11.0f));
            control->label->setInterceptsMouseClicks(false, false);
            control->label->setMinimumHorizontalScale(0.5f);   // narrow hub strips

            addAndMakeVisible(*control->knob);
            addAndMakeVisible(*control->label);
        }

        controls.push_back(std::move(control));
    }

    for (auto& control : controls)
        updateLabel(*control);
}

ChannelStripPanel::~ChannelStripPanel() = default;

void ChannelStripPanel::setBellButtons(bool shouldUseButtons)
{
    useBellButtons = shouldUseButtons;

    for (auto& [id, button] : bellButtons)
        button->setVisible(useBellButtons);

    resized();
    repaint();
}

void ChannelStripPanel::setBell(const juce::String& pushId, bool bell, bool notify)
{
    pushStates[pushId] = bell;

    if (auto it = bellButtons.find(pushId); it != bellButtons.end())
        it->second->setToggleState(bell, juce::dontSendNotification);

    for (auto& control : controls)
    {
        if (control->def->pushId != nullptr && pushId == control->def->pushId)
        {
            updatePushRim(*control);
            updateLabel(*control);
        }
    }

    if (notify && onParameterChange != nullptr)
        onParameterChange(pushId, bell ? 1.0f : 0.0f);
}

// ============================================================
// VALUES
// ============================================================

ChannelStripPanel::Control* ChannelStripPanel::findControl(const juce::String& logicalId)
{
    for (auto& control : controls)
        if (logicalId == control->def->logicalId)
            return control.get();

    return nullptr;
}

void ChannelStripPanel::setParameter(const juce::String& logicalId,
                                     float value,
                                     const juce::String& text)
{
    // Bell switches live on the HF/LF frequency knobs.
    if (pushStates.find(logicalId) != pushStates.end())
    {
        setBell(logicalId, value >= 0.5f, false);
        return;
    }

    auto* control = findControl(logicalId);

    if (control == nullptr)
        return;

    if (control->button != nullptr)
    {
        const bool on = value >= 0.5f;
        control->button->setToggleState(on, juce::dontSendNotification);
        control->button->setButtonText(on ? control->def->onText : control->def->offText);
        return;
    }

    // Do not fight the user's drag; the confirmed value arrives afterwards.
    if (!control->knob->isMouseButtonDown())
        control->knob->setValue(value, juce::dontSendNotification);

    control->valueText = text;
    updateLabel(*control);
}

void ChannelStripPanel::updateLabel(Control& control)
{
    if (control.label == nullptr)
        return;

    juce::String title = control.def->title;

    // Narrow hub strips (stacked): the one long title shortened, so it does not wrap.
    if (stacked && title == "THRESHOLD")
        title = "THRESH";

    if (control.def->pushId != nullptr)
    {
        const bool bell = pushStates[control.def->pushId];

        // Stacked (narrow hub strips): "HF BELL" instead of "HF kHz - BELL".
        if (stacked)
            title = title.upToFirstOccurrenceOf(" ", false, false) + (bell ? " BELL" : " SHELF");
        else
            title << (bell ? " - BELL" : " - SHELF");
    }

    control.label->setText(title + "\n" + control.valueText, juce::dontSendNotification);
}

void ChannelStripPanel::updatePushRim(Control& control)
{
    if (control.knob == nullptr || control.def->pushId == nullptr)
        return;

    if (pushStates[control.def->pushId])
        control.knob->setColour(juce::Slider::rotarySliderOutlineColourId, bellRim);
    else
        control.knob->removeColour(juce::Slider::rotarySliderOutlineColourId);

    control.knob->repaint();
}

// ============================================================
// LAYOUT
// ============================================================

void ChannelStripPanel::resized()
{
    // Fill the given bounds: columns stretch with the width, rows with the
    // height (knobs stay round, they take the smaller side of their cell).
    scaleX = (float)getWidth() / (float)baseWidth(stacked);
    scaleY = (float)getHeight() / (float)baseHeight(stacked);
    scale = juce::jmin(scaleX, scaleY);

    panelArea = getLocalBounds();

    const float columnWidth = baseColumnWidth * scaleX;
    const float halfRowHeight = baseHalfRowHeight * scaleY;
    // Narrow hub strips (stacked) get smaller label text, so it fits the columns.
    const float labelHeight = stacked ? juce::jmax(20.0f, baseLabelHeight * scale)
                                      : juce::jmax(24.0f, baseLabelHeight * scale);
    const float labelFont = stacked ? juce::jmax(9.0f, 11.5f * scale)
                                    : juce::jmax(11.0f, 11.5f * scale);
    const float switchHeight = juce::jmax(20.0f, baseSwitchHeight * scale);

    for (auto& control : controls)
    {
        const auto& def = *control->def;

        const auto origin = cellOrigin(def.column, def.halfRow);

        auto cell = juce::Rectangle<float>(origin.x, origin.y, columnWidth,
                                           (float)def.halfRowSpan * halfRowHeight).toNearestInt();

        if (control->button != nullptr)
        {
            // Square switches, like the controller's buttons.
            const int side = juce::roundToInt(juce::jmin(switchHeight * 1.2f, columnWidth - 8.0f));
            control->button->setBounds(cell.withSizeKeepingCentre(side, side));
        }
        else
        {
            control->label->setFont(juce::Font(labelFont));
            control->label->setBounds(cell.removeFromTop(juce::roundToInt(labelHeight)));
            control->knob->setBounds(cell.reduced(juce::roundToInt(6.0f * scale), 2));
        }
    }

    // BELL switches: in the HF / LF title cells, left of the title text.
    if (useBellButtons)
    {
        const int side = juce::roundToInt(juce::jmin(switchHeight * 1.2f, columnWidth - 8.0f));

        for (const auto& title : sectionTitles)
        {
            const juce::String text = title.text;
            const juce::String pushId = text == "HF" ? "eq.hf_bell" : text == "LF" ? "eq.lf_bell" : "";
            auto it = bellButtons.find(pushId);

            if (it == bellButtons.end())
                continue;

            const auto origin = cellOrigin(title.column, title.halfRow);
            const auto cell = juce::Rectangle<float>(origin.x, origin.y,
                                                     columnWidth, halfRowHeight).toNearestInt();
            const int width = juce::roundToInt((float)side * 1.5f);
            it->second->setBounds(juce::Rectangle<int>(width, side)
                                      .withCentre({ cell.getX() + juce::roundToInt(columnWidth * 0.38f),
                                                    cell.getCentreY() }));
        }
    }
}

void ChannelStripPanel::paint(juce::Graphics& g)
{
    if (panelArea.isEmpty())
        return;

    const auto background = findColour(backgroundColourId);
    const auto frame = findColour(frameColourId);
    const auto lineColour = findColour(lineColourId);
    const auto shadow = findColour(lineShadowColourId);

    if (!background.isTransparent())
    {
        g.setColour(background);
        g.fillRoundedRectangle(panelArea.toFloat().reduced(1.0f), 6.0f * scale);
    }

    if (!frame.isTransparent())
    {
        g.setColour(frame);
        g.drawRoundedRectangle(panelArea.toFloat().reduced(1.0f), 6.0f * scale, 1.0f);
    }

    const float columnWidth = baseColumnWidth * scaleX;
    const float halfRowHeight = baseHalfRowHeight * scaleY;

    juce::Path lines;

    // Line between the two halves: vertical side by side, horizontal stacked.
    if (stacked)
    {
        const float y = getHalvesDividerY();
        lines.startNewSubPath((float)panelArea.getX() + basePadding * scale, y);
        lines.lineTo((float)panelArea.getRight() - basePadding * scale, y);
    }
    else
    {
        const float x = cellOrigin(2, 0).x - baseHalvesGap * scaleX * 0.5f;
        lines.startNewSubPath(x, cellOrigin(0, 0).y);
        lines.lineTo(x, cellOrigin(0, panelHalfRows).y);
    }

    for (const auto& divider : sectionDividers)
    {
        const auto left = cellOrigin(divider.firstColumn, divider.leftHalfRow);
        const auto right = cellOrigin(divider.firstColumn + 1, divider.rightHalfRow);
        const float x1 = right.x + columnWidth;

        lines.startNewSubPath(left.x, left.y);
        lines.lineTo(right.x - 14.0f * scale, left.y);
        lines.lineTo(right.x + 14.0f * scale, right.y);
        lines.lineTo(x1, right.y);
    }

    const juce::PathStrokeType stroke(2.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt);

    if (!shadow.isTransparent())
    {
        g.setColour(shadow);
        g.strokePath(lines, stroke, juce::AffineTransform::translation(1.0f, 1.5f));
    }

    g.setColour(lineColour);
    g.strokePath(lines, stroke);

    g.setColour(findColour(titleColourId));
    g.setFont(juce::Font(juce::jmax(11.0f, 15.0f * scale), juce::Font::bold));

    for (const auto& title : sectionTitles)
    {
        const auto origin = cellOrigin(title.column, title.halfRow);
        const auto cell = juce::Rectangle<float>(origin.x, origin.y,
                                                 columnWidth, halfRowHeight).toNearestInt();

        if (clickableTitles.contains(title.text))
        {
            // A raised tab behind the title, with a fold arrow: it is a button.
            const auto tab = titleArea(title.column, title.halfRow).toFloat();
            g.setColour(juce::Colours::white.withAlpha(0.09f));
            g.fillRoundedRectangle(tab, 4.0f * scale);
            g.setColour(juce::Colour(0xffffa733).withAlpha(0.75f));
            g.drawRoundedRectangle(tab, 4.0f * scale, 1.2f);

            const float a = tab.getHeight() * 0.18f;
            juce::Path arrow;
            arrow.addTriangle(tab.getRight() - 3.4f * a, tab.getCentreY() - a * 0.6f,
                              tab.getRight() - 1.4f * a, tab.getCentreY() - a * 0.6f,
                              tab.getRight() - 2.4f * a, tab.getCentreY() + a * 0.7f);
            g.setColour(juce::Colour(0xffffa733));
            g.fillPath(arrow);
            g.setColour(findColour(titleColourId));
        }

        g.drawText(title.text, cell.reduced(8, 4),
                   (title.column % 2) == 1 ? juce::Justification::centredRight
                                           : juce::Justification::centredLeft);
    }
}

} // namespace our360
