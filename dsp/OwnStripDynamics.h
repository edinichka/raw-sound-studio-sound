#pragma once

// Own channel strip dynamics - a model of the SSL Native Channelstrip v6 compressor
// and gate/expander, fitted to our own measurements of it.
//
// Compressor: RMS (soft knee curve phi) or Peak (hard knee) detector, ratio 1..inf,
// auto makeup, attack 30 ms / Fast 3 ms, release 0.1..4 s.
// Gate/expander: hysteresis gate or 0.86 dB/dB expander, Range, Hold, Release, Fast attack.
//
// Pure C++ (no JUCE). Knob values are normalized 0..1 exactly like the v6 VST3
// parameters (logical IDs comp.*, gate.*, dyn.*), so the hub/controller mapping stays the same.
//
// Not measured yet (assumed): stereo linking (detectors take the louder channel),
// compressor and gate both listening to the section input (parallel side chains),
// sample rates other than 48 kHz (time constants are kept in seconds).

#include <vector>

namespace our360::dsp
{
    // Normalized knob positions (0..1), as the VST3 parameters of SSL v6.
    struct DynKnobs
    {
        bool dynIn = true;          // dyn.in
        bool preEq = false;         // dyn.pre_eq - routing, handled by the strip that owns EQ + dynamics

        float compRatio = 0.0f;     // comp.ratio: 0 = 1:1 (compressor off) .. 1 = inf
        float compThreshold = 0.0f; // comp.threshold: 0 = +10 dB .. 1 = -20 dB (display)
        float compRelease = 0.0f;   // comp.release
        bool compFastAttack = false;
        bool compPeak = false;      // false = RMS

        float gateRange = 0.0f;     // gate.range: 0 = no attenuation (gate off)
        float gateThreshold = 0.0f; // gate.threshold: 0 = -30 dB .. 1 = +10 dB (display)
        float gateHold = 0.0f;      // gate.hold
        float gateRelease = 0.0f;   // gate.release
        bool gateExpander = false;  // gate.expand: false = Gate, true = Expander
        bool gateFastAttack = false;

        bool operator== (const DynKnobs&) const = default;
    };

    class OwnStripDynamics
    {
    public:
        // Physical values a knob setting produces (for UI / tests).
        struct Physical
        {
            double compThresholdDbfs = 0.0;   // sine peak level where compression starts
            double compSlope = 0.0;           // 1 - 1/ratio
            double compMakeupDb = 0.0;
            double compReleaseS = 0.1;
            double gateOpenDbfs = 0.0;        // sine peak level where the gate opens
            double gateRangeDb = 0.0;         // attenuation when closed
            double gateHoldS = 0.0;
            double gateReleaseS = 0.1;
        };

        static Physical toPhysical (const DynKnobs& knobs);

        void prepare (double sampleRate, int maxChannels);
        void reset();

        // Audio thread. Threshold / ratio / range glide to the new values (smoothingMs);
        // switches and time knobs change at once.
        void setKnobs (const DynKnobs& knobs);
        void setSmoothingMs (double ms) { smoothingMs = ms; }

        // In place. All channels get the same gain (linked).
        void process (float* const* channels, int numChannels, int numSamples);

        // Last gains of the block (dB, <= 0) for meters.
        float getCompGainReductionDb() const noexcept { return lastCompGrDb; }
        float getGateGainDb() const noexcept { return lastGateDb; }

        // Static curve of the compressor for drawing: output level gain (dB, incl. makeup)
        // of a steady sine with the given peak level.
        double getCompStaticGainDb (double sinePeakDbfs) const;

    private:
        static double interp11 (const double* table, double n);
        static double phiAt (double x);
        double onePoleCoef (double seconds) const;

        void updateTimeConstants();

        double fs = 48000.0;
        double smoothingMs = 20.0;
        DynKnobs knobs;
        bool needsReset = true;

        // Smoothed continuous parameters (current) and their targets.
        struct Smoothed { double thr = 0, slope = 0, makeupDb = 0, gateOpen = 0, gateFloor = 1; };
        Smoothed cur, tgt;
        double smoothCoef = 0.0;

        // Compressor state / coefficients.
        double compDet = 0.0, compGain = 1.0;
        double detAtt = 0.0, detRel = 0.0, detK = 0.0;
        double gainAtt = 0.0, gainRel = 0.0, peakRelDbPerSample = 0.0;

        // Gate state / coefficients.
        // Running max of |x| over the detector window: monotonic deque in a ring.
        std::vector<float> dqVal;
        std::vector<long long> dqPos;
        int winLen = 1, dqCap = 2, dqHead = 0, dqTail = 0;
        long long sampleCounter = 0;
        double gateDet = 0.0, gateGain = 1.0, gateDecay = 0.0, gateDetAtt = 1.0;
        double gateAtt = 0.0, gateRel = 0.0, expanderAim = 1.0;
        bool gateOpen = false;
        int holdSamples = 0, holdCounter = 0;

        float lastCompGrDb = 0.0f, lastGateDb = 0.0f;
    };
}
