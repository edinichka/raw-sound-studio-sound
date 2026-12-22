#pragma once

// Own channel strip EQ - a model of the SSL Native Channelstrip v6 EQ section
// (HPF, LPF, LF, LMF, HMF, HF; E and G styles), fitted to our own measurements.
//
// Every section is an RBJ ("Audio EQ Cookbook") biquad; the knob laws are 11-knot
// tables (OwnStripEqTables.h). Against the measured v6 at 48 kHz the magnitude
// matches to 0.001 dB median, 0.06 dB worst case (20 Hz .. 20 kHz).
//
// Pure C++ (no JUCE). Knob values are normalized 0..1 exactly like the v6 VST3
// parameters, so the hub/controller mapping stays the same.

#include <array>
#include <vector>

namespace our360::dsp
{
    // Normalized knob positions (0..1), as the VST3 parameters of SSL v6.
    struct EqKnobs
    {
        bool eqIn = true;        // eq.in (the filters stay active when the EQ is out, as in v6)
        bool eStyle = true;      // eq.style: true = E style, false = G style

        float hpFreq = 0.0f;     // 0 = Out
        float lpFreq = 0.0f;     // 0 = Out

        float lfGain = 0.5f;     // 0.5 = 0 dB
        float lfFreq = 0.5f;
        bool lfBell = false;

        float lmfGain = 0.5f;
        float lmfFreq = 0.5f;
        float lmfQ = 0.5f;       // 0 = Q 2.5 (narrow) .. 1 = Q 0.5 (wide), as the v6 knob

        float hmfGain = 0.5f;
        float hmfFreq = 0.5f;
        float hmfQ = 0.5f;

        float hfGain = 0.5f;
        float hfFreq = 0.5f;
        bool hfBell = false;

        bool operator== (const EqKnobs&) const = default;
    };

    // Biquad coefficients normalized to a0 = 1.
    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        bool active = false;
    };

    class OwnStripEq
    {
    public:
        // Fixed section slots.
        enum Slot { hp1, hp2, lp, lf, lmf, hmf, hf, numSlots };

        using Sections = std::array<Biquad, numSlots>;

        // Physical parameters a knob setting produces (for UI / tests).
        struct Band
        {
            double frequency = 0.0;   // Hz
            double gainDb = 0.0;
            double q = 0.0;           // RBJ Q
        };

        void prepare (double sampleRate, int numChannels);
        void reset();

        // Audio thread. Continuous knobs glide to the new values (smoothingMs),
        // switches change at once.
        void setKnobs (const EqKnobs& knobs);
        void setSmoothingMs (double ms) { smoothingMs = ms; }

        void process (float* const* channels, int numChannels, int numSamples);

        // Response of the target setting (for drawing the curve).
        double getMagnitudeDb (double frequencyHz) const;

        // Pure functions of a knob setting.
        static Sections design (const EqKnobs&, double sampleRate);
        static double magnitudeDb (const Sections&, double frequencyHz, double sampleRate);

        static Band lfBand (const EqKnobs&, double sampleRate);
        static Band lmfBand (const EqKnobs&, double sampleRate);
        static Band hmfBand (const EqKnobs&, double sampleRate);
        static Band hfBand (const EqKnobs&, double sampleRate);
        static double hpFrequency (const EqKnobs&, double sampleRate);   // 0 when Out
        static double lpFrequency (const EqKnobs&, double sampleRate);   // 0 when Out

    private:
        void updateCoefficients();
        static bool continuousEqual (const EqKnobs&, const EqKnobs&);

        double sampleRate = 48000.0;
        double smoothingMs = 20.0;

        EqKnobs target, current;
        Sections sections {};

        // Transposed direct form II state, per channel and slot.
        std::vector<std::array<std::array<double, 2>, numSlots>> state;

        static constexpr int subBlock = 32;   // coefficient update interval while gliding
    };
}
