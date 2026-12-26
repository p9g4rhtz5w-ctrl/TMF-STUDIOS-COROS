#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>

namespace tmf
{
struct FilterSettings
{
    bool hpOn = true, lpOn = true;
    float hpFreq = 70, cutoff = 16000, reso = 0.707f, air = 0, presence = 0;
    int mic = 0;
};

// Pasa altos, pasa bajos resonante, presencia, aire y color de microfono (EQ)
class FilterProcessor
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* l, float* r, int n, const FilterSettings&);

private:
    static constexpr int kStages = 6;
    void update (const FilterSettings&);
    double sr = 48000.0;
    std::array<std::array<juce::dsp::IIR::Filter<double>, kStages>, 2> filters;
    juce::SmoothedValue<float> cutoff;
};
}
