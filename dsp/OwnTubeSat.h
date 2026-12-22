#pragma once

// Own "tube" saturation - an extra of Our360 (not part of the SSL models).
//
// Triode-like asymmetric soft clipper: y = (tanh(g*x + b) - tanh(b)) / (g * (1 - tanh(b)^2)),
// g = 0.05 * drive gain (0..30 dB): at drive 0 a -18 dBFS sine gets ~0.1 % (2nd harmonic),
// at full drive and 0 dBFS ~20 %.
// Unity gain for small signals, so DRIVE changes the character, not the level; the bias b
// makes the curve asymmetric -> mostly 2nd harmonic (warm), 3rd and higher grow with level.
// A DC blocker removes the offset the asymmetry creates.
//
// Run processShaper() at an oversampled rate (the plug-in uses 4x) to keep aliasing low,
// then removeDc() at the base rate. Pure C++ (no JUCE).

namespace our360::dsp
{
    class OwnTubeSat
    {
    public:
        static constexpr int maxChannels = 8;
        static constexpr double maxDriveDb = 30.0;

        // shaperRate: rate of processShaper(); baseRate: rate of removeDc().
        void prepare (double shaperRate, double baseRate);
        void reset();

        // drive: normalized 0..1 = 0..30 dB into the curve (glides over 20 ms).
        void setDrive (float normalizedDrive);
        static double driveDb (float normalizedDrive) { return maxDriveDb * (normalizedDrive < 0 ? 0 : normalizedDrive > 1 ? 1 : normalizedDrive); }

        void processShaper (float* const* channels, int numChannels, int numSamples);
        void removeDc (float* const* channels, int numChannels, int numSamples);

    private:
        double glideCoef = 0.0, dcCoef = 0.999;
        double gain = 0.05, targetGain = 0.05;
        double dcX[maxChannels] {}, dcY[maxChannels] {};
    };
}
