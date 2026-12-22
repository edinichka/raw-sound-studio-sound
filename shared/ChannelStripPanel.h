#pragma once

#include <JuceHeader.h>
#include "Our360LookAndFeel.h"
#include <map>
#include <memory>
#include <vector>

namespace our360
{

// One channel strip laid out 1:1 like the hardware controller (and like the
// Channel Link panel): COMP / GATE / FILTER on the left, HF / HMF / LMF / LF
// on the right. Scales to whatever size it is given, keeping proportions.
//
// It knows nothing about connections: values come in through setParameter(),
// user changes go out through onParameterChange (logical ID, SSL 0..1 value).
class ChannelStripPanel : public juce::Component
{
public:
    // Colours of the panel drawing (setColour on the panel). A transparent background
    // lets the parent paint its own (the own plug-in's metal plate); a non-transparent
    // lineShadowColourId draws every line twice, 1 px apart, so it looks engraved.
    enum ColourIds
    {
        backgroundColourId  = 0x3360001,
        frameColourId       = 0x3360002,
        lineColourId        = 0x3360003,
        lineShadowColourId  = 0x3360004,
        titleColourId       = 0x3360005
    };

    ChannelStripPanel();
    ~ChannelStripPanel() override;

    // A value reported by Channel Link (SSL normalized value + SSL's text).
    void setParameter(const juce::String& logicalId, float value, const juce::String& text);

    std::function<void(const juce::String& logicalId, float value)> onParameterChange;

    // Alt+click on a knob resets it to this value (not set: Alt+click does nothing special).
    std::function<float(const juce::String& logicalId)> getDefaultValue;

    // true: HF / LF shelf-bell get their own BELL switches next to the section titles
    // (own plug-in); false: a click on the frequency knob toggles it (controller-like).
    void setBellButtons(bool shouldUseButtons);

    // stacked = false: halves side by side, exactly like the controller.
    // stacked = true:  COMP/GATE/FILTER on top, EQ below (hub mixer strip).
    void setStacked(bool shouldBeStacked);

    // Stacked: y of the line between COMP/GATE/FILTER and EQ (panel coordinates).
    float getHalvesDividerY() const;

    // Size at scale 1.0; the panel keeps this aspect ratio.
    static int baseWidth(bool stacked = false);
    static int baseHeight(bool stacked = false);

    // Stacked, scale 1.0: y of the line between COMP/GATE/FILTER and EQ (the hub shows
    // only the part above it when the EQ is folded away).
    static float baseHalvesDividerY();

    // Learning the hardware controller: a ring around this control ("" = none).
    // A bell id (eq.hf_bell) rings its frequency knob.
    void setHighlight(const juce::String& logicalId);

    // Section titles that work as buttons (hub: COMP folds COMP / GATE / FILTER away):
    // drawn as a raised tab with a fold arrow; a click calls onTitleClicked.
    void setClickableTitle(const juce::String& title, bool clickable);
    std::function<void(const juce::String& title)> onTitleClicked;
    void mouseDown(const juce::MouseEvent& e) override;

    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;

private:
    enum class Kind { knob, pushKnob, toggle };

    struct ControlDef
    {
        const char* logicalId;
        const char* title;
        Kind kind;
        int halfRow;
        int column;
        int halfRowSpan;
        const char* pushId;    // pushKnob: parameter toggled by a click (bell)
        const char* onText;    // toggle: text when on
        const char* offText;   // toggle: text when off
    };

    struct Control
    {
        const ControlDef* def = nullptr;
        std::unique_ptr<PushSlider> knob;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::ToggleButton> button;
        juce::String valueText;
    };

    static const std::vector<ControlDef>& controlDefs();

    Control* findControl(const juce::String& logicalId);
    void updateLabel(Control& control);
    void updatePushRim(Control& control);

    // Top-left corner of a cell (column, half-row of the controller layout).
    juce::Point<float> cellOrigin(int column, int halfRow) const;

    std::vector<std::unique_ptr<Control>> controls;
    std::map<juce::String, bool> pushStates;     // eq.hf_bell / eq.lf_bell
    std::map<juce::String, std::unique_ptr<juce::ToggleButton>> bellButtons;   // same keys
    bool useBellButtons = false;
    void setBell(const juce::String& pushId, bool bell, bool notify);

    juce::String highlightId;
    juce::StringArray clickableTitles;
    juce::Rectangle<int> titleArea(int column, int halfRow) const;

    bool stacked = false;
    float scale = 1.0f;     // overall (fonts, padding): min of the two below
    float scaleX = 1.0f;    // columns follow the width ...
    float scaleY = 1.0f;    // ... and rows the height, so strips can be narrower
    juce::Rectangle<int> panelArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChannelStripPanel)
};

} // namespace our360
