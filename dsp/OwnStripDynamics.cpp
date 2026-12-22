#include "OwnStripDynamics.h"
#include "OwnStripDynamicsTables.h"

#include <algorithm>
#include <cmath>

namespace our360::dsp
{
    namespace t = dyntables;

    namespace
    {
        constexpr double tiny = 1.0e-30;

        inline double dbToGain (double db) { return std::pow (10.0, db / 20.0); }
        inline double gainToDb (double g)  { return 20.0 * std::log10 (g + tiny); }
    }

    // ------------------------------------------------------------------ static helpers

    double OwnStripDynamics::interp11 (const double* table, double n)
    {
        n = std::clamp (n, 0.0, 1.0) * 10.0;
        const int i = std::min (9, (int) n);
        const double f = n - i;
        return table[i] + (table[i + 1] - table[i]) * f;
    }

    double OwnStripDynamics::phiAt (double x)
    {
        if (x <= 0.0)
            return 0.0;

        const double p = x / t::phiStepDb;
        const int last = t::phiSize - 1;

        if (p >= last)
        {
            const double slope = (t::phi[last] - t::phi[last - 1]) / t::phiStepDb;
            return t::phi[last] + slope * (x - last * t::phiStepDb);
        }

        const int i = (int) p;
        const double f = p - i;
        return t::phi[i] + (t::phi[i + 1] - t::phi[i]) * f;
    }

    OwnStripDynamics::Physical OwnStripDynamics::toPhysical (const DynKnobs& k)
    {
        Physical p;
        const double thrDisplay = 10.0 - 30.0 * std::clamp ((double) k.compThreshold, 0.0, 1.0);
        p.compThresholdDbfs = thrDisplay - t::compThresholdOffsetDb;
        p.compSlope = interp11 (t::compSlope, k.compRatio);
        p.compMakeupDb = p.compSlope * std::max (0.0, -thrDisplay);
        p.compReleaseS = interp11 (t::releaseTau, k.compRelease);

        const double gateDisplay = -30.0 + 40.0 * std::clamp ((double) k.gateThreshold, 0.0, 1.0);
        p.gateOpenDbfs = gateDisplay - t::gateThresholdOffsetDb;
        p.gateRangeDb = interp11 (t::gateRangeDb, k.gateRange);
        p.gateHoldS = t::gateHoldPerNorm * std::clamp ((double) k.gateHold, 0.0, 1.0);
        p.gateReleaseS = interp11 (t::releaseTau, k.gateRelease);
        return p;
    }

    double OwnStripDynamics::onePoleCoef (double seconds) const
    {
        return seconds > 0.0 ? 1.0 - std::exp (-1.0 / (seconds * fs)) : 1.0;
    }

    // ------------------------------------------------------------------ setup

    void OwnStripDynamics::prepare (double sampleRate, int /*maxChannels*/)
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;

        winLen = std::max (1, (int) std::lround (t::gateDetWindowS * fs));
        dqCap = winLen + 1;
        dqVal.assign ((size_t) dqCap, 0.0f);
        dqPos.assign ((size_t) dqCap, 0);

        updateTimeConstants();
        needsReset = true;
        reset();
    }

    void OwnStripDynamics::reset()
    {
        const Physical p = toPhysical (knobs);
        tgt.thr = p.compThresholdDbfs;
        tgt.slope = p.compSlope;
        tgt.makeupDb = p.compMakeupDb;
        tgt.gateOpen = p.gateOpenDbfs;
        tgt.gateFloor = dbToGain (-p.gateRangeDb);
        cur = tgt;

        compDet = 0.0;
        compGain = 1.0;

        dqHead = dqTail = 0;
        sampleCounter = 0;
        gateDet = 0.0;
        gateOpen = false;
        holdCounter = 0;
        gateGain = tgt.gateFloor;   // starts closed, as a gate after silence

        lastCompGrDb = 0.0f;
        lastGateDb = (float) gainToDb (gateGain);
        needsReset = false;
    }

    void OwnStripDynamics::setKnobs (const DynKnobs& newKnobs)
    {
        if (newKnobs.dynIn && ! knobs.dynIn)
            needsReset = true;

        knobs = newKnobs;

        const Physical p = toPhysical (knobs);
        tgt.thr = p.compThresholdDbfs;
        tgt.slope = p.compSlope;
        tgt.makeupDb = p.compMakeupDb;
        tgt.gateOpen = p.gateOpenDbfs;
        tgt.gateFloor = dbToGain (-p.gateRangeDb);

        updateTimeConstants();
    }

    void OwnStripDynamics::updateTimeConstants()
    {
        const Physical p = toPhysical (knobs);

        smoothCoef = onePoleCoef (smoothingMs * 0.001);

        if (knobs.compPeak)
        {
            detAtt = onePoleCoef (t::peakDetAttackS);
            detRel = onePoleCoef (t::peakDetReleaseS);
            detK = t::peakDetK;
        }
        else
        {
            detAtt = onePoleCoef (t::rmsDetAttackS);
            detRel = onePoleCoef (t::rmsDetReleaseS);
            detK = t::rmsDetK;
        }

        gainAtt = onePoleCoef (knobs.compFastAttack ? t::compFastAttackS : t::compAttackS);
        gainRel = onePoleCoef (p.compReleaseS);
        peakRelDbPerSample = t::peakReleaseDbPerTau / (p.compReleaseS * fs);

        gateDecay = std::exp (-1.0 / (t::gateDetDecayS * fs));
        gateDetAtt = onePoleCoef (t::gateDetAttackS);
        gateAtt = onePoleCoef (knobs.gateFastAttack ? t::gateFastAttackS : t::gateAttackS);
        gateRel = onePoleCoef (p.gateReleaseS);
        expanderAim = dbToGain (t::expanderReleaseAimDb);
        holdSamples = (int) std::lround (p.gateHoldS * fs);
    }

    // ------------------------------------------------------------------ processing

    void OwnStripDynamics::process (float* const* channels, int numChannels, int numSamples)
    {
        if (! knobs.dynIn || numChannels <= 0 || numSamples <= 0)
        {
            lastCompGrDb = 0.0f;
            lastGateDb = 0.0f;
            return;
        }

        if (needsReset)
            reset();

        const bool peak = knobs.compPeak;
        const bool expander = knobs.gateExpander;

        for (int i = 0; i < numSamples; ++i)
        {
            // Parameter glide.
            cur.thr       += smoothCoef * (tgt.thr - cur.thr);
            cur.slope     += smoothCoef * (tgt.slope - cur.slope);
            cur.makeupDb  += smoothCoef * (tgt.makeupDb - cur.makeupDb);
            cur.gateOpen  += smoothCoef * (tgt.gateOpen - cur.gateOpen);
            cur.gateFloor += smoothCoef * (tgt.gateFloor - cur.gateFloor);

            // Linked detector input: the louder channel.
            double a = 0.0;
            for (int ch = 0; ch < numChannels; ++ch)
                a = std::max (a, (double) std::abs (channels[ch][i]));

            // ---------------- compressor
            {
                const double r = peak ? a : a * a;
                compDet += (r > compDet ? detAtt : detRel) * (r - compDet);

                const double level = peak ? 20.0 * std::log10 (compDet + tiny) + detK
                                          : 10.0 * std::log10 (2.0 * compDet + tiny) + detK;
                const double over = level - cur.thr;
                const double grDb = cur.slope <= 0.0 ? 0.0
                                  : -cur.slope * (peak ? std::max (0.0, over) : phiAt (over));
                const double target = dbToGain (grDb);

                if (target < compGain)
                    compGain += gainAtt * (target - compGain);
                else if (! peak)
                    compGain += gainRel * (target - compGain);
                else
                    compGain = dbToGain (std::min (gainToDb (compGain) + peakRelDbPerSample, grDb));
            }

            // ---------------- gate / expander
            {
                // Running max of |x| over the window (monotonic deque).
                while (dqTail != dqHead)
                {
                    const int back = (dqTail - 1 + dqCap) % dqCap;
                    if (dqVal[(size_t) back] > (float) a)
                        break;
                    dqTail = back;
                }
                dqVal[(size_t) dqTail] = (float) a;
                dqPos[(size_t) dqTail] = sampleCounter;
                dqTail = (dqTail + 1) % dqCap;

                while (dqPos[(size_t) dqHead] <= sampleCounter - winLen)
                    dqHead = (dqHead + 1) % dqCap;

                const double winMax = dqVal[(size_t) dqHead];
                ++sampleCounter;

                gateDet = winMax > gateDet ? gateDet + gateDetAtt * (winMax - gateDet)
                                           : winMax + (gateDet - winMax) * gateDecay;
                const double level = gainToDb (gateDet);

                const double floor = cur.gateFloor;
                double target = 1.0;
                bool holding = false;

                if (floor >= 1.0)
                {
                    target = 1.0;   // Range 0: section off
                }
                else if (! expander)
                {
                    if (level >= cur.gateOpen)
                    {
                        gateOpen = true;
                        holdCounter = holdSamples;
                    }
                    else if (level < cur.gateOpen - t::gateHysteresisDb && gateOpen)
                    {
                        if (holdCounter > 0) { --holdCounter; holding = true; }
                        else gateOpen = false;
                    }
                    target = gateOpen ? 1.0 : floor;
                }
                else
                {
                    const double knee = cur.gateOpen + t::gateThresholdOffsetDb - t::expanderKneeOffsetDb;
                    gateOpen = level >= knee;
                    if (gateOpen)
                    {
                        holdCounter = holdSamples;
                        target = 1.0;
                    }
                    else
                    {
                        const double rangeDb = -gainToDb (floor);
                        target = dbToGain (std::max (-rangeDb, -t::expanderSlope * (knee - std::max (level, t::expanderMinInputDbfs))));
                        if (holdCounter > 0) { --holdCounter; holding = true; }
                    }
                }

                if (target > gateGain)
                    gateGain += gateAtt * (target - gateGain);
                else if (! holding)
                {
                    if (expander)
                        gateGain = std::max (target, gateGain + gateRel * (target * expanderAim - gateGain));
                    else
                        gateGain += gateRel * (target - gateGain);
                }
            }

            const double g = compGain * gateGain * dbToGain (cur.makeupDb + t::dynInOffsetDb);
            for (int ch = 0; ch < numChannels; ++ch)
                channels[ch][i] = (float) (channels[ch][i] * g);
        }

        lastCompGrDb = (float) gainToDb (compGain);
        lastGateDb = (float) gainToDb (gateGain);
    }

    double OwnStripDynamics::getCompStaticGainDb (double sinePeakDbfs) const
    {
        const Physical p = toPhysical (knobs);
        // Steady sine: the peak detector reads the peak, the RMS detector slightly less.
        const double over = sinePeakDbfs - p.compThresholdDbfs;
        const double gr = knobs.compPeak ? -p.compSlope * std::max (0.0, over)
                                         : -p.compSlope * phiAt (over + t::rmsStaticSineOffsetDb);
        return gr + p.compMakeupDb + (knobs.dynIn ? t::dynInOffsetDb : 0.0);
    }
}
