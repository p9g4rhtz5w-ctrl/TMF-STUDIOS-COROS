#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>

namespace tmf
{
struct SaturationSettings { bool on = false; float driveDb = 6, warmth = 0.4f, outDb = 0; };

// Saturacion con sobremuestreo x2 para reducir aliasing
class SaturationProcessor
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void process (float* l, float* r, int n, const SaturationSettings&);
private:
    juce::dsp::Oversampling<float> os { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false };
    juce::SmoothedValue<float> drive, warm, out;
    std::array<float, 2> low {}, dcX {}, dcY {};
    double sr = 48000.0;
    int blockSize = 512;
};
}
