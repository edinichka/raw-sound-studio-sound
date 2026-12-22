#include "DawTrackContext.h"

#include "pluginterfaces/base/funknown.h"
#include "pluginterfaces/vst/vsttypes.h"
#include "pslextensions/ipslcontextinfo.h"
#include <cstring>

namespace
{
    bool sameIid (const Steinberg::TUID a, const Steinberg::TUID b)
    {
        return std::memcmp (a, b, sizeof (Steinberg::TUID)) == 0;
    }

    constexpr Steinberg::tresult ok = Steinberg::kResultOk;
}

// ============================================================ handler (IContextInfoHandler2)

// Lives as long as the DawTrackContext (the plug-in); the host's reference counting
// is honoured but does not delete it.
class DawTrackContext::Handler : public Presonus::IContextInfoHandler2
{
public:
    explicit Handler (DawTrackContext& o) : owner (o) {}
    virtual ~Handler() = default;

    Steinberg::tresult PLUGIN_API queryInterface (const Steinberg::TUID queried, void** obj) override
    {
        if (sameIid (queried, Steinberg::FUnknown_iid) || sameIid (queried, Presonus::IContextInfoHandler2_iid))
        {
            addRef();
            *obj = static_cast<Presonus::IContextInfoHandler2*> (this);
            return ok;
        }

        *obj = nullptr;
        return Steinberg::kNoInterface;
    }

    Steinberg::uint32 PLUGIN_API addRef() override  { return (Steinberg::uint32) ++references; }
    Steinberg::uint32 PLUGIN_API release() override { return (Steinberg::uint32) --references; }

    void PLUGIN_API notifyContextInfoChange (Steinberg::FIDString id) override
    {
        owner.refresh (id);
    }

private:
    DawTrackContext& owner;
    std::atomic<int> references { 1 };
};

// ============================================================ context

DawTrackContext::DawTrackContext()
    : handler (std::make_unique<Handler> (*this))
{
}

DawTrackContext::~DawTrackContext() = default;

int32_t DawTrackContext::queryIEditController (const Steinberg::TUID queried, void** obj)
{
    if (sameIid (queried, Presonus::IContextInfoHandler2_iid))
        return handler->queryInterface (queried, obj);

    *obj = nullptr;
    return -1;
}

void DawTrackContext::setIComponentHandler (Steinberg::FUnknown* h)
{
    componentHandler = h;
    refresh (""); // some hosts notify only later; ask now
}

DawTrackContext::Info DawTrackContext::get() const
{
    const juce::ScopedLock sl (lock);
    return info;
}

void DawTrackContext::refresh (const char* changedId)
{
    juce::ignoreUnused (changedId);

    if (componentHandler == nullptr)
        return;

    Presonus::IContextInfoProvider* provider = nullptr;

    if (componentHandler->queryInterface (Presonus::IContextInfoProvider_iid, (void**) &provider) != ok
        || provider == nullptr)
        return;

    Presonus::IContextInfoProvider2* provider2 = nullptr;

    if (componentHandler->queryInterface (Presonus::IContextInfoProvider2_iid, (void**) &provider2) != ok)
        provider2 = nullptr;

    Info next;
    {
        const juce::ScopedLock sl (lock);
        next = info;
    }

    Steinberg::Vst::TChar text[256] = {};

    if (provider->getContextInfoString (text, 255, Presonus::ContextInfo::kName) == ok)
    {
        next.name = juce::String (juce::CharPointer_UTF16 (reinterpret_cast<const juce::CharPointer_UTF16::CharType*> (text))).trim();
        next.valid = true;
    }

    Steinberg::int32 value = 0;

    if (provider->getContextInfoValue (value, Presonus::ContextInfo::kIndex) == ok)
        next.index = (int) value;

    if (provider->getContextInfoValue (value, Presonus::ContextInfo::kType) == ok)
        next.type = (int) value;

    if (provider->getContextInfoValue (value, Presonus::ContextInfo::kColor) == ok)
    {
        // int32 RGBA (PreSonus): red in the top byte.
        const auto v = (juce::uint32) value;
        next.colour = juce::Colour ((juce::uint8) (v >> 24), (juce::uint8) (v >> 16), (juce::uint8) (v >> 8), (juce::uint8) 255);
        next.hasColour = true;
    }

    if (provider->getContextInfoValue (value, Presonus::ContextInfo::kMute) == ok)
        next.mute = value != 0;

    if (provider->getContextInfoValue (value, Presonus::ContextInfo::kSelected) == ok)
        next.selected = value != 0;

    if (provider2 != nullptr)
    {
        double volume = 0.0;

        if (provider2->getContextInfoValue (volume, Presonus::ContextInfo::kVolume) == ok)
            next.volume = volume;

        double pan = 0.0;

        if (provider2->getContextInfoValue (pan, Presonus::ContextInfo::kPan) == ok)
            next.pan = pan;

        provider2->release();
    }

    provider->release();

    const juce::ScopedLock sl (lock);   // read by the hub link (message thread, 30 Hz)
    info = next;
}

juce::var DawTrackContext::Info::toVar() const
{
    auto* object = new juce::DynamicObject();
    object->setProperty ("name", name);
    object->setProperty ("index", index);
    object->setProperty ("type", type);
    object->setProperty ("colour", hasColour ? colour.toString() : juce::String());
    object->setProperty ("volume", volume);
    object->setProperty ("pan", pan);
    object->setProperty ("mute", mute);
    object->setProperty ("selected", selected);
    return juce::var (object);
}
