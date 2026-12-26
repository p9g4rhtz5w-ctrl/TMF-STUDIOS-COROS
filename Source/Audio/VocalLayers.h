#pragma once
#include "../Parameters.h"
#include <array>

namespace tmf
{
struct LayerState
{
    bool on = false;
    float gain = 0.0f, pan = 0.0f, tune = 0.0f, detune = 0.0f;
    int octave = 0;
};

// Caracter fijo de cada seccion: escala de formantes (tracto vocal) y rango.
struct LayerCharacter { float formant; float brightness; };
const LayerCharacter& layerCharacter (int layer);

// Rasgos propios y repetibles de cada cantante, todos en -1..1
struct SingerTraits { float pitch, level, pan, time, vibRate, vibPhase; };
SingerTraits singerTraits (int index);

using LayerArray = std::array<LayerState, kNumLayers>;
// Punteros a los parametros: se resuelven una vez, nunca en el hilo de audio
struct LayerPointers { std::atomic<float> *on, *vol, *mix, *pan, *tune, *detune, *oct; };
using LayerPointerArray = std::array<LayerPointers, kNumLayers>;
LayerPointerArray findLayers (const juce::AudioProcessorValueTreeState&);
LayerArray readLayers (const LayerPointerArray&);
}
