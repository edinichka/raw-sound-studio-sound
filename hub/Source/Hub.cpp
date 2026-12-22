#include "Hub.h"
#include "Our360Protocol.h"

namespace
{
    // "daw" from RSR Strip / Bus (DawTrackContext::Info::toVar()).
    LinkState::Daw readDaw(const juce::var& v)
    {
        LinkState::Daw daw;

        if (!v.isObject())
            return daw;

        daw.valid = true;
        daw.name = v["name"].toString();
        daw.index = (int)v.getProperty("index", -1);
        daw.type = (int)v.getProperty("type", -1);
        const auto colour = v["colour"].toString();
        daw.hasColour = colour.isNotEmpty();
        daw.colour = daw.hasColour ? juce::Colour::fromString(colour) : juce::Colour();
        daw.volume = (double)v.getProperty("volume", -1.0);
        daw.pan = (double)v.getProperty("pan", -1.0);
        daw.mute = (bool)v.getProperty("mute", false);
        daw.selected = (bool)v.getProperty("selected", false);
        return daw;
    }
}

// ============================================================
// CONNECTION: one per Channel Link / Bus Link
// ============================================================

class Hub::Connection : public juce::InterprocessConnection
{
public:
    explicit Connection(Hub& owner)
        : juce::InterprocessConnection(true, our360::protocol::magic),   // callbacks on the message thread
          hub(owner)
    {
    }

    ~Connection() override
    {
        disconnect();
    }

    void connectionMade() override {}

    void connectionLost() override
    {
        hub.handleConnectionLost(*this);
    }

    void messageReceived(const juce::MemoryBlock& data) override
    {
        hub.handleMessage(*this, our360::protocol::decode(data));
    }

    Hub& hub;
    LinkState state;
    bool registered = false;   // "hello" received
    bool lost = false;
};

// ============================================================
// SERVER
// ============================================================

class Hub::Server : public juce::InterprocessConnectionServer
{
public:
    explicit Server(Hub& owner) : hub(owner) {}

    ~Server() override
    {
        stop();
    }

private:
    // Called on the server's thread.
    juce::InterprocessConnection* createConnectionObject() override
    {
        auto connection = std::make_unique<Connection>(hub);
        auto* raw = connection.get();

        const juce::ScopedLock lock(hub.connectionsLock);
        hub.connections.push_back(std::move(connection));
        return raw;
    }

    Hub& hub;
};

// ============================================================
// HUB
// ============================================================

Hub::Hub() = default;

Hub::~Hub()
{
    cancelPendingUpdate();

    // Stop accepting first, then close every link.
    server.reset();

    std::vector<std::unique_ptr<Connection>> closing;

    {
        const juce::ScopedLock lock(connectionsLock);
        closing.swap(connections);
    }

    closing.clear();
}

bool Hub::start()
{
    server = std::make_unique<Server>(*this);

    // localhost only: nothing outside this computer can connect.
    listening = server->beginWaitingForSocket(our360::protocol::port, "127.0.0.1");

    if (!listening)
        server.reset();

    return listening;
}

std::vector<const LinkState*> Hub::getLinks(const juce::String& kind) const
{
    std::vector<const LinkState*> result;

    const juce::ScopedLock lock(connectionsLock);

    for (const auto& connection : connections)
    {
        if (connection->registered && !connection->lost && connection->state.kind == kind)
            result.push_back(&connection->state);
    }

    return result;
}

const LinkState* Hub::findLink(const juce::String& linkId) const
{
    const juce::ScopedLock lock(connectionsLock);

    for (const auto& connection : connections)
    {
        if (connection->registered && !connection->lost && connection->state.id == linkId)
            return &connection->state;
    }

    return nullptr;
}

void Hub::sendSet(const juce::String& linkId, const juce::String& logicalId, float value)
{
    juce::var message = our360::protocol::makeMessage("set");
    our360::protocol::set(message, "p", logicalId);
    our360::protocol::set(message, "v", juce::jlimit(0.0f, 1.0f, value));
    sendTo(linkId, message);
}

void Hub::setParameter(const juce::String& linkId, const juce::String& logicalId, float value)
{
    // Changed in the hub (or by the controller): this link and its group.
    markSent(linkId, logicalId);
    sendSet(linkId, logicalId, value);

    if (const auto* source = findLink(linkId))
        propagateToGroup(*source, logicalId, value);
}

// ============================================================
// STEREOLINK
// ============================================================

bool Hub::isStereoLinked(const juce::String& logicalId)
{
    return logicalId != "global.phase";   // polarity often differs within a stereo pair
}

bool Hub::isEcho(const juce::String& linkId, const juce::String& logicalId) const
{
    const auto link = echoUntil.find(linkId);

    if (link == echoUntil.end())
        return false;

    const auto param = link->second.find(logicalId);
    return param != link->second.end() && juce::Time::getMillisecondCounter() < param->second;
}

void Hub::markSent(const juce::String& linkId, const juce::String& logicalId)
{
    echoUntil[linkId][logicalId] = juce::Time::getMillisecondCounter() + 400;
}

void Hub::propagateToGroup(const LinkState& source, const juce::String& logicalId, float value)
{
    if (source.group.isEmpty() || !isStereoLinked(logicalId))
        return;

    for (const auto* member : getLinks(source.kind))
    {
        if (member->id == source.id || member->group != source.group)
            continue;

        const auto it = member->params.find(logicalId);

        if (it != member->params.end() && std::abs(it->second.value - value) < 1.0e-5f)
            continue;   // already there

        markSent(member->id, logicalId);
        sendSet(member->id, logicalId, value);
    }
}

void Hub::setStereoGroup(const juce::String& linkId, const juce::String& group)
{
    // Take effect at once in the hub (live sync works even before the plug-in
    // confirms); the plug-in stores it in the project and reports it back.
    {
        const juce::ScopedLock lock(connectionsLock);

        for (const auto& connection : connections)
            if (connection->registered && connection->state.id == linkId)
                connection->state.group = group;
    }

    listeners.call([](Listener& l) { l.linksChanged(); });

    juce::var message = our360::protocol::makeMessage("group");
    our360::protocol::set(message, "group", group);
    sendTo(linkId, message);
}

void Hub::copyParameters(const juce::String& fromLinkId, const juce::String& toLinkId)
{
    const auto* from = findLink(fromLinkId);

    if (from == nullptr)
        return;

    for (const auto& [logicalId, value] : from->params)
    {
        if (!isStereoLinked(logicalId))
            continue;

        markSent(toLinkId, logicalId);
        sendSet(toLinkId, logicalId, value.value);
    }
}

void Hub::assignTrackName(const juce::String& linkId, const juce::String& trackName)
{
    juce::var message = our360::protocol::makeMessage("assign");
    our360::protocol::set(message, "name", trackName);
    sendTo(linkId, message);
}

void Hub::assignBus(const juce::String& linkId, const juce::String& busName)
{
    juce::var message = our360::protocol::makeMessage("bus");
    our360::protocol::set(message, "name", busName);
    sendTo(linkId, message);
}

void Hub::sendTo(const juce::String& linkId, const juce::var& message)
{
    const auto data = our360::protocol::encode(message);

    const juce::ScopedLock lock(connectionsLock);

    for (const auto& connection : connections)
    {
        if (connection->registered && !connection->lost && connection->state.id == linkId)
        {
            connection->sendMessage(data);
            return;
        }
    }
}

void Hub::handleMessage(Connection& connection, const juce::var& message)
{
    auto& state = connection.state;
    const auto type = message["type"].toString();

    const auto readParams = [&state](const juce::var& list, juce::StringArray* changed)
    {
        if (const auto* array = list.getArray())
        {
            for (const auto& item : *array)
            {
                const auto logicalId = item["p"].toString();
                state.params[logicalId] = { (float)item["v"], item["t"].toString() };

                if (changed != nullptr)
                    changed->add(logicalId);
            }
        }
    };

    if (type == "hello")
    {
        state.id = message["id"].toString();
        state.kind = message["kind"].toString();
        state.name = message["name"].toString();
        state.plugin = message["plugin"].toString();
        state.colour = juce::Colour::fromString(message["colour"].toString());
        state.group = message["group"].toString();
        state.daw = readDaw(message["daw"]);
        state.bus = message["bus"].toString();
        state.params.clear();
        readParams(message["params"], nullptr);

        connection.registered = true;
        listeners.call([](Listener& l) { l.linksChanged(); });
    }
    else if (!connection.registered)
    {
        return;   // everything else needs "hello" first
    }
    else if (type == "track")
    {
        const auto before = state;
        state.name = message["name"].toString();
        state.colour = juce::Colour::fromString(message["colour"].toString());

        if (message.hasProperty("group"))   // older Channel Link builds do not send it
            state.group = message["group"].toString();

        state.daw = readDaw(message["daw"]);
        state.bus = message["bus"].toString();

        // Only the fader / mute moved (often, while a fader is pulled): no rebuild.
        const auto& d0 = before.daw;
        const auto& d1 = state.daw;
        const bool onlyLevel = before.name == state.name && before.group == state.group && before.bus == state.bus
                            && d0.valid == d1.valid && d0.name == d1.name && d0.index == d1.index
                            && d0.type == d1.type && d0.colour == d1.colour && d0.selected == d1.selected;

        const auto id = state.id;

        if (onlyLevel)
            listeners.call([&](Listener& l) { l.levelsChanged(id); });
        else
            listeners.call([](Listener& l) { l.linksChanged(); });
    }
    else if (type == "params")
    {
        juce::StringArray changed;
        readParams(message["params"], &changed);

        // StereoLink: a change made on this channel (SSL GUI, automation,
        // the plug-in panel...) goes to its group. Values the hub itself just
        // sent here are echoes and are not sent back.
        for (const auto& logicalId : changed)
        {
            if (!isEcho(state.id, logicalId))
                propagateToGroup(state, logicalId, state.params[logicalId].value);
        }

        const auto id = state.id;
        listeners.call([&](Listener& l) { l.parametersChanged(id, changed); });
    }
    else if (type == "levels")
    {
        const auto peak = message["peak"];
        const auto rms = message["rms"];
        const auto gr = message["gr"];
        state.hasGr = gr.isArray();

        for (int side = 0; side < 2; ++side)
        {
            state.peak[(size_t)side] = (float)peak[side];
            state.rms[(size_t)side] = (float)rms[side];

            if (state.hasGr)
                state.gr[(size_t)side] = (float)gr[side];
        }

        const auto id = state.id;
        listeners.call([&](Listener& l) { l.levelsChanged(id); });
    }
}

void Hub::handleConnectionLost(Connection& connection)
{
    const bool wasRegistered = connection.registered;
    connection.lost = true;

    // Not deleted inside its own callback: removed on the next message loop.
    triggerAsyncUpdate();

    if (wasRegistered)
        listeners.call([](Listener& l) { l.linksChanged(); });
}

void Hub::handleAsyncUpdate()
{
    std::vector<std::unique_ptr<Connection>> removed;

    {
        const juce::ScopedLock lock(connectionsLock);

        for (auto it = connections.begin(); it != connections.end();)
        {
            if ((*it)->lost)
            {
                removed.push_back(std::move(*it));
                it = connections.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }

    removed.clear();   // outside the lock
}
