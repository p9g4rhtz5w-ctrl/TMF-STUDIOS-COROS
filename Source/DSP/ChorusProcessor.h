#pragma once
#include <juce_dsp/juce_dsp.h>

namespace tmf
{
struct ChorusSettings { bool on = false; float rate = 0.8f, depth = 0.4f, width = 0.8f, mix = 0.35f; };

// Chorus / dimension: dos lineas moduladas con desfase ajustable entre canales
class ChorusProcessor
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* l, float* r, int n, const ChorusSettings&);
private:
    double sr = 48000.0;
    float phase = 0;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> line;
    juce::SmoothedValue<float> mix, depth;
};
}
