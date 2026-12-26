#include "ChoirEngine.h"

namespace tmf
{
namespace
{
struct Vowel { float f[5]; float db[5]; };
const Vowel kVowels[8] = {
    { {  700, 1150, 2900, 3900, 4950 }, {  0,  -6, -20, -26, -40 } },  // A
    { {  500, 1750, 2450, 3350, 4950 }, {  0, -10, -16, -24, -36 } },  // E
    { {  300, 2100, 2900, 3500, 4950 }, {  0, -13, -17, -24, -36 } },  // I
    { {  450,  800, 2830, 3800, 4950 }, {  0,  -9, -24, -30, -45 } },  // O
    { {  325,  700, 2700, 3800, 4950 }, {  0, -12, -28, -34, -48 } },  // U
    { {  260, 1100, 2300, 3200, 4500 }, {  0, -26, -38, -46, -55 } },  // MMM
    { {  350,  640, 2550, 3400, 4700 }, {  0,  -8, -30, -38, -50 } },  // OOH
    { {  760, 1220, 2750, 3700, 4900 }, {  0,  -4, -16, -22, -34 } } };// AHH
const float kBandwidth[5] = { 90, 110, 150, 200, 260 };

// Correccion de aliasing para el diente de sierra
float polyBlep (double t, double dt)
{
    if (t < dt)       { t /= dt;             return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt;  return (float) (t * t + t + t + 1.0); }
    return 0.0f;
}
}

void FormantBank::prepare (double sampleRate)
{
    sr = sampleRate;
    for (auto& f : filters) f.coefficients = juce::dsp::IIR::Coefficients<double>::makeBandPass (sr, 1000.0, 5.0);
    reset();
}
void FormantBank::reset() { for (auto& f : filters) f.reset(); }

void FormantBank::set (int a, int b, float morph, float shift, float brightness)
{
    const auto& va = kVowels[juce::jlimit (0, 7, a)];
    const auto& vb = kVowels[juce::jlimit (0, 7, b)];
    for (int i = 0; i < 5; ++i)
    {
        const double hz = juce::jlimit (60.0, sr * 0.45, (double) ((va.f[i] + (vb.f[i] - va.f[i]) * morph) * shift));
        const float db = va.db[i] + (vb.db[i] - va.db[i]) * morph + (i > 1 ? (brightness - 1.0f) * 12.0f : 0.0f);
        const double q = hz / (kBandwidth[i] * 1.2);
        const auto c = juce::dsp::IIR::ArrayCoefficients<double>::makeBandPass (sr, hz, q);
        *filters[(size_t) i].coefficients = c;       // sin reservar memoria
        *filters[(size_t) i + 5].coefficients = c;
        gains[(size_t) i] = juce::Decibels::decibelsToGain ((double) db);
    }
}

void FormantBank::process (float& l, float& r)
{
    double ol = 0, orr = 0;
    for (size_t i = 0; i < 5; ++i)
    {
        ol  += filters[i].processSample (l) * gains[i];
        orr += filters[i + 5].processSample (r) * gains[i];
    }
    l = (float) ol; r = (float) orr;
}

void ChoirEngine::prepare (double sampleRate)
{
    sr = sampleRate;
    for (auto& b : banks) b.prepare (sr);
    for (auto& n : notes) n.env.prepare (sr);
    reset();
}

void ChoirEngine::reset()
{
    for (auto& n : notes) { n.number = -1; n.held = n.pedal = false; n.env.reset(); }
    for (auto& b : banks) b.reset();
    stackSize = 0; sustain = false; lastPitch = -1.0f;
    counter = 0;
    noise.setSeed (42);
}

int ChoirEngine::activeNotes() const
{
    int c = 0;
    for (auto& n : notes) c += n.number >= 0 ? 1 : 0;
    return c;
}

void ChoirEngine::noteOn (int note, float velocity, const ChoirSettings& s)
{
    if (s.monoVoice)
    {
        auto& v = notes[0];
        const bool overlapping = stackSize > 0 && v.number >= 0;
        if (stackSize < (int) stack.size()) stack[(size_t) stackSize++] = note;
        if (overlapping) { v.number = note; v.velocity = velocity; if (! s.legato) v.env.noteOn(); return; }
    }
    Note* target = &notes[0];
    if (! s.monoVoice)
    {
        const int limit = juce::jlimit (1, kNotes, s.polyphony);
        target = nullptr;
        for (auto& n : notes) if (n.number == note) target = &n;
        if (target == nullptr && activeNotes() < limit)
            for (auto& n : notes) if (n.number < 0) { target = &n; break; }
        if (target == nullptr)                       // robar la mas antigua, primero las soltadas
            for (auto& n : notes)
                if (n.number >= 0 && (target == nullptr || (! n.held && target->held)
                                      || (n.held == target->held && n.order < target->order)))
                    target = &n;
    }
    const bool fresh = target->number < 0;
    target->number = note;
    target->velocity = velocity;
    target->held = true; target->pedal = false;
    target->order = ++counter;
    target->pitch = (s.porta && lastPitch >= 0.0f) ? lastPitch : (float) note;
    if (fresh)
    {
        target->age = 0;
        juce::Random r ((juce::int64) counter * 131);
        for (int l = 0; l < kNumLayers; ++l)
            for (int k = 0; k < kSingers; ++k)
            {
                auto& g = target->singers[(size_t) l][(size_t) k];
                g.phase = r.nextDouble();
                g.vibPhase = r.nextFloat() * juce::MathConstants<float>::twoPi;
                g.drift.seed ((int) counter * 97 + l * 11 + k);
                g.level.seed ((int) counter * 89 + l * 13 + k);
            }
    }
    target->env.setParameters (s.adsr);
    target->env.noteOn();
    lastPitch = (float) note;
}

void ChoirEngine::release (Note& n)
{
    n.held = false;
    if (sustain) n.pedal = true; else n.env.noteOff();
}

void ChoirEngine::noteOff (int note)
{
    int w = 0;
    for (int i = 0; i < stackSize; ++i) if (stack[(size_t) i] != note) stack[(size_t) w++] = stack[(size_t) i];
    const bool monoStack = stackSize > 0;
    stackSize = w;
    for (auto& n : notes)
        if (n.number == note && n.held)
        {
            if (monoStack && stackSize > 0) n.number = stack[(size_t) stackSize - 1];  // vuelve a la nota anterior
            else release (n);
        }
}

void ChoirEngine::setSustainPedal (bool down)
{
    sustain = down;
    if (! down) for (auto& n : notes) if (n.pedal) { n.pedal = false; n.env.noteOff(); }
}

void ChoirEngine::allNotesOff()
{
    stackSize = 0; sustain = false;
    for (auto& n : notes) if (n.number >= 0) { n.held = n.pedal = false; n.env.noteOff(); }
}

void ChoirEngine::render (float* outL, float* outR, int total, const ChoirSettings& s)
{
    std::array<int, kNumLayers> active {};
    int numLayers = 0;
    for (int l = 0; l < kNumLayers; ++l)
        if (s.layers[(size_t) l].on) active[(size_t) numLayers++] = l;
    const int perLayer = numLayers > 0 ? juce::jlimit (1, kSingers, (s.ensemble + numLayers - 1) / numLayers) : 0;
    const float norm = numLayers > 0 ? 0.5f / std::sqrt ((float) (perLayer * numLayers)) : 0.0f;

    for (int done = 0; done < total;)
    {
        const int n = std::min (kBlock, total - done);
        const float dt = (float) n / (float) sr;
        for (int a = 0; a < numLayers; ++a)
        {
            busL[(size_t) active[(size_t) a]].fill (0); busR[(size_t) active[(size_t) a]].fill (0);
        }

        for (auto& note : notes)
        {
            if (note.number < 0) continue;
            note.env.setParameters (s.adsr);
            for (int i = 0; i < n; ++i) env[(size_t) i] = note.env.next() * note.velocity;
            const float coef = 1.0f - std::exp (-dt / (std::max (0.005f, s.glide) / 3.0f));
            note.pitch += s.porta || (s.monoVoice && s.legato) ? ((float) note.number - note.pitch) * coef
                                                               : (float) note.number - note.pitch;
            note.age += dt;
            const float vibFade = juce::jlimit (0.0f, 1.0f, (note.age - 0.15f) / 0.5f);

            for (int a = 0; a < numLayers; ++a)
            {
                const int l = active[(size_t) a];
                const auto& L = s.layers[(size_t) l];
                for (int k = 0; k < perLayer; ++k)
                {
                    auto& g = note.singers[(size_t) l][(size_t) k];
                    const auto tr = singerTraits (l * kSingers + k);
                    g.vibPhase = std::fmod (g.vibPhase + juce::MathConstants<float>::twoPi * s.vibRate * (1.0f + 0.12f * tr.vibRate) * dt,
                                            juce::MathConstants<float>::twoPi);
                    const float cents = L.tune + L.detune * tr.pitch + s.drift * g.drift.next (dt, 0.7f)
                                      + s.vibDepth * vibFade * std::sin (g.vibPhase);
                    const float midi = note.pitch + 12.0f * (float) L.octave + s.bendSemis + cents / 100.0f;
                    g.inc = (float) juce::jlimit (0.0, 0.45, 440.0 * std::pow (2.0, (midi - 69.0) / 12.0) / sr);
                    const float level = L.gain * norm * (1.0f + s.volVar * 0.6f * g.level.next (dt, 1.3f) + s.volVar * 0.3f * tr.level);
                    const float angle = (juce::jlimit (-1.0f, 1.0f, L.pan + (perLayer > 1 ? tr.pan * 0.6f : 0.0f)) + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
                    g.gl = level * std::cos (angle); g.gr = level * std::sin (angle);

                    // Entrada escalonada de cada cantante
                    const float onset = (0.5f + 0.5f * tr.time) * 0.06f * s.humanize;
                    const float entry = juce::jlimit (0.0f, 1.0f, (note.age - onset) / 0.01f);
                    for (int i = 0; i < n; ++i)
                    {
                        g.phase += g.inc; if (g.phase >= 1.0) g.phase -= 1.0;
                        const float saw = (float) (2.0 * g.phase - 1.0) - polyBlep (g.phase, g.inc);
                        const float x = (saw + s.breath * 0.6f * (noise.nextFloat() * 2.0f - 1.0f)) * env[(size_t) i] * entry;
                        busL[(size_t) l][(size_t) i] += x * g.gl;
                        busR[(size_t) l][(size_t) i] += x * g.gr;
                    }
                }
            }
            if (! note.env.isActive()) note.number = -1;
        }

        for (int i = 0; i < n; ++i) outL[done + i] = outR[done + i] = 0.0f;
        for (int a = 0; a < numLayers; ++a)
        {
            const int l = active[(size_t) a];
            const auto& ch = layerCharacter (l);
            const float shift = ch.formant * std::pow (2.0f, s.formantSemis / 12.0f) * (1.0f + 0.12f * s.formantMod);
            banks[(size_t) l].set (s.vowelA, s.vowelB, s.morph, shift, ch.brightness);
            for (int i = 0; i < n; ++i)
            {
                float x = busL[(size_t) l][(size_t) i], y = busR[(size_t) l][(size_t) i];
                banks[(size_t) l].process (x, y);
                outL[done + i] += x * 2.0f;
                outR[done + i] += y * 2.0f;
            }
        }
        done += n;
    }
}
}
