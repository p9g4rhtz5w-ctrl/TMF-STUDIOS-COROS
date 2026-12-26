#pragma once
#include "PitchDetector.h"
#include "VocalLayers.h"
#include "../DSP/ModulationProcessor.h"
#include <vector>

namespace tmf
{
// Intervalo de una parte: grados de la escala y octavas
struct Part { int degree = 0, octave = 0; };

struct HarmonySettings
{
    int key = 9, scale = 0, ensemble = 16;
    std::array<Part, 16> parts {};
    int numParts = 1;
    LayerArray layers {};
    float formantSemis = 0, vibRate = 5, vibDepth = 0, humanize = 0, drift = 0, volVar = 0, bendSemis = 0, formantMod = 0;
};

// Nota (MIDI) resultante de mover 'midi' un numero de grados dentro de la escala
float harmonyInterval (float midi, int key, int scale, int degrees);

// Armonizador TD-PSOLA en tiempo real. Entrada mono, salida: voz seca y coro estereo,
// ambos retrasados latencySamples().
class HarmonyEngine
{
public:
    static constexpr int kMaxSingers = 48;
    void prepare (double sampleRate);
    void reset();
    int latencySamples() const { return latency; }
    void process (const float* in, float* dry, float* outL, float* outR, int n, const HarmonySettings&);
    float detectedHz() const { return f0; }

private:
    static constexpr int kSize = 1 << 16, kMask = kSize - 1, kHop = 256, kMarks = 512;
    struct Mark { double pos; float period; bool voiced; };
    struct Singer { double next = 0; SmoothRandom drift, level; float vibPhase = 0; };

    void chunk (const float* in, float* dry, float* outL, float* outR, int n, const HarmonySettings&);
    void placeMarks();
    Mark nearestMark (double pos) const;
    float read (double pos) const;

    double sr = 48000.0, lastMark = 0;
    long long written = 0;
    int latency = 2744, maxPeriod = 686, sinceDetect = 0, numMarks = 0;
    float f0 = 0.0f;
    PitchDetector detector;
    std::vector<float> input, accL, accR, scratch;
    std::array<Mark, kMarks> marks {};
    std::array<Singer, kMaxSingers> singers;
};
}
