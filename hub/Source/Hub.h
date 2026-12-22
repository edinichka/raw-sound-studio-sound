#pragma once

#include <JuceHeader.h>
#include <array>
#include <map>
#include <memory>
#include <vector>

// What the hub knows about one connected Channel Link / Bus Link.
struct LinkState
{
    struct Value
    {
        float value = 0.0f;
        juce::String text;
    };

    juce::String id;
    juce::String kind;          // "channel" or "bus"
    juce::String name;          // track name from the DAW
    juce::String plugin;        // hosted SSL plug-in name ("" = not loaded)
    juce::Colour colour { 0xff808080 };
    juce::String group;         // StereoLink group ("" = none)
    juce::String bus;           // channel: name of the bus it is shown with in the hub ("" = none)
    std::map<juce::String, Value> params;

    std::array<float, 2> peak { 0.0f, 0.0f };   // latest levels, linear
    std::array<float, 2> rms { 0.0f, 0.0f };
    std::array<float, 2> gr { 0.0f, 0.0f };     // dB <= 0: Our360 Strip comp / gate, Our360 Bus GR (both)
    bool hasGr = false;                         // the plug-in reports gain reduction (our own ones)

    // What the DAW itself reports to the plug-in (Studio One: PreSonus extensions).
    struct Daw
    {
        bool valid = false;
        juce::String name;                      // full track name
        int index = -1;                         // Studio One's channel index, from 0
        int type = -1;                          // 0 track, 1 bus, 2 FX, ...
        juce::Colour colour;
        bool hasColour = false;
        double volume = -1.0;                   // fader gain factor, < 0 = unknown
        double pan = -1.0;                      // 0 L, 0.5 C, 1 R; < 0 = unknown
        bool mute = false;
        bool selected = false;
    } daw;
};

// The Our360 hub core: a localhost server that every Channel Link and
// Bus Link connects to (see Our360Protocol.h). Message thread API.
class Hub : private juce::AsyncUpdater
{
public:
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void linksChanged() = 0;      // connected, disconnected, renamed
        virtual void parametersChanged(const juce::String& linkId,
                                       const juce::StringArray& logicalIds) = 0;
        virtual void levelsChanged(const juce::String& linkId) = 0;
    };

    Hub();
    ~Hub() override;

    bool start();                             // false: port taken (hub running twice?)
    bool isListening() const noexcept { return listening; }

    // Valid until the next linksChanged().
    std::vector<const LinkState*> getLinks(const juce::String& kind) const;
    const LinkState* findLink(const juce::String& linkId) const;

    void setParameter(const juce::String& linkId, const juce::String& logicalId, float value);

    // Manual link: tells that Channel Link which Studio One track it is on.
    void assignTrackName(const juce::String& linkId, const juce::String& trackName);

    // StereoLink: links in the same group get the same SSL values (all but phase).
    void setStereoGroup(const juce::String& linkId, const juce::String& group);

    // Channel -> bus for the hub's layout; the plug-in keeps it in the project.
    void assignBus(const juce::String& linkId, const juce::String& busName);
    void copyParameters(const juce::String& fromLinkId, const juce::String& toLinkId);

    void addListener(Listener* listener)    { listeners.add(listener); }
    void removeListener(Listener* listener) { listeners.remove(listener); }

private:
    class Connection;
    class Server;

    void sendTo(const juce::String& linkId, const juce::var& message);
    void sendSet(const juce::String& linkId, const juce::String& logicalId, float value);

    // StereoLink: repeat a change on the other members of the link's group.
    void propagateToGroup(const LinkState& source, const juce::String& logicalId, float value);
    static bool isStereoLinked(const juce::String& logicalId);

    // Echo guard: while values are sent to a link, its own reports of the same
    // parameter are not propagated back (they lag and would make knobs jitter).
    std::map<juce::String, std::map<juce::String, juce::uint32>> echoUntil;   // link -> param -> ms
    bool isEcho(const juce::String& linkId, const juce::String& logicalId) const;
    void markSent(const juce::String& linkId, const juce::String& logicalId);
    void handleMessage(Connection& connection, const juce::var& message);
    void handleConnectionLost(Connection& connection);
    void handleAsyncUpdate() override;       // deletes lost connections

    mutable juce::CriticalSection connectionsLock;   // server thread adds connections
    std::vector<std::unique_ptr<Connection>> connections;

    std::unique_ptr<Server> server;
    bool listening = false;

    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Hub)
};
