#include "TrackOrder.h"

namespace
{
    constexpr int maxTracks = 1024;
}

bool TrackOrder::merge(const juce::StringArray& visibleNames, bool atStart)
{
    // The window, without empty channels and duplicates (Mackie names are the keys).
    juce::StringArray window;

    for (const auto& name : visibleNames)
        if (name.trim().isNotEmpty())
            window.addIfNotAlreadyThere(name);

    if (window.isEmpty())
        return false;

    // Where the window lies in the remembered list: between its first and last known name.
    int first = -1, last = -1;

    for (const auto& name : window)
    {
        const int index = names.indexOf(name);

        if (index >= 0)
        {
            first = first < 0 ? index : juce::jmin(first, index);
            last = juce::jmax(last, index);
        }
    }

    juce::StringArray merged;

    if (atStart)
    {
        // Everything before the window is gone; after it, what is not visible now.
        merged = window;

        if (last >= 0)
            for (int i = last + 1; i < names.size(); ++i)
                if (!window.contains(names[i]))
                    merged.add(names[i]);
    }
    else if (first < 0)
    {
        // Nothing known in view: put the window after what is known.
        merged = names;

        for (const auto& name : window)
            merged.addIfNotAlreadyThere(name);
    }
    else
    {
        // Known names before the window stay in front; the ones between the window's
        // known names were deleted or renamed; the rest follow.
        // New names in front of the first known one go just before it.
        for (int i = 0; i < first; ++i)
            if (!window.contains(names[i]))
                merged.add(names[i]);

        merged.addArray(window);

        for (int i = last + 1; i < names.size(); ++i)
            if (!window.contains(names[i]))
                merged.add(names[i]);
    }

    while (merged.size() > maxTracks)
        merged.remove(merged.size() - 1);

    if (merged == names)
        return false;

    names = merged;
    return true;
}

juce::String TrackOrder::toString() const
{
    juce::Array<juce::var> list;

    for (const auto& name : names)
        list.add(name);

    return juce::JSON::toString(juce::var(list), true);
}

void TrackOrder::fromString(const juce::String& text)
{
    names.clear();

    const auto parsed = juce::JSON::parse(text);   // keep it alive while reading the array

    if (const auto* list = parsed.getArray())
        for (const auto& name : *list)
            names.addIfNotAlreadyThere(name.toString());
}
