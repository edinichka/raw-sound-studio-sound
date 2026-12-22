#include "OwnHubLink.h"
#include "Our360Protocol.h"

namespace
{
    constexpr int timerHz = 30;
    constexpr int reconnectEveryTicks = timerHz * 2;   // try the hub every 2 s
    constexpr int connectTimeoutMs = 100;              // localhost: refused at once

    const juce::Identifier nameProperty { "hubTrackName" };
    const juce::Identifier groupProperty { "hubGroup" };
    const juce::Identifier busProperty { "hubBus" };       // channel: bus it is shown with in the hub
}

OwnHubLink::OwnHubLink (juce::AudioProcessorValueTreeState& s, juce::String k, juce::String plugin,
                        juce::StringArray logicalIds, std::function<Levels()> levels,
                        std::function<juce::var()> daw)
    : juce::InterprocessConnection (true, our360::protocol::magic),
      state (s), kind (std::move (k)), pluginName (std::move (plugin)), takeLevels (std::move (levels)),
      dawInfo (std::move (daw))
{
    for (const auto& id : logicalIds)
        if (auto* p = state.getParameter (id))
            parameters[id] = p;

    startTimerHz (timerHz);
}

OwnHubLink::~OwnHubLink()
{
    stopTimer();
    disconnect();   // required before an InterprocessConnection is destroyed
}

juce::String OwnHubLink::trackName() const { return state.state.getProperty (nameProperty).toString(); }
juce::String OwnHubLink::group() const     { return state.state.getProperty (groupProperty).toString(); }
juce::String OwnHubLink::bus() const       { return state.state.getProperty (busProperty).toString(); }

juce::var OwnHubLink::currentDawInfo() const
{
    return dawInfo != nullptr ? dawInfo() : juce::var();
}

void OwnHubLink::connectionMade()
{
    connected = true;
    sendHello();
}

void OwnHubLink::connectionLost()
{
    connected = false;
    ticksUntilReconnect = reconnectEveryTicks;
}

void OwnHubLink::messageReceived (const juce::MemoryBlock& data)
{
    const auto message = our360::protocol::decode (data);
    const auto type = message["type"].toString();

    if (type == "set")
    {
        const auto it = parameters.find (message["p"].toString());
        if (it != parameters.end())
        {
            auto* p = it->second;
            p->beginChangeGesture();
            p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (float) message["v"]));
            p->endChangeGesture();
        }
    }
    else if (type == "assign")
    {
        state.state.setProperty (nameProperty, message["name"].toString(), nullptr);   // reported back next tick
    }
    else if (type == "group")
    {
        state.state.setProperty (groupProperty, message["group"].toString(), nullptr);
    }
    else if (type == "bus")
    {
        state.state.setProperty (busProperty, message["name"].toString(), nullptr);
    }
}

void OwnHubLink::send (const juce::var& message)
{
    if (connected)
        sendMessage (our360::protocol::encode (message));
}

void OwnHubLink::timerCallback()
{
    if (! connected)
    {
        if (--ticksUntilReconnect <= 0)
        {
            ticksUntilReconnect = reconnectEveryTicks;
            connectToSocket ("127.0.0.1", our360::protocol::port, connectTimeoutMs);   // hello follows
        }

        takeLevels();   // do not hold old peaks
        return;
    }

    sendTrackIfChanged();
    sendChangedParameters();

    const auto levels = takeLevels();
    juce::var message = our360::protocol::makeMessage ("levels");
    our360::protocol::set (message, "peak", juce::Array<juce::var> { levels.peak[0], levels.peak[1] });
    our360::protocol::set (message, "rms", juce::Array<juce::var> { levels.rms[0], levels.rms[1] });
    our360::protocol::set (message, "gr", juce::Array<juce::var> { levels.gr[0], levels.gr[1] });
    send (message);
}

void OwnHubLink::sendHello()
{
    sentName = trackName();
    sentGroup = group();
    sentBus = bus();
    const auto daw = currentDawInfo();
    sentDaw = juce::JSON::toString (daw, true);
    lastSent.clear();

    juce::Array<juce::var> list;
    for (const auto& [id, p] : parameters)
    {
        const float v = p->getValue();
        const auto t = p->getCurrentValueAsText();
        list.add (our360::protocol::makeParam (id, v, t));
        lastSent[id] = { v, t };
    }

    juce::var message = our360::protocol::makeMessage ("hello");
    our360::protocol::set (message, "id", instanceId);
    our360::protocol::set (message, "kind", kind);
    our360::protocol::set (message, "name", sentName);
    our360::protocol::set (message, "colour", juce::Colour (0xff808080).toString());
    our360::protocol::set (message, "group", sentGroup);
    our360::protocol::set (message, "plugin", pluginName);
    our360::protocol::set (message, "daw", daw);
    our360::protocol::set (message, "bus", sentBus);
    our360::protocol::set (message, "params", list);
    send (message);
}

void OwnHubLink::sendTrackIfChanged()
{
    const auto name = trackName();
    const auto g = group();
    const auto daw = currentDawInfo();
    const auto dawText = juce::JSON::toString (daw, true);

    const auto b = bus();

    if (name == sentName && g == sentGroup && dawText == sentDaw && b == sentBus)
        return;

    sentName = name;
    sentGroup = g;
    sentDaw = dawText;
    sentBus = b;

    juce::var message = our360::protocol::makeMessage ("track");
    our360::protocol::set (message, "name", name);
    our360::protocol::set (message, "colour", juce::Colour (0xff808080).toString());
    our360::protocol::set (message, "group", g);
    our360::protocol::set (message, "daw", daw);
    our360::protocol::set (message, "bus", b);
    send (message);
}

void OwnHubLink::sendChangedParameters()
{
    juce::Array<juce::var> list;

    for (const auto& [id, p] : parameters)
    {
        const float v = p->getValue();
        auto& sent = lastSent[id];
        if (std::abs (v - sent.value) < 1.0e-5f)
            continue;

        const auto t = p->getCurrentValueAsText();
        list.add (our360::protocol::makeParam (id, v, t));
        sent = { v, t };
    }

    if (list.isEmpty())
        return;

    juce::var message = our360::protocol::makeMessage ("params");
    our360::protocol::set (message, "params", list);
    send (message);
}
