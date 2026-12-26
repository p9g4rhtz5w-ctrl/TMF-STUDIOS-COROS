#pragma once
#include "VocalLayers.h"
#include "../DSP/ADSRProcessor.h"
#include "../DSP/ModulationProcessor.h"
#include <juce_dsp/juce_dsp.h>

namespace tmf
{
struct ChoirSettings
{
    LayerArray layers {};
    int ensemble = 16, polyphony = 8, vowelA = 0, vowelB = 3;
    bool monoVoice = false, legato = false, porta = false;
    float morph = 0, formantSemis = 0, breath = 0.2f, vibRate = 5, vibDepth = 0, humanize = 0, drift = 0,
          volVar = 0, bendSemis = 0, formantMod = 0, glide = 0.08f;
    juce::ADSR::Parameters adsr;
};

// Banco de 5 formantes en paralelo para una senal estereo
class FormantBank
{
public:
    void prepare (double sampleRate);
    void reset();
    void set (int vowelA, int vowelB, float morph, float shift, float brightness);
    void process (float& l, float& r);

private:
    double sr = 48000.0;
    std::array<juce::dsp::IIR::Filter<double>, 10> filters;
    std::array<double, 5> gains {};
};

// Instrumento vocal MIDI: sintesis fuente-filtro polifonica
class ChoirEngine
{
public:
    void prepare (double sampleRate);
    void reset();
    void noteOn (int note, float velocity, const ChoirSettings&);
    void noteOff (int note);
    void allNotesOff();
    void setSustainPedal (bool down);
    void render (float* l, float* r, int n, const ChoirSettings&);
    int activeNotes() const;

private:
    static constexpr int kNotes = 16, kSingers = 6, kBlock = 32;
    struct Singer { double phase = 0; SmoothRandom drift, level; float vibPhase = 0, inc = 0, gl = 0, gr = 0; };
    struct Note
    {
        int number = -1; bool held = false, pedal = false; float velocity = 0, pitch = 60, age = 0;
        unsigned long long order = 0;
        ADSRProcessor env;
        std::array<std::array<Singer, kSingers>, kNumLayers> singers;
    };
    void release (Note&);

    double sr = 48000.0;
    unsigned long long counter = 0;
    bool sustain = false;
    float lastPitch = -1.0f;
    std::array<Note, kNotes> notes;
    std::array<int, 16> stack {}; int stackSize = 0;    // notas pulsadas en modo mono
    std::array<FormantBank, kNumLayers> banks;
    juce::Random noise { 42 };
    std::array<std::array<float, kBlock>, kNumLayers> busL {}, busR {};
    std::array<float, kBlock> env {};
};
}
