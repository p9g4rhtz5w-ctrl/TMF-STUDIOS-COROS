#pragma once
#include <juce_core/juce_core.h>

namespace tmf
{
// Variacion aleatoria suave en -1..1
class SmoothRandom
{
public:
    void seed (int s);
    float next (float dtSeconds, float rateHz);
private:
    juce::Random random;
    float a = 0, b = 0, t = 0;
};

class LFO
{
public:
    float advance (float dtSeconds, float rateHz);
    void reset() { phase = 0; }
private:
    float phase = 0;
};
}
