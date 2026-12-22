#pragma once

#include <JuceHeader.h>
#include <array>
#include <functional>
#include <map>

// Connects one of our own plug-ins (RSR Strip = "channel", RSR Bus = "bus") to the
// RSR Hub, with the same protocol as Channel Link (Our360Protocol.h):
//   - hello / params / track / levels to the hub; set / assign / group from it;
//   - parameters are the plug-in's own APVTS parameters with the logical IDs
//     (comp.ratio, bus.threshold, ...): normalized value + display text;
//   - what the DAW reports about the channel ("daw": name, index, type, colour, fader
//     volume, mute, selection - Studio One via the PreSonus extensions, DawTrackContext);
//   - the bus the channel is shown with in the hub (set there, kept in the project);
//   - track name (assigned by the hub from the Mackie display) and StereoLink group are
//     kept in the APVTS state (properties hubTrackName / hubGroup), so the project saves them;
//   - levels: peak / rms after the plug-in (before the fader) and gain reduction
//     ("gr": comp, gate for the strip; bus GR for the bus).
//
// Message thread only. Create it after the APVTS, destroy it before.
class OwnHubLink : private juce::InterprocessConnection,
                   private juce::Timer
{
public:
    struct Levels
    {
        std::array<float, 2> peak { 0.0f, 0.0f };   // linear
        std::array<float, 2> rms { 0.0f, 0.0f };    // linear
        std::array<float, 2> gr { 0.0f, 0.0f };     // dB, <= 0
    };

    OwnHubLink (juce::AudioProcessorValueTreeState& state,
                juce::String kind,                       // "channel" or "bus"
                juce::String pluginName,                 // shown in the hub
                juce::StringArray logicalIds,            // parameters the hub may see and set
                std::function<Levels()> takeLevels,
                std::function<juce::var()> dawInfo = {});   // DawTrackContext::Info::toVar(), sent as "daw"
    ~OwnHubLink() override;

private:
    void connectionMade() override;
    void connectionLost() override;
    void messageReceived (const juce::MemoryBlock& data) override;
    void timerCallback() override;

    void sendHello();
    void sendTrackIfChanged();
    void sendChangedParameters();
    void send (const juce::var& message);

    juce::String trackName() const;
    juce::String group() const;
    juce::String bus() const;

    juce::AudioProcessorValueTreeState& state;
    const juce::String kind, pluginName;
    std::map<juce::String, juce::RangedAudioParameter*> parameters;
    std::function<Levels()> takeLevels;
    std::function<juce::var()> dawInfo;
    juce::var currentDawInfo() const;

    const juce::String instanceId { juce::Uuid().toString() };
    bool connected = false;
    int ticksUntilReconnect = 0;

    juce::String sentName, sentGroup, sentDaw, sentBus;
    struct Sent { float value = -1.0f; juce::String text; };
    std::map<juce::String, Sent> lastSent;
};
