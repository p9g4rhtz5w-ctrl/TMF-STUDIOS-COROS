#include "SaturationProcessor.h"

namespace tmf
{
void SaturationProcessor::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate;
    blockSize = juce::jmax (1, maxBlock);
    os.initProcessing ((size_t) blockSize);
    drive.reset (sr * 2, 0.05); warm.reset (sr * 2, 0.05); out.reset (sr * 2, 0.05);
    reset();
}
void SaturationProcessor::reset() { os.reset(); low = {}; dcX = {}; dcY = {}; }

void SaturationProcessor::process (float* l, float* r, int n, const SaturationSettings& s)
{
    if (! s.on) return;
    drive.setTargetValue (juce::Decibels::decibelsToGain (s.driveDb));
    warm.setTargetValue (s.warmth);
    out.setTargetValue (juce::Decibels::decibelsToGain (s.outDb));
    const float lp = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 300.0 / (sr * 2)));
    float* data[2] = { l, r };
    for (int done = 0; done < n;)
    {
        const int len = std::min (blockSize, n - done);
        float* ptr[2] = { data[0] + done, data[1] + done };
        juce::dsp::AudioBlock<float> block (ptr, 2, (size_t) len);
        auto up = os.processSamplesUp (block);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const float d = drive.getNextValue(), w = warm.getNextValue(), g = out.getNextValue();
            for (size_t c = 0; c < 2; ++c)
            {
                float x = up.getChannelPointer (c)[i];
                low[c] += (x - low[c]) * lp;
                x = (x + low[c] * w * 0.8f) * d;
                const float bias = 0.25f * w;                       // armonicos pares
                float y = (std::tanh (x + bias) - std::tanh (bias)) / std::sqrt (d);
                const float hp = y - dcX[c] + 0.9995f * dcY[c];      // quita continua
                dcX[c] = y; dcY[c] = hp;
                up.getChannelPointer (c)[i] = hp * g;
            }
        }
        os.processSamplesDown (block);
        done += len;
    }
}
}
