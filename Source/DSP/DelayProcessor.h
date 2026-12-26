#pragma once
#include <juce_dsp/juce_dsp.h>

namespace tmf
{
struct DelaySettings { bool on = false, sync = true; float timeMs = 350, feedback = 0.3f, mix = 0.2f; int division = 2; };

class DelayProcessor
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* l, float* r, int n, const DelaySettings&, double bpm);
    static double delaySeconds (const DelaySettings&, double bpm);

private:
    double sr = 48000.0;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> line;
    juce::SmoothedValue<float> time, mix;
};
}
