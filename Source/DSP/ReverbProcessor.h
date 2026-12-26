#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>

namespace tmf
{
struct ReverbSettings { bool on = true; int type = 0; float size = 0.6f, decay = 2.4f, damping = 0.4f, mix = 0.2f; };

// Red de retardos realimentados (FDN) de 8 lineas con difusores de entrada
class ReverbProcessor
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* l, float* r, int n, const ReverbSettings&);

private:
    static constexpr int kLines = 8;
    struct Delay
    {
        std::vector<float> buf; int pos = 0;
        void write (float x)       { buf[(size_t) pos] = x; if (++pos == (int) buf.size()) pos = 0; }
        float read (float d) const
        {
            float p = (float) pos - d; while (p < 0) p += (float) buf.size();
            const int i = (int) p; const float f = p - (float) i;
            const int j = i + 1 == (int) buf.size() ? 0 : i + 1;
            return buf[(size_t) i] + (buf[(size_t) j] - buf[(size_t) i]) * f;
        }
    };
    double sr = 48000.0;
    std::array<Delay, kLines> lines;
    std::array<Delay, 4> diffusers;
    Delay preL, preR;
    std::array<float, kLines> damp {};
    juce::SmoothedValue<float> size, mix;
};
}
