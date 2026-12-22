#pragma once

#include <JuceHeader.h>

// =====================================================================
// Our360 protocol: Channel Link plug-ins <-> Our360 hub.
//
// Transport: TCP on localhost (juce::InterprocessConnection). The hub is
// the server; every Channel Link instance connects to it and reconnects
// by itself if the hub starts later or restarts.
//
// Every message is one JSON object (UTF-8) with a "type":
//
//   Channel Link / Bus Link -> hub
//     hello   { id, kind, name, colour, group, plugin, params: [ {p, v, t}, ... ] }
//             sent on connect and whenever the hosted SSL is replaced;
//             kind = "channel" (Channel Link) or "bus" (Bus Link)
//     track   { name, colour, group }  track renamed / recoloured, or StereoLink group changed
//     params  { params: [ {p, v, t}, ... ] }   changed parameters only
//     levels  { peak: [l, r], rms: [l, r] }    ~30 times a second, linear 0..1+
//             (measured at the plug-in's insert point: after SSL, before the fader)
//
//   hub -> Channel Link
//     set     { p, v }               set one SSL parameter
//     assign  { name }               the user linked this plug-in to a Studio One
//                                    track in the hub (name from the Mackie display);
//                                    saved in the project, used when the DAW gives
//                                    the plug-in no track name
//     group   { group }              StereoLink group ("" = none); saved in the project
//
//   p = logical parameter ID (SSLParameterMap, e.g. "comp.ratio")
//   v = normalized SSL value 0..1
//   t = SSL's own display text for that value
// =====================================================================

namespace our360::protocol
{
    constexpr int port = 53600;
    constexpr juce::uint32 magic = 0x4f333630;   // "O360"

    inline juce::MemoryBlock encode(const juce::var& message)
    {
        const auto text = juce::JSON::toString(message, true);
        return juce::MemoryBlock(text.toRawUTF8(), text.getNumBytesAsUTF8());
    }

    inline juce::var decode(const juce::MemoryBlock& data)
    {
        return juce::JSON::parse(data.toString());
    }

    inline juce::var makeMessage(const juce::String& type)
    {
        auto* object = new juce::DynamicObject();
        object->setProperty("type", type);
        return juce::var(object);
    }

    inline void set(juce::var& message, const juce::Identifier& key, const juce::var& value)
    {
        if (auto* object = message.getDynamicObject())
            object->setProperty(key, value);
    }

    inline juce::var makeParam(const juce::String& logicalId, float value, const juce::String& text)
    {
        auto* object = new juce::DynamicObject();
        object->setProperty("p", logicalId);
        object->setProperty("v", value);
        object->setProperty("t", text);
        return juce::var(object);
    }
}
