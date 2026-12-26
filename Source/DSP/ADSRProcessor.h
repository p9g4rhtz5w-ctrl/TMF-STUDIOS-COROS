#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace tmf
{
class ADSRProcessor
{
public:
    void prepare (double sampleRate)   { adsr.setSampleRate (sampleRate); }
    void setParameters (const juce::ADSR::Parameters& p);
    void noteOn()                      { adsr.noteOn(); }
    void noteOff()                     { adsr.noteOff(); }
    void reset()                       { adsr.reset(); }
    float next()                       { return adsr.getNextSample(); }
    bool isActive() const              { return adsr.isActive(); }
    // Modo voz: la compuerta se abre con la senal de entrada
    void gate (bool open)              { if (open != gateOpen) { gateOpen = open; open ? noteOn() : noteOff(); } }

private:
    juce::ADSR adsr;
    juce::ADSR::Parameters current { -1, -1, -1, -1 };
    bool gateOpen = false;
};
}
