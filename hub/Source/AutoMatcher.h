#pragma once

#include <JuceHeader.h>
#include <deque>
#include <map>
#include <vector>

// Finds which Studio One track a plug-in sits on without any name from the DAW:
// while audio plays, the plug-in's own level (before the fader) and the channel
// meters Studio One sends over Mackie Control (after the fader) move together.
//
// The fader only shifts the meter in dB, so what is compared are the hits (sudden
// rises of the level: drum hits, notes, words) - they must happen at the same
// moments - and the correlation of the dB levels.
//
// Feed it ~30 times a second; it proposes a link -> Mackie channel when the match
// is clear (most hits together, well ahead of every other channel, and stable).
class AutoMatcher
{
public:
    struct Proposal
    {
        juce::String linkId;
        int channel = -1;      // Mackie channel index (unit * 8 + strip)
        float score = 0.0f;   // 0..1
    };

    // One tick. linkPeaks: link id -> its peak level since the last tick (linear);
    // only links that need a name are given. channelMeters: dB of each visible Mackie
    // channel (-60..0), the ones already taken by named links set to NaN.
    // strict: links that had a name before need a surer match (fewer false renames).
    void tick(const std::map<juce::String, float>& linkPeaks,
              const std::map<juce::String, bool>& strict,
              const std::vector<float>& channelMeters);

    // Call when the Mackie bank changed: channel histories no longer belong together.
    void resetChannels();

    // Proposals ready since the last call.
    std::vector<Proposal> takeProposals();

    // Debug: the best score of a link in the last evaluation (0 if none).
    float lastScore(const juce::String& linkId) const;

private:
    static constexpr int historyLength = 240;    // 8 s at 30 Hz
    static constexpr int minimumLength = 120;    // 4 s
    static constexpr int evaluateEvery = 15;     // twice a second

    struct LinkHistory
    {
        std::deque<float> db;
        float shown = -60.0f;                    // peak with Mackie-like fall
        juce::String candidate;                  // "channel:n" seen last evaluation
        int stableCount = 0;
        float lastScore = 0.0f;
        float lastSecond = 0.0f;
    };

    void evaluate(const std::map<juce::String, bool>& strict);
    // How well channel meter b follows plug-in level a (a little later, any fader).
    struct Fit
    {
        float hits = 0.0f;          // share of hits (sudden rises) both have together
        float correlation = 0.0f;   // of the dB levels, at the same delay
        float score = 0.0f;         // both together, 0..1
    };

    static Fit fit(const std::deque<float>& a, const std::deque<float>& b);

    std::map<juce::String, LinkHistory> links;
    std::vector<std::deque<float>> channels;
    std::vector<bool> channelTaken;
    int ticks = 0;
    std::vector<Proposal> proposals;
};
