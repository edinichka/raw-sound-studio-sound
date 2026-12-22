#include "OwnTubeSat.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace our360::dsp
{
    namespace
    {
        constexpr double bias = 0.35;                 // asymmetry (even harmonics)
        constexpr double inputScale = 0.05;           // curve input at drive 0 dB, full scale
        constexpr double dcCornerHz = 2.0;
        const double tanhBias = std::tanh (bias);
        const double slope0 = 1.0 - tanhBias * tanhBias;   // d/du tanh(u + b) at u = 0
    }

    void OwnTubeSat::prepare (double shaperRate, double baseRate)
    {
        const double sr = shaperRate > 0.0 ? shaperRate : 192000.0;
        const double br = baseRate > 0.0 ? baseRate : 48000.0;
        glideCoef = 1.0 - std::exp (-1.0 / (0.02 * sr));
        dcCoef = std::exp (-2.0 * 3.14159265358979323846 * dcCornerHz / br);
        reset();
    }

    void OwnTubeSat::reset()
    {
        gain = targetGain;
        std::fill (std::begin (dcX), std::end (dcX), 0.0);
        std::fill (std::begin (dcY), std::end (dcY), 0.0);
    }

    void OwnTubeSat::setDrive (float normalizedDrive)
    {
        targetGain = inputScale * std::pow (10.0, driveDb (normalizedDrive) / 20.0);
    }

    void OwnTubeSat::processShaper (float* const* channels, int numChannels, int numSamples)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            gain += glideCoef * (targetGain - gain);
            const double norm = 1.0 / (gain * slope0);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const double u = gain * channels[ch][i];
                channels[ch][i] = (float) ((std::tanh (u + bias) - tanhBias) * norm);
            }
        }
    }

    void OwnTubeSat::removeDc (float* const* channels, int numChannels, int numSamples)
    {
        const int n = std::min (numChannels, maxChannels);

        for (int ch = 0; ch < n; ++ch)
        {
            double x1 = dcX[ch], y1 = dcY[ch];
            float* d = channels[ch];

            for (int i = 0; i < numSamples; ++i)
            {
                const double x = d[i];
                const double y = x - x1 + dcCoef * y1;
                x1 = x;
                y1 = y;
                d[i] = (float) y;
            }

            dcX[ch] = x1;
            dcY[ch] = y1;
        }
    }
}
