#include "VocalLayers.h"

namespace tmf
{
const LayerCharacter& layerCharacter (int layer)
{
    //                                     SOP            ALTO           TENOR          BASS           LOW
    static const LayerCharacter c[] = { { 1.17f, 1.0f }, { 1.08f, 0.85f }, { 0.97f, 0.8f }, { 0.86f, 0.55f }, { 0.92f, 0.45f },
    //                                     MID            HIGH           MALE           FEMALE
                                        { 1.0f, 0.75f }, { 1.1f, 1.0f },  { 0.88f, 0.65f }, { 1.14f, 0.9f } };
    return c[juce::jlimit (0, kNumLayers - 1, layer)];
}

SingerTraits singerTraits (int index)
{
    juce::Random r ((juce::int64) (index + 1) * 7919);
    auto v = [&r] { return r.nextFloat() * 2.0f - 1.0f; };
    for (int i = 0; i < 4; ++i) r.nextFloat();
    SingerTraits t;
    t.pitch = v(); t.level = v(); t.pan = v(); t.time = v(); t.vibRate = v(); t.vibPhase = v();
    return t;
}

LayerPointerArray findLayers (const juce::AudioProcessorValueTreeState& s)
{
    LayerPointerArray p;
    for (int l = 0; l < kNumLayers; ++l)
    {
        auto get = [&] (const char* id) { return s.getRawParameterValue (layerId (l, id)); };
        p[(size_t) l] = { get ("on"), get ("vol"), get ("mix"), get ("pan"), get ("tune"), get ("detune"), get ("oct") };
    }
    return p;
}

LayerArray readLayers (const LayerPointerArray& p)
{
    LayerArray a;
    for (size_t l = 0; l < kNumLayers; ++l)
    {
        auto& x = a[l];
        x.on = p[l].on->load() > 0.5f;
        x.gain = p[l].vol->load() * p[l].mix->load();
        x.pan = p[l].pan->load();
        x.tune = p[l].tune->load();
        x.detune = p[l].detune->load();
        x.octave = (int) std::lround (p[l].oct->load());
    }
    return a;
}
}
