#include "AutoMatcher.h"
#include <cmath>

namespace
{
    constexpr float floorDb = -60.0f;
    constexpr float fallPerTick = 0.7f;        // as MackieControl::decayMeters(), ~21 dB/s
    constexpr int maxLag = 6;                  // Studio One's meters up to 200 ms behind
    constexpr float onsetRiseDb = 6.0f;        // a hit: the level jumps this much ...
    constexpr int onsetTicks = 3;              // ... within 100 ms
    constexpr int minimumOnsets = 4;

    // Decision. Score (0..1): mean of the share of hits seen on both sides at the
    // same time and the correlation of the dB levels.
    constexpr float minimumScore = 0.70f;
    constexpr float strictScore = 0.72f;       // a link that had a name: renamed track
    constexpr float minimumLead = 0.15f;       // ahead of the second best channel
    constexpr int stableNeeded = 3;            // evaluations in a row (~1.5 s)
    constexpr int strictStableNeeded = 6;      // ~3 s

    // How much the level rose into tick i (from the lowest of the ticks before).
    float riseAt(const std::deque<float>& s, size_t offset, int i)
    {
        if (i < onsetTicks)
            return 0.0f;

        const float now = s[offset + (size_t)i];
        float before = now;

        for (int k = 1; k <= onsetTicks; ++k)
            before = juce::jmin(before, s[offset + (size_t)(i - k)]);

        return now - before;
    }

    // Share of one side's hits where the other side rose too (at least half as much,
    // within a tick): steps of the meter and compression in the plug-in change how
    // big a rise looks, not when it happens.
    int hitsFollowed(const std::vector<int>& hits, const std::deque<float>& other, size_t offset, int n)
    {
        int followed = 0;

        for (int hit : hits)
        {
            float rise = 0.0f;

            for (int i = juce::jmax(0, hit - 1); i <= juce::jmin(n - 1, hit + 1); ++i)
                rise = juce::jmax(rise, riseAt(other, offset, i));

            if (rise >= onsetRiseDb * 0.5f)
                ++followed;
        }

        return followed;
    }

    // Ticks where a hit starts (the level jumps up), newest n values.
    std::vector<int> onsets(const std::deque<float>& s, size_t offset, size_t n)
    {
        std::vector<int> result;
        int last = -100;

        for (size_t i = (size_t)onsetTicks; i < n; ++i)
        {
            const float now = s[offset + i];
            float before = now;

            for (int k = 1; k <= onsetTicks; ++k)
                before = juce::jmin(before, s[offset + i - (size_t)k]);

            if (now > floorDb + 10.0f && now - before >= onsetRiseDb && (int)i - last > onsetTicks)
            {
                result.push_back((int)i);
                last = (int)i;
            }
        }

        return result;
    }
}

void AutoMatcher::resetChannels()
{
    for (auto& channel : channels)
        channel.clear();

    for (auto& [id, link] : links)
    {
        link.candidate.clear();
        link.stableCount = 0;
    }
}

void AutoMatcher::tick(const std::map<juce::String, float>& linkPeaks,
                       const std::map<juce::String, bool>& strict,
                       const std::vector<float>& channelMeters)
{
    // Links that no longer need a name are forgotten.
    for (auto it = links.begin(); it != links.end();)
        it = linkPeaks.count(it->first) == 0 ? links.erase(it) : std::next(it);

    for (const auto& [id, peak] : linkPeaks)
    {
        auto& link = links[id];
        const float db = juce::jlimit(floorDb, 0.0f, juce::Decibels::gainToDecibels(peak, floorDb));

        // Same ballistics as the Mackie meters: instant rise, steady fall.
        link.shown = db >= link.shown ? db : juce::jmax(db, link.shown - fallPerTick);
        link.db.push_back(link.shown);

        while ((int)link.db.size() > historyLength)
            link.db.pop_front();
    }

    if (channels.size() != channelMeters.size())
    {
        channels.assign(channelMeters.size(), {});
        resetChannels();
    }

    channelTaken.assign(channelMeters.size(), false);

    for (size_t c = 0; c < channelMeters.size(); ++c)
    {
        const float meter = channelMeters[c];
        channelTaken[c] = std::isnan(meter);
        channels[c].push_back(std::isnan(meter) ? floorDb : juce::jlimit(floorDb, 0.0f, meter));

        while ((int)channels[c].size() > historyLength)
            channels[c].pop_front();
    }

    if (++ticks % evaluateEvery == 0)
        evaluate(strict);
}

AutoMatcher::Fit AutoMatcher::fit(const std::deque<float>& a, const std::deque<float>& b)
{
    // Hits (sudden rises) of the plug-in's level and of the channel meter must happen
    // together; the fader only moves the meter up or down, the hits stay. Studio One's
    // meters come a little later: the best delay 0..maxLag ticks is used.
    Fit result;
    const int total = (int)juce::jmin(a.size(), b.size()) - maxLag;

    if (total < minimumLength)
        return result;

    const size_t n = (size_t)total;
    const auto hitsB = onsets(b, b.size() - n, n);

    if ((int)hitsB.size() < minimumOnsets)
        return result;

    for (int lag = 0; lag <= maxLag; ++lag)
    {
        const size_t offsetA = a.size() - n - (size_t)lag;   // a, lag ticks earlier
        const auto hitsA = onsets(a, offsetA, n);

        if ((int)hitsA.size() < minimumOnsets)
            continue;

        const size_t offsetB = b.size() - n;
        const int together = hitsFollowed(hitsA, b, offsetB, (int)n) + hitsFollowed(hitsB, a, offsetA, (int)n);
        const float score = (float)together / (float)(hitsA.size() + hitsB.size());

        if (score <= result.hits)
            continue;

        // The levels must also follow each other (not just share a beat).
        double meanA = 0.0, meanB = 0.0;

        for (size_t i = 0; i < n; ++i)
        {
            meanA += a[offsetA + i];
            meanB += b[offsetB + i];
        }

        meanA /= (double)n;
        meanB /= (double)n;
        double ab = 0.0, aa = 0.0, bb = 0.0;

        for (size_t i = 0; i < n; ++i)
        {
            const double x = a[offsetA + i] - meanA, y = b[offsetB + i] - meanB;
            ab += x * y;
            aa += x * x;
            bb += y * y;
        }

        result.hits = score;
        result.correlation = aa > 0.0 && bb > 0.0 ? (float)(ab / std::sqrt(aa * bb)) : 0.0f;
    }

    result.score = 0.5f * (result.hits + juce::jmax(0.0f, result.correlation));
    return result;
}

void AutoMatcher::evaluate(const std::map<juce::String, bool>& strict)
{
    // How well every link explains every free channel.
    std::map<juce::String, std::vector<Fit>> fits;

    for (auto& [id, link] : links)
    {
        auto& row = fits[id];
        row.assign(channels.size(), {});

        for (size_t c = 0; c < channels.size(); ++c)
            if (!channelTaken[c])
                row[c] = fit(link.db, channels[c]);
    }

    for (auto& [id, link] : links)
    {
        const auto& row = fits[id];
        int best = -1;
        float bestScore = 0.0f, second = 0.0f;

        for (size_t c = 0; c < row.size(); ++c)
        {
            if (row[c].score > bestScore)
            {
                second = bestScore;
                bestScore = row[c].score;
                best = (int)c;
            }
            else if (row[c].score > second)
            {
                second = row[c].score;
            }
        }

        const auto strictIt = strict.find(id);
        const bool isStrict = strictIt != strict.end() && strictIt->second;

        bool clear = best >= 0
                  && bestScore >= (isStrict ? strictScore : minimumScore)
                  && bestScore - second >= minimumLead;

        // The channel must also prefer this link clearly over every other link
        // (two plug-ins on copies of the same audio stay unnamed).
        if (clear)
            for (const auto& [otherId, otherRow] : fits)
                if (otherId != id && otherRow[(size_t)best].score > bestScore - minimumLead)
                    clear = false;

        link.lastScore = bestScore;
        link.lastSecond = second;

        const auto candidate = clear ? juce::String(best) : juce::String();

        if (candidate.isNotEmpty() && candidate == link.candidate)
            ++link.stableCount;
        else
            link.stableCount = candidate.isNotEmpty() ? 1 : 0;

        link.candidate = candidate;

        if (link.stableCount >= (isStrict ? strictStableNeeded : stableNeeded))
        {
            proposals.push_back({ id, best, bestScore });
            link.stableCount = 0;
            link.candidate.clear();
        }
    }
}

std::vector<AutoMatcher::Proposal> AutoMatcher::takeProposals()
{
    auto result = std::move(proposals);
    proposals.clear();
    return result;
}

float AutoMatcher::lastScore(const juce::String& linkId) const
{
    const auto it = links.find(linkId);
    return it != links.end() ? it->second.lastScore : 0.0f;
}
