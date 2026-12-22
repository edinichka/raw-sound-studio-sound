#pragma once

// Own bus compressor - a model of SSL Native Bus Compressor v6, fitted to
// our own measurements of it.
//
// Feedback compressor: the detector takes the instantaneous level of the compressor's own
// output (before makeup, louder channel; the side-chain HPF filters the input ahead of the
// same gain), reads the
// gain-reduction curve of the ratio and smooths the reduction in dB with attack / release.
// Auto release: 25 % fast branch (attack knob, 20 ms release) + 75 % slow branch (1.04 s).
// Then makeup, and dry/wet mix.
//
// Pure C++ (no JUCE). Knob values are normalized 0..1 like the v6 VST3 parameters
// (logical IDs bus.*), so the hub / controller mapping stays the same.
//
// Not measured (assumed): stereo linking (louder channel), sample rates other than 48 kHz
// (time constants kept in seconds, HPF by bilinear transform).

namespace our360::dsp
{
    struct BusKnobs
    {
        float threshold = 1.0f;   // bus.threshold: 0 = -20 dB .. 1 = +20 dB (display)
        float makeup = 0.25f;     // bus.makeup: 0 = -5 dB .. 1 = +15 dB
        float attack = 0.8f;      // bus.attack: 0.1 / 0.3 / 1 / 3 / 10 / 30 ms at 0, 0.2 .. 1
        float release = 1.0f;     // bus.release: 0.1 / 0.3 / 0.6 / 1.2 s / Auto at 0, 0.25 .. 1
        float ratio = 0.0f;       // bus.ratio: 2 / 4 / 20 at 0, 0.5, 1
        bool compIn = true;       // bus.in
        float scHpf = 0.0f;       // bus.sc_hpf: 0 = Out, else 20 .. 185 Hz (display)
        float mix = 1.0f;         // bus.mix: 0 = dry .. 1 = wet
        bool mixLock = false;     // bus.mix_lock (no effect on the sound)
        bool bypass = false;      // bus.bypass

        bool operator== (const BusKnobs&) const = default;
    };

    class OwnBusComp
    {
    public:
        // Physical values of a knob setting (for UI / tests).
        struct Physical
        {
            double thresholdDisplay = 20.0;   // dB as SSL shows it
            double thresholdDbfs = 0.0;       // = display - 20 (sine peak at the knee)
            double makeupDb = 0.0;
            double attackS = 0.01;            // time constant of the model
            double releaseS = 0.057;          // time constant (non-Auto)
            bool autoRelease = true;
            int ratioIndex = 0;               // 0 = 2:1, 1 = 4:1, 2 = 20:1
            bool hpfOn = false;
            double hpfHz = 0.0;               // model corner frequency
            double mix = 1.0;
        };

        static Physical toPhysical (const BusKnobs& knobs);

        void prepare (double sampleRate, int maxChannels);
        void reset();

        // Audio thread. Threshold, makeup and mix glide (smoothingMs); the rest changes at once.
        void setKnobs (const BusKnobs& knobs);
        void setSmoothingMs (double ms) { smoothingMs = ms; }

        // In place; all channels get the same gain.
        void process (float* const* channels, int numChannels, int numSamples);

        // Deepest gain reduction of the last block (dB, <= 0), for the meter.
        float getGainReductionDb() const noexcept { return lastGrDb; }

        // Static curve for drawing: gain of a steady 1 kHz sine with the given peak level
        // (dB, including makeup and mix), attack 0.1 ms like the measured statics.
        double getStaticGainDb (double sinePeakDbfs) const;

    private:
        static double curve (int ratioIndex, double x);
        double coef (double seconds) const;
        void updateCoefficients();
        void updateHpf();

        double fs = 48000.0;
        double smoothingMs = 20.0;
        BusKnobs knobs;
        Physical phys;
        bool needsReset = true;

        // Glide of continuous controls.
        double curThr = 0.0, tgtThr = 0.0;
        double curMakeup = 0.0, tgtMakeup = 0.0;
        double curMix = 1.0, tgtMix = 1.0;
        double glide = 0.0;

        // Gain state (dB) and branches.
        double gr = 0.0, fast = 0.0, slow = 0.0;
        double ka = 0.0, kr = 0.0, kFastRel = 0.0, kSlowAtt = 0.0, kSlowRel = 0.0;

        // Side-chain HPF: one biquad (TDF-II) per detected channel.
        static constexpr int maxTracked = 8;   // HPF states; more channels than this are not detected
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double z1[maxTracked] {}, z2[maxTracked] {};
        double hpfFor = -1.0;

        float lastGrDb = 0.0f;
    };
}
