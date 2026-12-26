#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace tmf
{
constexpr int kNumLayers = 9;
extern const char* const kLayerNames[kNumLayers];
juce::String layerId (int layer, const char* suffix);

juce::StringArray keyNames();
juce::StringArray scaleNames();
juce::StringArray chordModelNames();
juce::StringArray micNames();
juce::StringArray vowelNames();
juce::StringArray reverbTypeNames();
juce::StringArray divisionNames();

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
}
