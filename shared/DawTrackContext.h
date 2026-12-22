#pragma once

#include <JuceHeader.h>
#include <memory>

// What the DAW tells a VST3 plug-in about the channel it sits on.
//
// Studio One does this through the PreSonus Plug-In Extensions (ipslcontextinfo.h,
// shipped with JUCE): the host's IComponentHandler is also an IContextInfoProvider,
// and the plug-in's edit controller implements IContextInfoHandler2, which the host
// calls at start-up and whenever something changes (name, index, colour, volume...).
// This is the way SSL 360 / Console 1 style plug-ins get Studio One's track name,
// number, colour, fader level and selection.
//
// Use: return it from AudioProcessor::getVST3ClientExtensions(). The host may notify
// from any thread; get() is safe from any thread.
class DawTrackContext : public juce::VST3ClientExtensions
{
public:
    struct Info
    {
        bool valid = false;          // the host answered at least once
        juce::String name;           // full track name as in the mixer
        int index = -1;              // channel index from 0 (Studio One's order)
        int type = -1;               // 0 track, 1 bus, 2 FX, 3 synth, 4 in, 5 out
        juce::Colour colour;
        bool hasColour = false;
        double volume = -1.0;        // fader as gain factor (1 = 0 dB), < 0 = unknown
        double pan = -1.0;           // 0 left, 0.5 centre, 1 right; < 0 = unknown
        bool mute = false;
        bool selected = false;

        juce::var toVar() const;     // for the hub protocol ("daw" object)
    };

    DawTrackContext();
    ~DawTrackContext() override;

    Info get() const;   // any thread

    // VST3ClientExtensions
    int32_t queryIEditController (const Steinberg::TUID iid, void** obj) override;
    void setIComponentHandler (Steinberg::FUnknown* handler) override;

private:
    class Handler;
    friend class Handler;

    void refresh (const char* changedId);   // from the host's notification

    std::unique_ptr<Handler> handler;
    Steinberg::FUnknown* componentHandler = nullptr;

    mutable juce::CriticalSection lock;
    Info info;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DawTrackContext)
};
