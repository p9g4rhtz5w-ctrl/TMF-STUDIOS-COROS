#include "ADSRProcessor.h"

namespace tmf
{
void ADSRProcessor::setParameters (const juce::ADSR::Parameters& p)
{
    if (p.attack != current.attack || p.decay != current.decay || p.sustain != current.sustain || p.release != current.release)
    {
        current = p;
        adsr.setParameters (p);
    }
}
}
