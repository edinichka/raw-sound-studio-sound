#pragma once

#include <JuceHeader.h>

// Studio One's track order as the hub has seen it through Mackie Control.
//
// The Mackie units show a window of up to 32 neighbouring tracks (LCD names). Every
// window the hub sees is merged into one remembered list: tracks keep their position
// even when they are out of view, new tracks are put where they appear, and tracks
// that vanished from between two visible neighbours (deleted / renamed) are dropped.
// After a scan through all banks (scan()), the list is Studio One's full order and
// the index is the track number.
class TrackOrder
{
public:
    // Visible names, left to right ("" = empty channel; ignored).
    // atStart: the window starts at Studio One's first track.
    // Returns true if the list changed.
    bool merge(const juce::StringArray& visibleNames, bool atStart);

    int indexOf(const juce::String& name) const { return names.indexOf(name); }
    bool contains(const juce::String& name) const { return names.contains(name); }
    const juce::StringArray& getNames() const noexcept { return names; }

    void clear() { names.clear(); }

    juce::String toString() const;                 // for the settings file
    void fromString(const juce::String& text);

private:
    juce::StringArray names;
};
