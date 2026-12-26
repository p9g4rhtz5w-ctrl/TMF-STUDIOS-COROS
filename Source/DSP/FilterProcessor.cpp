#include "FilterProcessor.h"

namespace tmf
{
namespace
{
// Curvas aproximadas (no son emulaciones medidas): low shelf, campana media, campana aguda
struct MicCurve { float lowHz, lowDb, midHz, midDb, highHz, highDb; };
const MicCurve kMics[7] = {
    { 200,  1.0f,  4000,  1.5f, 10000,  2.0f },   // U87
    { 150, -1.0f,  5000,  1.0f, 12000,  4.5f },   // C12
    { 220,  2.5f,  3000,  1.5f,  9000,  0.5f },   // U47
    { 120, -2.0f,  3000,  2.5f,  9000, -1.0f },   // SM7B
    { 180, -3.0f,  5000,  4.5f, 12000, -4.0f },   // SM58
    { 250,  2.5f,  3000, -1.0f,  9000, -6.0f },   // R121
    { 200,  0.0f,  3000,  0.0f, 10000,  0.0f } }; // Plano
}

void FilterProcessor::prepare (double sampleRate)
{
    sr = sampleRate;
    for (auto& ch : filters)
        for (auto& f : ch)
            f.coefficients = juce::dsp::IIR::Coefficients<double>::makeAllPass (sr, 1000.0);
    cutoff.reset (sr / 32.0, 0.03);
    cutoff.setCurrentAndTargetValue (16000.0f);
    reset();
}

void FilterProcessor::reset() { for (auto& ch : filters) for (auto& f : ch) f.reset(); }

void FilterProcessor::update (const FilterSettings& s)
{
    using C = juce::dsp::IIR::ArrayCoefficients<double>;
    const double top = sr * 0.45;
    const double lp = std::min (top, (double) cutoff.getNextValue());
    const auto& m = kMics[juce::jlimit (0, 6, s.mic)];
    const std::array<std::array<double, 6>, kStages> c {
        C::makeHighPass (sr, s.hpFreq, 0.707),
        C::makeLowPass (sr, lp, s.reso),
        C::makePeakFilter (sr, 3500.0, 0.8, juce::Decibels::decibelsToGain ((double) (s.presence))),
        C::makeHighShelf (sr, std::min (top, 10000.0), 0.707,
                          juce::Decibels::decibelsToGain ((double) (s.air + m.highDb))),
        C::makeLowShelf (sr, m.lowHz, 0.707, juce::Decibels::decibelsToGain ((double) m.lowDb)),
        C::makePeakFilter (sr, std::min (top, (double) m.midHz), 0.9, juce::Decibels::decibelsToGain ((double) m.midDb)) };
    for (auto& ch : filters)
        for (size_t i = 0; i < kStages; ++i)
            *ch[i].coefficients = c[i];
}

void FilterProcessor::process (float* l, float* r, int n, const FilterSettings& s)
{
    cutoff.setTargetValue (s.cutoff);
    float* data[2] = { l, r };
    for (int done = 0; done < n;)
    {
        const int len = std::min (32, n - done);
        update (s);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = done; i < done + len; ++i)
            {
                double x = data[ch][i];
                for (size_t k = 0; k < kStages; ++k)
                {
                    const double y = filters[(size_t) ch][k].processSample (x);
                    if ((k == 0 && ! s.hpOn) || (k == 1 && ! s.lpOn)) continue;
                    x = y;
                }
                data[ch][i] = (float) x;
            }
        done += len;
    }
}
}
