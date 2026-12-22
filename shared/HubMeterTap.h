#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include "OwnHubLink.h"

// Levels for the hub, separate from the editor's meters (each reader takes its own).
// Audio thread: addOutput() once per block, addGainReduction(). Message thread: take().
class HubMeterTap
{
public:
    void addOutput (const juce::AudioBuffer<float>& buffer, int numChannels, int numSamples)
    {
        for (int ch = 0; ch < juce::jmin (numChannels, 2); ++ch)
        {
            const float* x = buffer.getReadPointer (ch);
            float peak = 0.0f, sum = 0.0f;
            for (int i = 0; i < numSamples; ++i)
            {
                peak = juce::jmax (peak, std::abs (x[i]));
                sum += x[i] * x[i];
            }
            keepMax (peak_[(size_t) ch], peak);
            add (sumSquares[(size_t) ch], sum);
        }

        if (numChannels == 1)   // mono track: both sides
        {
            keepMax (peak_[1], peak_[0].load (std::memory_order_relaxed));
            sumSquares[1].store (sumSquares[0].load (std::memory_order_relaxed), std::memory_order_relaxed);
        }

        samples.fetch_add (numSamples, std::memory_order_relaxed);
    }

    void addGainReduction (int index, float db) { keepMin (gr[(size_t) index], db); }

    OwnHubLink::Levels take()
    {
        OwnHubLink::Levels l;
        const int n = samples.exchange (0);
        for (size_t ch = 0; ch < 2; ++ch)
        {
            l.peak[ch] = peak_[ch].exchange (0.0f);
            const float s = sumSquares[ch].exchange (0.0f);
            l.rms[ch] = n > 0 ? std::sqrt (s / (float) n) : 0.0f;
            l.gr[ch] = gr[ch].exchange (0.0f);
        }
        return l;
    }

private:
    static void keepMax (std::atomic<float>& a, float v)
    {
        float old = a.load (std::memory_order_relaxed);
        while (v > old && ! a.compare_exchange_weak (old, v, std::memory_order_relaxed)) {}
    }

    static void keepMin (std::atomic<float>& a, float v)
    {
        float old = a.load (std::memory_order_relaxed);
        while (v < old && ! a.compare_exchange_weak (old, v, std::memory_order_relaxed)) {}
    }

    static void add (std::atomic<float>& a, float v)
    {
        float old = a.load (std::memory_order_relaxed);
        while (! a.compare_exchange_weak (old, old + v, std::memory_order_relaxed)) {}
    }

    std::array<std::atomic<float>, 2> peak_ {}, sumSquares {}, gr {};
    std::atomic<int> samples { 0 };
};
