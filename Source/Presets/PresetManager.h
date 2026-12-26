#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace tmf
{
struct Preset
{
    juce::String name, category;
    std::vector<std::pair<juce::String, float>> values;   // solo lo que difiere del valor por defecto
    juce::File file;                                      // vacio = preset de fabrica
};

class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState&);
    static juce::StringArray categories();
    static juce::File userFolder();

    void refresh();
    const std::vector<Preset>& all() const { return presets; }
    int currentIndex() const;
    juce::String currentName() const { return name; }
    void setCurrentName (const juce::String& n) { name = n; }

    bool apply (int index);
    void next (int step);
    bool save (const juce::String& presetName, const juce::String& category, const juce::File& folder = userFolder());
    bool loadFromFile (const juce::File&);
    bool removeCurrent();
    void resetToDefaults();
    bool writeFile (const Preset&, const juce::File&) const;

private:
    static bool readFile (const juce::File&, Preset&);
    void set (const juce::String& id, float value);
    juce::AudioProcessorValueTreeState& state;
    std::vector<Preset> presets;
    juce::String name { "Inicial" };
};
}
