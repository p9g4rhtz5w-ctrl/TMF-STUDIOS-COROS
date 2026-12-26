#include "PitchDetector.h"
#include <algorithm>
#include <cmath>

namespace tmf
{
void PitchDetector::prepare (double sampleRate)
{
    step = std::max (1, (int) std::lround (sampleRate / 24000.0));
    rate = sampleRate / step;
    minLag = std::max (2, (int) (rate / 1000.0));
    maxLag = (int) std::ceil (rate / 70.0);
    window = maxLag * 3;
    dec.assign ((size_t) window, 0.0f);
    diff.assign ((size_t) maxLag + 1, 0.0f);
}

float PitchDetector::detect (const float* x)
{
    float energy = 0.0f;
    for (int i = 0; i < window; ++i)
    {
        float s = 0.0f;
        for (int k = 0; k < step; ++k) s += x[i * step + k];
        dec[(size_t) i] = s / (float) step;
        energy += dec[(size_t) i] * dec[(size_t) i];
    }
    if (energy / (float) window < 1.0e-6f) return 0.0f;

    const int n = window - maxLag;
    float running = 0.0f;
    diff[0] = 1.0f;
    for (int lag = 1; lag <= maxLag; ++lag)
    {
        float d = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float e = dec[(size_t) i] - dec[(size_t) (i + lag)];
            d += e * e;
        }
        running += d;
        diff[(size_t) lag] = running > 0.0f ? d * (float) lag / running : 1.0f;
    }

    // Primer minimo claro; si no hay ninguno, el mejor minimo global (voz con aire o ruido)
    int chosen = 0, best = minLag;
    for (int lag = minLag; lag < maxLag && chosen == 0; ++lag)
    {
        if (diff[(size_t) lag] < diff[(size_t) best]) best = lag;
        if (diff[(size_t) lag] < 0.12f)
        {
            while (lag + 1 < maxLag && diff[(size_t) lag + 1] < diff[(size_t) lag]) ++lag;
            chosen = lag;
        }
    }
    if (chosen == 0)
    {
        if (diff[(size_t) best] > 0.35f) return 0.0f;
        chosen = best;
    }
    const float a = diff[(size_t) chosen - 1], b = diff[(size_t) chosen], c = diff[(size_t) chosen + 1];
    const float den = a - 2.0f * b + c;
    const float frac = std::abs (den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.0f;
    return (float) (rate / (chosen + frac));
}
}
