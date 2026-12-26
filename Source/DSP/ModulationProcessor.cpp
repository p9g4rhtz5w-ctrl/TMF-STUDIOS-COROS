#include "ModulationProcessor.h"

namespace tmf
{
void SmoothRandom::seed (int s)
{
    random.setSeed ((juce::int64) s * 2654435761LL);
    a = 0; b = random.nextFloat() * 2.0f - 1.0f; t = 0;
}

float SmoothRandom::next (float dt, float rate)
{
    t += dt * rate;
    while (t >= 1.0f) { t -= 1.0f; a = b; b = random.nextFloat() * 2.0f - 1.0f; }
    const float s = t * t * (3.0f - 2.0f * t);
    return a + (b - a) * s;
}

float LFO::advance (float dt, float rate)
{
    phase += dt * rate;
    phase -= std::floor (phase);
    return std::sin (phase * juce::MathConstants<float>::twoPi);
}
}
