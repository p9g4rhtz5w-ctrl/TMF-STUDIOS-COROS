#include "HarmonyEngine.h"

namespace tmf
{
static const int kScales[6][12] = {
    { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 8, 11 },
    { 0, 2, 3, 5, 7, 9, 10 }, { 0, 2, 4, 5, 7, 9, 10 }, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } };

float harmonyInterval (float midi, int key, int scale, int degrees)
{
    scale = juce::jlimit (0, 5, scale);
    const int size = scale == 5 ? 12 : 7;
    // En cromatica los "grados" se traducen a semitonos de tercera mayor y quinta justa
    if (scale == 5)
    {
        static const int semis[] = { 0, 2, 4, 5, 7, 9, 10 };
        const int a = std::abs (degrees);
        const int s = semis[a % 7] + 12 * (a / 7);
        return (float) (degrees < 0 ? -s : s);
    }
    const int note = (int) std::lround (midi);
    int rel = note - key;
    int oct = (int) std::floor (rel / 12.0);
    const int pc = rel - oct * 12;
    int idx = 0, best = 100;
    for (int i = 0; i <= size; ++i)
    {
        const int v = i == size ? 12 : kScales[scale][i];
        if (std::abs (v - pc) < best) { best = std::abs (v - pc); idx = i; }
    }
    if (idx == size) { idx = 0; ++oct; }
    const int base = oct * 12 + kScales[scale][idx];
    const int t = idx + degrees;
    const int to = (int) std::floor (t / (double) size);
    const int target = (oct + to) * 12 + kScales[scale][t - to * size];
    return (float) (target - base);
}

void HarmonyEngine::prepare (double sampleRate)
{
    sr = sampleRate;
    detector.prepare (sr);
    maxPeriod = (int) std::ceil (sr / 70.0);
    latency = maxPeriod * 4;
    input.assign (kSize, 0.0f);
    accL.assign (kSize, 0.0f);
    accR.assign (kSize, 0.0f);
    scratch.assign ((size_t) detector.windowSize(), 0.0f);
    reset();
}

void HarmonyEngine::reset()
{
    std::fill (input.begin(), input.end(), 0.0f);
    std::fill (accL.begin(), accL.end(), 0.0f);
    std::fill (accR.begin(), accR.end(), 0.0f);
    written = 0; lastMark = 0; numMarks = 0; sinceDetect = 0; f0 = 0.0f;
    for (int i = 0; i < kMaxSingers; ++i)
    {
        auto& s = singers[(size_t) i];
        s.next = 0;
        s.drift.seed (1000 + i);
        s.level.seed (2000 + i);
        s.vibPhase = singerTraits (i).vibPhase * 3.14159f;
    }
}

float HarmonyEngine::read (double pos) const
{
    const long long i = (long long) std::floor (pos);
    const float fr = (float) (pos - (double) i);
    const float a = input[(size_t) (i & kMask)], b = input[(size_t) ((i + 1) & kMask)];
    return a + (b - a) * fr;
}

void HarmonyEngine::placeMarks()
{
    for (;;)
    {
        const bool voiced = f0 > 0.0f;
        const double period = voiced ? juce::jlimit (sr / 1100.0, (double) maxPeriod, sr / f0) : sr / 200.0;
        const double guess = lastMark + period;
        const int radius = voiced ? (int) (period * 0.2) : 0;
        if (guess + radius + 2 >= (double) written) return;

        double pos = guess;
        if (voiced && numMarks > 0)
        {
            // Maxima correlacion con el periodo anterior: marcas coherentes en fase
            const int half = (int) (period * 0.5);
            float best = -1.0e30f;
            for (int d = -radius; d <= radius; ++d)
            {
                float c = 0.0f;
                for (int k = -half; k < half; k += 4)
                    c += read (guess + d + k) * read (lastMark + k);
                if (c > best) { best = c; pos = guess + d; }
            }
        }
        marks[(size_t) (numMarks % kMarks)] = { pos, (float) period, voiced };
        ++numMarks;
        lastMark = pos;
    }
}

HarmonyEngine::Mark HarmonyEngine::nearestMark (double pos) const
{
    Mark best { pos, (float) (sr / 200.0), false };
    double dist = 1.0e18;
    for (int k = numMarks - 1; k >= 0 && k >= numMarks - kMarks; --k)
    {
        const auto& m = marks[(size_t) (k % kMarks)];
        const double d = std::abs (m.pos - pos);
        if (d < dist) { dist = d; best = m; }
        else if (m.pos < pos) break;
    }
    return best;
}

void HarmonyEngine::process (const float* in, float* dry, float* outL, float* outR, int n, const HarmonySettings& s)
{
    for (int done = 0; done < n;)
    {
        const int len = std::min (kHop, n - done);
        chunk (in + done, dry + done, outL + done, outR + done, len, s);
        done += len;
    }
}

void HarmonyEngine::chunk (const float* in, float* dry, float* outL, float* outR, int n, const HarmonySettings& s)
{
    for (int i = 0; i < n; ++i)
        input[(size_t) ((written + i) & kMask)] = in[i];
    written += n;
    sinceDetect += n;

    const int w = detector.windowSize();
    if (sinceDetect >= kHop && written >= w)
    {
        sinceDetect = 0;
        for (int i = 0; i < w; ++i)
            scratch[(size_t) i] = input[(size_t) ((written - w + i) & kMask)];
        f0 = detector.detect (scratch.data());
    }
    placeMarks();

    const long long outPos = written - n - latency;
    const double outEnd = (double) (outPos + n);
    const int maxHalf = (int) (maxPeriod * 1.45);

    std::array<int, kNumLayers> active {};
    int numLayers = 0;
    for (int l = 0; l < kNumLayers; ++l)
        if (s.layers[(size_t) l].on) active[(size_t) numLayers++] = l;

    const int numParts = std::max (1, s.numParts);
    const int count = numLayers == 0 ? 0 : juce::jlimit (1, kMaxSingers, std::max ({ s.ensemble, numParts, numLayers }));
    const float norm = count > 0 ? 1.0f / std::sqrt ((float) count) : 0.0f;
    const float formantBase = std::pow (2.0f, s.formantSemis / 12.0f);

    for (int i = 0; i < count; ++i)
    {
        auto& v = singers[(size_t) i];
        const int layer = active[(size_t) (i % numLayers)];
        const auto& L = s.layers[(size_t) layer];
        const auto part = s.parts[(size_t) ((i + i / numLayers) % numParts)];
        const auto tr = singerTraits (i);
        const double delay = (0.5 + 0.5 * tr.time) * 0.035 * sr * s.humanize;
        if (v.next < (double) outPos - maxHalf) v.next = (double) outPos + i * 37 % maxPeriod;

        while (v.next < outEnd + maxHalf)
        {
            const Mark m = nearestMark (v.next - delay);
            const float ta = m.period;
            const float dt = ta / (float) sr;
            float ratio = 1.0f;
            if (m.voiced)
            {
                const float midi = 69.0f + 12.0f * std::log2 ((float) (sr / ta) / 440.0f);
                const float vibRate = s.vibRate * (1.0f + 0.12f * tr.vibRate);
                v.vibPhase = std::fmod (v.vibPhase + juce::MathConstants<float>::twoPi * vibRate * dt, juce::MathConstants<float>::twoPi);
                const float cents = L.tune + L.detune * tr.pitch + s.drift * v.drift.next (dt, 0.7f)
                                  + s.vibDepth * std::sin (v.vibPhase);
                const float semis = harmonyInterval (midi, s.key, s.scale, part.degree)
                                  + 12.0f * (float) (part.octave + L.octave) + cents / 100.0f + s.bendSemis;
                ratio = juce::jlimit (0.25f, 4.0f, std::pow (2.0f, semis / 12.0f));
            }
            const float formant = m.voiced ? juce::jlimit (0.7f, 1.45f, formantBase * layerCharacter (layer).formant
                                             * (1.0f + 0.03f * tr.level * s.humanize) * (1.0f + 0.12f * s.formantMod)) : 1.0f;
            const int half = std::max (8, std::min (maxHalf, (int) (ta / formant)));
            const float level = L.gain * norm * (1.0f + s.volVar * 0.6f * v.level.next (dt, 1.3f) + s.volVar * 0.3f * tr.level)
                              * juce::jmin (2.0f, formant / ratio);
            const float pan = juce::jlimit (-1.0f, 1.0f, L.pan + (count > 1 ? tr.pan * 0.6f : 0.0f));
            const float angle = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            const float gl = level * std::cos (angle), gr = level * std::sin (angle);

            const long long centre = (long long) std::llround (v.next);
            for (int k = -half; k < half; ++k)
            {
                const long long t = centre + k;
                if (t < outPos || t < 0) continue;
                const double src = m.pos + k * formant;
                if (src < 0 || src >= (double) (written - 1)) continue;
                const float win = 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) k / (float) half);
                const float x = read (src) * win;
                accL[(size_t) (t & kMask)] += x * gl;
                accR[(size_t) (t & kMask)] += x * gr;
            }
            v.next += ta / ratio;
        }
    }

    for (int i = 0; i < n; ++i)
    {
        const long long t = outPos + i;
        if (t < 0) { dry[i] = outL[i] = outR[i] = 0.0f; continue; }
        const auto idx = (size_t) (t & kMask);
        dry[i] = input[idx];
        outL[i] = accL[idx];
        outR[i] = accR[idx];
        accL[idx] = accR[idx] = 0.0f;
    }
}
}
