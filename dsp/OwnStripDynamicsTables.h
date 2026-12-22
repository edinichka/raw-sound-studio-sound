#pragma once

// Knob laws and curves of the SSL Native Channelstrip v6 dynamics section,
// from our own measurements at 48 kHz.
//
// Tables with 11 entries are knots at normalized knob positions 0, 0.1, ... 1.0,
// interpolated linearly.

namespace our360::dsp::dyntables
{
    // ---------- Compressor ----------

    // Slope s = 1 - 1/ratio, by comp.ratio knob.
    inline constexpr double compSlope[11] = {
        0.000, 0.300, 0.534, 0.636, 0.735, 0.833, 0.882, 0.923, 0.956, 0.978, 1.000 };

    // Release time constant (s), by comp.release knob (the v6 display text is not accurate).
    inline constexpr double releaseTau[11] = {
        0.1, 0.2, 0.4, 0.6, 0.8, 1.0, 1.2, 1.5, 2.0, 3.0, 4.0 };

    // Threshold display (dB) = 10 - 30 * n; the real threshold (sine peak, dBFS)
    // is the display minus this offset.
    inline constexpr double compThresholdOffsetDb = 17.74;

    // Constant level change while the dynamics section is in.
    inline constexpr double dynInOffsetDb = -0.01;

    // RMS mode gain-reduction curve phi(x), x = level over threshold (dB),
    // 1 dB grid from x = 0; GR = -s * phi(x). Beyond the end it continues with the last slope.
    inline constexpr int phiSize = 50;
    inline constexpr double phiStepDb = 1.0;
    inline constexpr double phi[phiSize] = {
        0.0000, 0.2856, 0.8386, 1.6096, 2.5140, 3.4972, 4.5310, 5.5995, 6.6927, 7.8043,
        8.9299, 10.0664, 11.2116, 12.3637, 13.5216, 14.6842, 15.8509, 17.0209, 18.1939, 19.3693,
        20.5471, 21.7266, 22.9077, 24.0903, 25.2742, 26.4593, 27.6455, 28.8325, 30.0204, 31.2092,
        32.3985, 33.5885, 34.7791, 35.9703, 37.1618, 38.3543, 39.5468, 40.7396, 41.9329, 43.1265,
        44.3203, 45.5146, 46.7090, 47.9036, 49.0987, 50.2938, 51.4891, 52.6848, 53.8806, 55.0764 };

    // Detectors (sample-level fits).
    // RMS: x^2 -> one-pole (attack / release) -> L = 10*log10(2*ms) + K
    inline constexpr double rmsDetAttackS  = 30.1e-6;
    inline constexpr double rmsDetReleaseS = 0.406e-3;
    inline constexpr double rmsDetK        = -2.5158;
    // A steady sine reads this much below its peak on the RMS detector (static curve helper).
    inline constexpr double rmsStaticSineOffsetDb = -0.23;
    // Peak: |x| -> one-pole (attack / release) -> L = 20*log10(d) + K
    inline constexpr double peakDetAttackS  = 1.23e-3;
    inline constexpr double peakDetReleaseS = 9.99e-3;
    inline constexpr double peakDetK        = 1.486;

    // Gain smoothing: attack is a linear-gain exponential.
    inline constexpr double compAttackS     = 30.0e-3;
    inline constexpr double compFastAttackS = 3.0e-3;
    // Release: RMS = linear-gain exponential with tau; Peak = linear in dB, 20 dB per tau.
    inline constexpr double peakReleaseDbPerTau = 20.0;

    // ---------- Gate / expander ----------

    // Threshold display (dB) = -30 + 40 * n; opening level (sine peak, dBFS) = display - offset.
    inline constexpr double gateThresholdOffsetDb = 14.30;   // opens at display - 14.25 (0.05 margin for detector ripple)
    inline constexpr double gateHysteresisDb = 4.95;     // closes at display - 19.25

    // Attenuation (dB) by gate.range knob (display 0..40 is not accurate).
    inline constexpr double gateRangeDb[11] = {
        0.0, 0.02, 5.17, 10.72, 16.46, 22.62, 28.62, 34.47, 40.15, 45.38, 47.82 };

    // Expander: gain falls 0.86 dB per dB below its knee (no hysteresis), down to Range.
    // The knee is NOT the gate opening level: knee (dBFS) = display - 17.78.
    // Below -72 dBFS input the gain stops falling (absolute floor of the curve).
    inline constexpr double expanderSlope = 0.86;
    inline constexpr double expanderKneeOffsetDb = 17.78;
    inline constexpr double expanderMinInputDbfs = -72.0;

    // Hold (s) = gateHoldPerNorm * n.
    inline constexpr double gateHoldPerNorm = 0.5;

    // Detector: max |x| over the last window, then a one-pole (fast attack, decay).
    inline constexpr double gateDetWindowS = 2.008e-3;
    inline constexpr double gateDetAttackS = 0.007e-3;
    inline constexpr double gateDetDecayS  = 0.287e-3;

    // Opening: linear-gain exponential.
    inline constexpr double gateAttackS     = 1.48e-3;
    inline constexpr double gateFastAttackS = 0.09e-3;

    // Closing: linear-gain exponential towards the floor with releaseTau[] (same knob law
    // as the compressor). The expander aims slightly below its target and stops at it.
    inline constexpr double expanderReleaseAimDb = -0.66;
}
