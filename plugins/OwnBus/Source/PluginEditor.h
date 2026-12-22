#pragma once

// Editor of Our360 Bus: console look shared with Our360 Strip (OwnStripLookAndFeel.h):
// VU meter for the gain reduction between IN / OUT LED meters, two rows of knobs
// (THRESHOLD RATIO ATTACK RELEASE / MAKEUP S/C HPF MIX TUBE) and a row of switches.
// Alt+click resets a knob; a click on the TUBE knob switches the tube on / off.

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "Our360LookAndFeel.h"
#include "OwnStripLookAndFeel.h"

class OwnBusLedMeter : public juce::Component
{
public:
    explicit OwnBusLedMeter (juce::String titleText) : title (std::move (titleText)) {}
    void update (float peakL, float peakR, float frameSeconds);
    void paint (juce::Graphics&) override;

private:
    struct Bar { float shown = -100.0f, hold = -100.0f, holdAge = 0.0f; };
    juce::String title;
    Bar bars[2];
};

class OwnBusVuMeter : public juce::Component
{
public:
    void update (float grDb, bool isOn, float frameSeconds);
    void paint (juce::Graphics&) override;

private:
    float needle = 0.0f, velocity = 0.0f;   // needle position in dB of GR (<= 0)
    float peakGr = 0.0f, peakAge = 0.0f;
    bool isLit = true;
    juce::Image lit, unlit;
};

class OwnBusEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    explicit OwnBusEditor (OwnBusProcessor&);
    ~OwnBusEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void syncLabels();
    juce::Image makePlate (int width, int height) const;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        const char* id;
        const char* title;
        our360::PushSlider slider;
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    struct Switch
    {
        const char* id;
        const char* text;
        juce::ToggleButton button;
        std::unique_ptr<ButtonAttachment> attachment;
    };

    OwnBusProcessor& ownProcessor;
    ownstrip::LookAndFeel lookAndFeel;   // before the components: outlives them

    OwnBusVuMeter vu;
    OwnBusLedMeter inMeter { "IN" }, outMeter { "OUT" };

    std::array<Knob, 8> knobs {{
        { "bus.threshold", "THRESHOLD", {}, {}, {} },
        { "bus.ratio",     "RATIO",     {}, {}, {} },
        { "bus.attack",    "ATTACK",    {}, {}, {} },
        { "bus.release",   "RELEASE",   {}, {}, {} },
        { "bus.makeup",    "MAKEUP",    {}, {}, {} },
        { "bus.sc_hpf",    "S/C HPF",   {}, {}, {} },
        { "bus.mix",       "MIX",       {}, {}, {} },
        { "sat.drive",     "TUBE",      {}, {}, {} }
    }};

    std::array<Switch, 3> switches {{
        { "bus.in",       "COMP IN",  {}, {} },
        { "sat.in",       "TUBE",     {}, {} },
        { "bus.mix_lock", "MIX LOCK", {}, {} }
    }};

    juce::Image background;
    juce::Rectangle<int> meterPlate, knobPlate, barPlate;
    float scale = 1.0f;
    bool tubeShownOn = false;

    static constexpr int baseWidth = 600;
    static constexpr int baseHeight = 520;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OwnBusEditor)
};
