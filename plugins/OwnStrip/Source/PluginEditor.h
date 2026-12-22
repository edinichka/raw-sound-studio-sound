#pragma once

// Editor of Our360 Strip (console look, OwnStripLookAndFeel.h): the same panel as the hardware controller / Channel Link
// (shared/ChannelStripPanel), plus
//   - a meter column on the right: IN (L/R), COMP GR, GATE, OUT (L/R), INPUT / OUTPUT trims;
//   - a bar under the panel with the parameters the controller has no place for:
//     DYN IN, PRE EQ, PEAK, gate F.A, gate HOLD, E/G style, phase.
// The whole window scales with a fixed aspect ratio.

#include <JuceHeader.h>
#include <map>
#include "PluginProcessor.h"
#include "Our360LookAndFeel.h"
#include "OwnStripLookAndFeel.h"
#include "ChannelStripPanel.h"

class OwnStripMeters : public juce::Component
{
public:
    void update (const OwnStripProcessor::Meters& m, float frameSeconds);
    void paint (juce::Graphics&) override;

private:
    struct Bar
    {
        float shown = -100.0f;      // displayed dB
        float hold = -100.0f;       // peak hold dB (levels) / deepest dB (GR, gate)
        float holdAge = 0.0f;
    };

    static void fall (Bar& b, float db, float frameSeconds, bool reduction);

    Bar in[2], out[2];
    Bar gr { 0.0f, 0.0f, 0.0f }, gate { 0.0f, 0.0f, 0.0f };
};

class OwnStripEditor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit OwnStripEditor (OwnStripProcessor&);
    ~OwnStripEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void syncPanel();
    juce::Image makePlate (int width, int height) const;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct SmallKnob
    {
        const char* id;
        const char* title;
        our360::PushSlider slider;   // Alt+click = default
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    struct Switch
    {
        const char* id;
        const char* onText;
        const char* offText;
        juce::ToggleButton button;
        std::unique_ptr<ButtonAttachment> attachment;
    };

    OwnStripProcessor& ownProcessor;

    // Declared before every component so it outlives them all.
    ownstrip::LookAndFeel lookAndFeel;

    our360::ChannelStripPanel panel;
    OwnStripMeters meters;

    SmallKnob inputKnob { "global.input_gain", "INPUT", {}, {}, {} };
    SmallKnob outputKnob { "global.output_gain", "OUTPUT", {}, {}, {} };
    SmallKnob holdKnob { "gate.hold", "HOLD", {}, {}, {} };

    std::array<Switch, 6> switches {{
        { "dyn.in",           "DYN IN", "DYN IN", {}, {} },
        { "dyn.pre_eq",       "PRE EQ", "PRE EQ", {}, {} },
        { "comp.peak",        "PEAK",   "PEAK",   {}, {} },
        { "gate.fast_attack", "G F.A",  "G F.A",  {}, {} },
        { "eq.style",         "E",      "G",      {}, {} },
        { "global.phase",     "PHASE",  "PHASE",  {}, {} }
    }};

    std::map<juce::String, std::pair<float, juce::String>> lastSent;

    juce::Image background;   // metal plate, rebuilt on resize
    float scale = 1.0f;
    juce::Rectangle<int> panelBounds, columnBounds, barBounds;

    static constexpr int columnBaseWidth = 132;
    static constexpr int barBaseHeight = 58;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OwnStripEditor)
};
