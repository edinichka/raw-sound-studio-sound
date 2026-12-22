#include "OwnBusComp.h"
#include "OwnBusCompTables.h"

#include <algorithm>
#include <iterator>
#include <cmath>

namespace our360::dsp
{
    namespace
    {
        // Fitted to our own measurements (feedback model, 48 kHz).
        constexpr double attackS[6]  = { 0.1533e-3, 0.3085e-3, 0.775e-3, 2.223e-3, 7.80e-3, 25.74e-3 };
        constexpr double releaseS[4] = { 0.0568, 0.0758, 0.1263, 0.2274 };

        // Auto release: GR = w * fast + (1 - w) * slow.
        constexpr double autoW = 0.247;
        constexpr double autoFastReleaseS = 0.0201;
        constexpr double autoSlowAttackS = 1.043;
        constexpr double autoSlowReleaseS = 1.038;

        // Side-chain HPF: 2nd order, fc = a + b * n, Q (fitted with this model;
        // practically the display frequency 20.2 + 164.8 n).
        constexpr double hpfA = 20.09, hpfB = 165.11, hpfQ = 0.715;

        constexpr double tiny = 1.0e-12;
        constexpr double pi = 3.14159265358979323846;

        inline int index (float n, int steps) { return std::clamp ((int) std::lround (std::clamp ((double) n, 0.0, 1.0) * steps), 0, steps); }
    }

    OwnBusComp::Physical OwnBusComp::toPhysical (const BusKnobs& k)
    {
        Physical p;
        p.thresholdDisplay = -20.0 + 40.0 * std::clamp ((double) k.threshold, 0.0, 1.0);
        p.thresholdDbfs = p.thresholdDisplay - 20.0;
        p.makeupDb = -5.0 + 20.0 * std::clamp ((double) k.makeup, 0.0, 1.0);
        p.attackS = attackS[index (k.attack, 5)];
        const int rel = index (k.release, 4);
        p.autoRelease = rel == 4;
        p.releaseS = p.autoRelease ? autoFastReleaseS : releaseS[rel];
        p.ratioIndex = index (k.ratio, 2);
        p.hpfOn = k.scHpf > 0.0005f;
        p.hpfHz = p.hpfOn ? hpfA + hpfB * std::clamp ((double) k.scHpf, 0.0, 1.0) : 0.0;
        p.mix = std::clamp ((double) k.mix, 0.0, 1.0);
        return p;
    }

    double OwnBusComp::curve (int ratioIndex, double x)
    {
        const double* t = ratioIndex == 0 ? bustables::ratio2 : ratioIndex == 1 ? bustables::ratio4 : bustables::ratio20;
        const double pos = (x - bustables::xStart) / bustables::xStep;

        if (pos <= 0.0)
            return t[0];
        if (pos >= bustables::size - 1)
            return t[bustables::size - 1];

        const int i = (int) pos;
        const double f = pos - i;
        return t[i] + (t[i + 1] - t[i]) * f;
    }

    double OwnBusComp::coef (double seconds) const
    {
        return seconds > 0.0 ? 1.0 - std::exp (-1.0 / (seconds * fs)) : 1.0;
    }

    void OwnBusComp::prepare (double sampleRate, int)
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        hpfFor = -1.0;
        updateCoefficients();
        needsReset = true;
        reset();
    }

    void OwnBusComp::reset()
    {
        phys = toPhysical (knobs);
        curThr = tgtThr = phys.thresholdDbfs;
        curMakeup = tgtMakeup = phys.makeupDb;
        curMix = tgtMix = phys.mix;
        gr = fast = slow = 0.0;
        std::fill (std::begin (z1), std::end (z1), 0.0);
        std::fill (std::begin (z2), std::end (z2), 0.0);
        lastGrDb = 0.0f;
        needsReset = false;
    }

    void OwnBusComp::setKnobs (const BusKnobs& newKnobs)
    {
        const bool wasActive = knobs.compIn && ! knobs.bypass;
        knobs = newKnobs;
        if (! wasActive && knobs.compIn && ! knobs.bypass)
            needsReset = true;

        phys = toPhysical (knobs);
        tgtThr = phys.thresholdDbfs;
        tgtMakeup = phys.makeupDb;
        tgtMix = phys.mix;
        updateCoefficients();
    }

    void OwnBusComp::updateCoefficients()
    {
        glide = coef (smoothingMs * 0.001);
        ka = coef (phys.attackS);
        kr = coef (phys.releaseS);
        kFastRel = coef (autoFastReleaseS);
        kSlowAtt = coef (autoSlowAttackS);
        kSlowRel = coef (autoSlowReleaseS);
        updateHpf();
    }

    void OwnBusComp::updateHpf()
    {
        if (! phys.hpfOn || phys.hpfHz == hpfFor)
            return;

        hpfFor = phys.hpfHz;

        // Analog prototype s^2 / (s^2 + w/Q s + w^2), bilinear transform (prewarped corner).
        const double w = 2.0 * fs * std::tan (pi * phys.hpfHz / fs);
        const double k = 2.0 * fs;
        const double a0 = k * k + w / hpfQ * k + w * w;
        b0 = k * k / a0;
        b1 = -2.0 * k * k / a0;
        b2 = k * k / a0;
        a1 = (2.0 * w * w - 2.0 * k * k) / a0;
        a2 = (k * k - w / hpfQ * k + w * w) / a0;
    }

    void OwnBusComp::process (float* const* channels, int numChannels, int numSamples)
    {
        if (knobs.bypass || ! knobs.compIn || numChannels <= 0 || numSamples <= 0)
        {
            lastGrDb = 0.0f;
            return;
        }

        if (needsReset)
            reset();

        const int tracked = std::min (numChannels, maxTracked);
        const bool hpf = phys.hpfOn;
        const bool autoRel = phys.autoRelease;
        const int ratio = phys.ratioIndex;
        double deepest = 0.0;

        for (int i = 0; i < numSamples; ++i)
        {
            curThr += glide * (tgtThr - curThr);
            curMakeup += glide * (tgtMakeup - curMakeup);
            curMix += glide * (tgtMix - curMix);

            // Detector: own output before makeup (gain of the previous sample), louder channel.
            // The side-chain HPF filters the input and the same gain is applied after it
            // (filtering the gain-modulated output instead makes the loop ring).
            const double g = std::pow (10.0, gr / 20.0);
            double level = 0.0;

            for (int ch = 0; ch < tracked; ++ch)
            {
                double v = channels[ch][i];

                if (hpf)
                {
                    const double y = b0 * v + z1[ch];
                    z1[ch] = b1 * v - a1 * y + z2[ch];
                    z2[ch] = b2 * v - a2 * y;
                    v = y;
                }

                level = std::max (level, std::abs (v * g));
            }

            const double target = curve (ratio, 20.0 * std::log10 (level + tiny) - curThr);

            if (! autoRel)
            {
                gr += (target < gr ? ka : kr) * (target - gr);
            }
            else
            {
                fast += (target < fast ? ka : kFastRel) * (target - fast);
                slow += (target < slow ? kSlowAtt : kSlowRel) * (target - slow);
                gr = autoW * fast + (1.0 - autoW) * slow;
            }

            deepest = std::min (deepest, gr);

            const double wet = std::pow (10.0, (gr + curMakeup) / 20.0);
            const double gain = (1.0 - curMix) + curMix * wet;

            for (int ch = 0; ch < numChannels; ++ch)
                channels[ch][i] = (float) (channels[ch][i] * gain);
        }

        lastGrDb = (float) deepest;
    }

    double OwnBusComp::getStaticGainDb (double sinePeakDbfs) const
    {
        // Feed-forward form of the feedback curve: find GR with GR = h(L + GR - T).
        const double x = sinePeakDbfs - phys.thresholdDbfs;
        double lo = -40.0, hi = 0.0;
        for (int it = 0; it < 60; ++it)
        {
            const double mid = 0.5 * (lo + hi);
            if (curve (phys.ratioIndex, x + mid) < mid) hi = mid; else lo = mid;
        }
        const double grDb = 0.5 * (lo + hi);
        const double wet = std::pow (10.0, (grDb + phys.makeupDb) / 20.0);
        return 20.0 * std::log10 ((1.0 - phys.mix) + phys.mix * wet + tiny);
    }
}
