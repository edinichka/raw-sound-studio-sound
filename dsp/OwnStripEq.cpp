#include "OwnStripEq.h"
#include "OwnStripEqTables.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace our360::dsp
{
    namespace
    {
        constexpr double pi = 3.14159265358979323846;
        namespace t = eqtables;

        int styleIndex (const EqKnobs& k) { return k.eStyle ? 1 : 0; }

        // Position of a knob value between table knots.
        void locate (double n, int& i, double& fraction)
        {
            const double x = std::clamp (n, 0.0, 1.0) * (t::knots - 1);
            i = std::min ((int) x, t::knots - 2);
            fraction = x - i;
        }

        double tableLinear (const float (&table)[t::knots], double n)
        {
            int i; double f; locate (n, i, f);
            return table[i] + (table[i + 1] - table[i]) * f;
        }

        double tableFrequency (const float (&table)[t::knots], double n, double sampleRate)
        {
            int i; double f; locate (n, i, f);
            const double logF = std::log ((double) table[i]) + (std::log ((double) table[i + 1]) - std::log ((double) table[i])) * f;
            return std::min (std::exp (logF), t::maxFrequencyRatio * sampleRate);
        }

        double tableBilinear (const float (&table)[t::knots][t::knots], double n1, double n2)
        {
            int i, j; double f1, f2;
            locate (n1, i, f1);
            locate (n2, j, f2);
            return table[i][j]         * (1.0 - f1) * (1.0 - f2)
                 + table[i + 1][j]     * f1 * (1.0 - f2)
                 + table[i][j + 1]     * (1.0 - f1) * f2
                 + table[i + 1][j + 1] * f1 * f2;
        }

        double qFromV (double v, double gainDb)
        {
            return v / std::pow (10.0, std::abs (gainDb) / 40.0);
        }

        Biquad normalize (double b0, double b1, double b2, double a0, double a1, double a2)
        {
            Biquad q;
            q.b0 = b0 / a0; q.b1 = b1 / a0; q.b2 = b2 / a0;
            q.a1 = a1 / a0; q.a2 = a2 / a0;
            q.active = true;
            return q;
        }

        // RBJ Audio EQ Cookbook.
        Biquad peaking (double f0, double gainDb, double q, double fs)
        {
            const double A = std::pow (10.0, gainDb / 40.0);
            const double w = 2.0 * pi * f0 / fs;
            const double alpha = std::sin (w) / (2.0 * q);
            const double c = std::cos (w);
            return normalize (1.0 + alpha * A, -2.0 * c, 1.0 - alpha * A,
                              1.0 + alpha / A, -2.0 * c, 1.0 - alpha / A);
        }

        Biquad shelf (bool high, double f0, double gainDb, double q, double fs)
        {
            const double A = std::pow (10.0, gainDb / 40.0);
            const double w = 2.0 * pi * f0 / fs;
            const double alpha = std::sin (w) / (2.0 * q);
            const double c = std::cos (w);
            const double s = 2.0 * std::sqrt (A) * alpha;

            if (! high)
                return normalize (A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s),
                                  (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s);

            return normalize (A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s),
                              (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
        }

        Biquad highPass2 (double f0, double q, double fs)
        {
            const double w = 2.0 * pi * f0 / fs;
            const double alpha = std::sin (w) / (2.0 * q);
            const double c = std::cos (w);
            return normalize ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + alpha, -2 * c, 1 - alpha);
        }

        Biquad lowPass2 (double f0, double q, double fs)
        {
            const double w = 2.0 * pi * f0 / fs;
            const double alpha = std::sin (w) / (2.0 * q);
            const double c = std::cos (w);
            return normalize ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + alpha, -2 * c, 1 - alpha);
        }

        // First-order high-pass, bilinear transform with prewarping.
        Biquad highPass1 (double f0, double fs)
        {
            const double K = std::tan (pi * f0 / fs);
            return normalize (1.0, -1.0, 0.0, 1.0 + K, K - 1.0, 0.0);
        }

        bool isZeroGain (float n) { return std::abs (n - 0.5f) < 1.0e-6f; }
        bool isOut (float n) { return n <= 1.0e-6f; }
    }

    //==========================================================================
    // Knob laws
    //==========================================================================

    OwnStripEq::Band OwnStripEq::lfBand (const EqKnobs& k, double fs)
    {
        const int s = styleIndex (k);
        Band b;

        if (k.lfBell)
        {
            b.frequency = tableFrequency (t::lfBellFreq[s], k.lfFreq, fs);
            b.gainDb = tableLinear (t::lfBellGain[s], k.lfGain);
            b.q = qFromV (tableLinear (t::lfBellV[s], k.lfGain), b.gainDb);
        }
        else
        {
            b.frequency = tableFrequency (t::lfShelfFreq[s], k.lfFreq, fs);
            b.gainDb = tableLinear (t::lfShelfGain[s], k.lfGain);
            b.q = t::lfShelfQ[s];
        }

        return b;
    }

    OwnStripEq::Band OwnStripEq::hfBand (const EqKnobs& k, double fs)
    {
        const int s = styleIndex (k);
        Band b;

        if (k.hfBell)
        {
            b.frequency = tableFrequency (t::hfBellFreq[s], k.hfFreq, fs);
            b.gainDb = tableLinear (t::hfBellGain[s], k.hfGain);
            b.q = qFromV (tableLinear (t::hfBellV[s], k.hfGain), b.gainDb);
        }
        else
        {
            b.frequency = tableFrequency (t::hfShelfFreq[s], k.hfFreq, fs);
            b.gainDb = tableLinear (t::hfShelfGain[s], k.hfGain);
            b.q = t::hfShelfQ[s];
        }

        return b;
    }

    OwnStripEq::Band OwnStripEq::lmfBand (const EqKnobs& k, double fs)
    {
        const int s = styleIndex (k);
        Band b;
        b.frequency = tableFrequency (t::lmfFreq[s], k.lmfFreq, fs);
        b.gainDb = tableLinear (t::lmfGain[s], k.lmfGain);
        b.q = qFromV (tableBilinear (t::lmfV[s], k.lmfGain, k.lmfQ), b.gainDb);
        return b;
    }

    OwnStripEq::Band OwnStripEq::hmfBand (const EqKnobs& k, double fs)
    {
        const int s = styleIndex (k);
        Band b;
        b.frequency = tableFrequency (t::hmfFreq[s], k.hmfFreq, fs);
        b.gainDb = tableLinear (t::hmfGain[s], k.hmfGain);
        b.q = qFromV (tableBilinear (t::hmfV[s], k.hmfGain, k.hmfQ), b.gainDb);
        return b;
    }

    double OwnStripEq::hpFrequency (const EqKnobs& k, double fs)
    {
        return isOut (k.hpFreq) ? 0.0 : tableFrequency (t::hpFreq[styleIndex (k)], k.hpFreq, fs);
    }

    double OwnStripEq::lpFrequency (const EqKnobs& k, double fs)
    {
        return isOut (k.lpFreq) ? 0.0 : tableFrequency (t::lpFreq[styleIndex (k)], k.lpFreq, fs);
    }

    OwnStripEq::Sections OwnStripEq::design (const EqKnobs& k, double fs)
    {
        Sections s {};

        if (const double f = hpFrequency (k, fs); f > 0.0)
        {
            s[hp1] = highPass1 (f, fs);
            s[hp2] = highPass2 (f, t::hpQ, fs);
        }

        if (const double f = lpFrequency (k, fs); f > 0.0)
            s[lp] = lowPass2 (f, t::lpQ, fs);

        if (! k.eqIn)
            return s;

        if (! isZeroGain (k.lfGain))
        {
            const auto b = lfBand (k, fs);
            s[lf] = k.lfBell ? peaking (b.frequency, b.gainDb, b.q, fs) : shelf (false, b.frequency, b.gainDb, b.q, fs);
        }

        if (! isZeroGain (k.lmfGain))
        {
            const auto b = lmfBand (k, fs);
            s[lmf] = peaking (b.frequency, b.gainDb, b.q, fs);
        }

        if (! isZeroGain (k.hmfGain))
        {
            const auto b = hmfBand (k, fs);
            s[hmf] = peaking (b.frequency, b.gainDb, b.q, fs);
        }

        if (! isZeroGain (k.hfGain))
        {
            const auto b = hfBand (k, fs);
            s[hf] = k.hfBell ? peaking (b.frequency, b.gainDb, b.q, fs) : shelf (true, b.frequency, b.gainDb, b.q, fs);
        }

        return s;
    }

    double OwnStripEq::magnitudeDb (const Sections& sections, double frequencyHz, double fs)
    {
        const std::complex<double> z1 = std::polar (1.0, -2.0 * pi * frequencyHz / fs);
        const auto z2 = z1 * z1;
        double magnitude = 1.0;

        for (const auto& q : sections)
            if (q.active)
                magnitude *= std::abs ((q.b0 + q.b1 * z1 + q.b2 * z2) / (1.0 + q.a1 * z1 + q.a2 * z2));

        return 20.0 * std::log10 (std::max (magnitude, 1.0e-15));
    }

    //==========================================================================
    // Processing
    //==========================================================================

    void OwnStripEq::prepare (double newSampleRate, int numChannels)
    {
        sampleRate = newSampleRate;
        state.assign ((size_t) std::max (1, numChannels), {});
        current = target;
        updateCoefficients();
    }

    void OwnStripEq::reset()
    {
        for (auto& channel : state)
            for (auto& slot : channel)
                slot = { 0.0, 0.0 };
    }

    void OwnStripEq::setKnobs (const EqKnobs& knobs)
    {
        target = knobs;

        // Switches and filter In/Out jump; the knobs glide in process().
        current.eqIn = target.eqIn;
        current.eStyle = target.eStyle;
        current.lfBell = target.lfBell;
        current.hfBell = target.hfBell;

        if (isOut (target.hpFreq) || isOut (current.hpFreq)) current.hpFreq = target.hpFreq;
        if (isOut (target.lpFreq) || isOut (current.lpFreq)) current.lpFreq = target.lpFreq;

        updateCoefficients();
    }

    bool OwnStripEq::continuousEqual (const EqKnobs& a, const EqKnobs& b)
    {
        return a.hpFreq == b.hpFreq && a.lpFreq == b.lpFreq
            && a.lfGain == b.lfGain && a.lfFreq == b.lfFreq
            && a.lmfGain == b.lmfGain && a.lmfFreq == b.lmfFreq && a.lmfQ == b.lmfQ
            && a.hmfGain == b.hmfGain && a.hmfFreq == b.hmfFreq && a.hmfQ == b.hmfQ
            && a.hfGain == b.hfGain && a.hfFreq == b.hfFreq;
    }

    void OwnStripEq::updateCoefficients()
    {
        const auto previous = sections;
        sections = design (current, sampleRate);

        // A section that switches on starts from a clean state.
        for (int i = 0; i < numSlots; ++i)
            if (sections[(size_t) i].active && ! previous[(size_t) i].active)
                for (auto& channel : state)
                    channel[(size_t) i] = { 0.0, 0.0 };
    }

    double OwnStripEq::getMagnitudeDb (double frequencyHz) const
    {
        return magnitudeDb (design (target, sampleRate), frequencyHz, sampleRate);
    }

    void OwnStripEq::process (float* const* channels, int numChannels, int numSamples)
    {
        numChannels = std::min (numChannels, (int) state.size());

        const double step = smoothingMs > 0.0
                                ? 1.0 - std::exp (-(double) subBlock / (smoothingMs * 0.001 * sampleRate))
                                : 1.0;

        auto glide = [step] (float& value, float goal)
        {
            const float next = value + (float) step * (goal - value);
            value = std::abs (goal - next) < 1.0e-5f ? goal : next;
        };

        for (int start = 0; start < numSamples; start += subBlock)
        {
            if (! continuousEqual (current, target))
            {
                glide (current.hpFreq, target.hpFreq);
                glide (current.lpFreq, target.lpFreq);
                glide (current.lfGain, target.lfGain);
                glide (current.lfFreq, target.lfFreq);
                glide (current.lmfGain, target.lmfGain);
                glide (current.lmfFreq, target.lmfFreq);
                glide (current.lmfQ, target.lmfQ);
                glide (current.hmfGain, target.hmfGain);
                glide (current.hmfFreq, target.hmfFreq);
                glide (current.hmfQ, target.hmfQ);
                glide (current.hfGain, target.hfGain);
                glide (current.hfFreq, target.hfFreq);
                updateCoefficients();
            }

            const int count = std::min (subBlock, numSamples - start);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float* data = channels[ch] + start;
                auto& channelState = state[(size_t) ch];

                for (int slot = 0; slot < numSlots; ++slot)
                {
                    const auto& q = sections[(size_t) slot];

                    if (! q.active)
                        continue;

                    auto& z = channelState[(size_t) slot];
                    double z1 = z[0], z2 = z[1];

                    for (int i = 0; i < count; ++i)
                    {
                        const double x = data[i];
                        const double y = q.b0 * x + z1;
                        z1 = q.b1 * x - q.a1 * y + z2;
                        z2 = q.b2 * x - q.a2 * y;
                        data[i] = (float) y;
                    }

                    z = { z1, z2 };
                }
            }
        }
    }
}
