#include "ReverbProcessor.h"

namespace tmf
{
void ReverbProcessor::prepare (double sampleRate)
{
    sr = sampleRate;
    for (auto& d : lines) d.buf.assign ((size_t) (sr * 0.25), 0.0f);
    for (auto& d : diffusers) d.buf.assign ((size_t) (sr * 0.03), 0.0f);
    preL.buf.assign ((size_t) (sr * 0.12), 0.0f);
    preR.buf.assign ((size_t) (sr * 0.12), 0.0f);
    size.reset (sr, 0.25); mix.reset (sr, 0.05);
    size.setCurrentAndTargetValue (0.6f);
    mix.setCurrentAndTargetValue (0.0f);
    reset();
}

void ReverbProcessor::reset()
{
    auto clear = [] (Delay& d) { std::fill (d.buf.begin(), d.buf.end(), 0.0f); d.pos = 0; };
    for (auto& d : lines) clear (d);
    for (auto& d : diffusers) clear (d);
    clear (preL); clear (preR);
    damp.fill (0);
}

void ReverbProcessor::process (float* l, float* r, int n, const ReverbSettings& s)
{
    //                       Hall   Cathedral Chamber  Plate
    const float scale[4] = { 1.0f,   1.55f,   0.6f,    0.45f };
    const float pre[4]   = { 0.022f, 0.045f,  0.008f,  0.001f };
    const float diff[4]  = { 0.6f,   0.55f,   0.65f,   0.75f };
    const float base[kLines] = { 0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0533f, 0.0617f, 0.0719f, 0.0797f };
    const float dt[4] = { 0.0048f, 0.0036f, 0.0127f, 0.0093f };
    const int type = juce::jlimit (0, 3, s.type);
    size.setTargetValue (s.size);
    mix.setTargetValue (s.on ? s.mix : 0.0f);

    for (int i = 0; i < n; ++i)
    {
        const float inL = l[i], inR = r[i];
        const float sz = size.getNextValue(), wet = mix.getNextValue();
        preL.write (inL); preR.write (inR);
        const float p = 1.0f + pre[type] * (float) sr;
        float x[2] = { preL.read (p), preR.read (p) };
        for (int d = 0; d < 4; ++d)                       // allpass de difusion
        {
            float& v = x[d % 2];
            const float z = diffusers[(size_t) d].read (dt[d] * (float) sr);
            const float w = v + diff[type] * z;
            diffusers[(size_t) d].write (w);
            v = z - diff[type] * w;
        }
        std::array<float, kLines> o {}, len {};
        float sum = 0;
        for (int k = 0; k < kLines; ++k)
        {
            len[(size_t) k] = base[k] * scale[type] * (0.5f + sz) * (float) sr;
            o[(size_t) k] = lines[(size_t) k].read (len[(size_t) k]);
            damp[(size_t) k] += (o[(size_t) k] - damp[(size_t) k]) * (1.0f - 0.85f * s.damping);
            o[(size_t) k] = damp[(size_t) k];
            sum += o[(size_t) k];
        }
        for (int k = 0; k < kLines; ++k)
        {
            // matriz Householder + ganancia segun el tiempo de caida (RT60)
            const float g = std::pow (10.0f, -3.0f * len[(size_t) k] / ((float) sr * std::max (0.1f, s.decay)));
            lines[(size_t) k].write (x[k % 2] * 0.5f + g * (o[(size_t) k] - sum * (2.0f / kLines)));
        }
        const float wl = (o[0] - o[2] + o[4] - o[6]) * 0.7f, wr = (o[1] - o[3] + o[5] - o[7]) * 0.7f;
        l[i] = inL * (1.0f - wet * 0.5f) + wl * wet;
        r[i] = inR * (1.0f - wet * 0.5f) + wr * wet;
    }
}
}
