#include "ChorusProcessor.h"

namespace tmf
{
void ChorusProcessor::prepare (double sampleRate)
{
    sr = sampleRate;
    line.setMaximumDelayInSamples ((int) (sr * 0.05));
    line.prepare ({ sr, 4096, 2 });
    mix.reset (sr, 0.05); depth.reset (sr, 0.1);
    mix.setCurrentAndTargetValue (0); depth.setCurrentAndTargetValue (0);
    reset();
}
void ChorusProcessor::reset() { line.reset(); phase = 0; }

void ChorusProcessor::process (float* l, float* r, int n, const ChorusSettings& s)
{
    mix.setTargetValue (s.on ? s.mix : 0.0f);
    depth.setTargetValue (s.depth);
    const float pi = juce::MathConstants<float>::pi;
    for (int i = 0; i < n; ++i)
    {
        const float wet = mix.getNextValue(), dp = depth.getNextValue();
        phase += s.rate / (float) sr; if (phase >= 1.0f) phase -= 1.0f;
        float* ch[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            const float offset = c == 1 ? s.width * pi : 0.0f;
            const float ms = 9.0f + 5.0f * dp * std::sin (phase * 2.0f * pi + offset);
            line.pushSample (c, ch[c][i]);
            const float y = line.popSample (c, ms * 0.001f * (float) sr);
            ch[c][i] = ch[c][i] * (1.0f - wet * 0.5f) + y * wet;
        }
    }
}
}
