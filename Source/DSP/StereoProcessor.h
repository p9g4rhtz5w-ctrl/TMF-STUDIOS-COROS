#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace tmf
{
struct OutputSettings { float width = 1, pan = 0, masterDb = 0; bool mono = false, limiter = true, clipper = false; };

// Etapa de salida: anchura, mono, panorama, volumen, soft clipper y limitador
class StereoProcessor
{
public:
    static constexpr float kCeiling = 0.966f;   // -0.3 dBFS
    void prepare (double sampleRate);
    void reset();
    void process (float* l, float* r, int n, const OutputSettings&);
private:
    juce::SmoothedValue<float> width, pan, gain, mono;
    float env = 0, releaseCoef = 0;
};
}
