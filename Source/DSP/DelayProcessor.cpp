#include "DelayProcessor.h"

namespace tmf
{
double DelayProcessor::delaySeconds (const DelaySettings& s, double bpm)
{
    static const double beats[] = { 4.0, 2.0, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.25 };
    const double t = s.sync ? beats[juce::jlimit (0, 7, s.division)] * 60.0 / juce::jlimit (30.0, 300.0, bpm)
                            : s.timeMs / 1000.0;
    return juce::jlimit (0.01, 8.0, t);
}

void DelayProcessor::prepare (double sampleRate)
{
    sr = sampleRate;
    line.setMaximumDelayInSamples ((int) (sr * 8.0) + 4);
    line.prepare ({ sr, 4096, 2 });
    time.reset (sr, 0.15); mix.reset (sr, 0.05);
    time.setCurrentAndTargetValue ((float) (0.35 * sr));
    mix.setCurrentAndTargetValue (0.0f);
    reset();
}
void DelayProcessor::reset() { line.reset(); }

void DelayProcessor::process (float* l, float* r, int n, const DelaySettings& s, double bpm)
{
    time.setTargetValue ((float) (delaySeconds (s, bpm) * sr));
    mix.setTargetValue (s.on ? s.mix : 0.0f);
    for (int i = 0; i < n; ++i)
    {
        const float d = time.getNextValue(), wet = mix.getNextValue();
        const float wl = line.popSample (0, d), wr = line.popSample (1, d);
        line.pushSample (0, (s.on ? l[i] : 0.0f) + wr * s.feedback);    // ping-pong suave
        line.pushSample (1, (s.on ? r[i] : 0.0f) + wl * s.feedback);
        l[i] += wl * wet;
        r[i] += wr * wet;
    }
}
}
