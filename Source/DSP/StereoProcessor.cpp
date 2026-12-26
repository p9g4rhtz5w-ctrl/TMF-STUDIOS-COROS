#include "StereoProcessor.h"

namespace tmf
{
void StereoProcessor::prepare (double sr)
{
    width.reset (sr, 0.03); pan.reset (sr, 0.03); gain.reset (sr, 0.03); mono.reset (sr, 0.02);
    width.setCurrentAndTargetValue (1); pan.setCurrentAndTargetValue (0);
    gain.setCurrentAndTargetValue (1); mono.setCurrentAndTargetValue (0);
    releaseCoef = (float) std::exp (-1.0 / (0.12 * sr));
    reset();
}
void StereoProcessor::reset() { env = 0; }

void StereoProcessor::process (float* l, float* r, int n, const OutputSettings& s)
{
    width.setTargetValue (s.width);
    pan.setTargetValue (s.pan);
    gain.setTargetValue (juce::Decibels::decibelsToGain (s.masterDb));
    mono.setTargetValue (s.mono ? 1.0f : 0.0f);
    for (int i = 0; i < n; ++i)
    {
        const float mid = 0.5f * (l[i] + r[i]);
        const float side = 0.5f * (l[i] - r[i]) * width.getNextValue() * (1.0f - mono.getNextValue());
        const float p = pan.getNextValue(), g = gain.getNextValue();
        float a = (mid + side) * g * std::min (1.0f, 1.0f - p);
        float b = (mid - side) * g * std::min (1.0f, 1.0f + p);
        if (s.clipper)
        {
            auto clip = [] (float x)
            {
                const float k = 0.7f, m = std::abs (x);
                return m <= k ? x : std::copysign (k + (kCeiling - k) * std::tanh ((m - k) / (kCeiling - k)), x);
            };
            a = clip (a); b = clip (b);
        }
        if (s.limiter)
        {
            env = std::max (std::max (std::abs (a), std::abs (b)), env * releaseCoef);
            if (env > kCeiling) { const float gr = kCeiling / env; a *= gr; b *= gr; }
        }
        l[i] = std::isfinite (a) ? a : 0.0f;
        r[i] = std::isfinite (b) ? b : 0.0f;
    }
}
}
