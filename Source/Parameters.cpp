#include "Parameters.h"

namespace tmf
{
const char* const kLayerNames[kNumLayers] = { "SOPRANO", "ALTO", "TENOR", "BASS", "LOW", "MID", "HIGH", "MALE", "FEMALE" };

juce::String layerId (int layer, const char* suffix) { return "layer" + juce::String (layer) + "_" + suffix; }

static juce::String u (const char* s) { return juce::String::fromUTF8 (s); }

juce::StringArray keyNames()       { return { "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" }; }
juce::StringArray scaleNames()     { return { "Mayor", "Menor", u ("Menor arm\xc3\xb3nica"), u ("D\xc3\xb3rica"), "Mixolidia", u ("Crom\xc3\xa1tica") }; }
juce::StringArray chordModelNames(){ return { u ("G\xc3\xb3spel"), "Pop", u ("\xc3\x89pico"), "Latino", "Urbano", u ("Un\xc3\xadsono"), "Manual" }; }
juce::StringArray micNames()       { return { "U87", "C12", "U47", "SM7B", "SM58", "R121", "Plano" }; }
juce::StringArray vowelNames()     { return { "A", "E", "I", "O", "U", "MMM", "OOH", "AHH" }; }
juce::StringArray reverbTypeNames(){ return { "Hall", "Cathedral", "Chamber", "Plate" }; }
juce::StringArray divisionNames()  { return { "1/1", "1/2", "1/4", "1/4 T", "1/8 .", "1/8", "1/8 T", "1/16" }; }

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto f = [&p] (const String& id, const String& name, float lo, float hi, float def, const String& unit = {}, float skewMid = 0.0f)
    {
        NormalisableRange<float> r (lo, hi, 0.001f);
        if (skewMid > 0.0f) r.setSkewForCentre (skewMid);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                     AudioParameterFloatAttributes().withLabel (unit)
                        .withStringFromValueFunction ([] (float v, int) { return String (v, std::abs (v) >= 100.0f ? 0 : 2); })));
    };
    auto b = [&p] (const String& id, const String& name, bool def)
    { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto c = [&p] (const String& id, const String& name, const StringArray& items, int def)
    { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto i = [&p] (const String& id, const String& name, int lo, int hi, int def)
    { p.push_back (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def)); };

    // Armonia (pantalla principal)
    c ("key", "Tono", keyNames(), 9);
    c ("scale", "Escala", scaleNames(), 0);
    c ("chord", "Modelo de acordes", chordModelNames(), 0);
    c ("mic", "Microfono", micNames(), 0);
    b ("octUp", "Octava arriba", false);   b ("octDown", "Octava abajo", false);
    b ("thirdUp", "Tercera arriba", false); b ("thirdDown", "Tercera abajo", false);
    b ("fifthUp", "Quinta arriba", false);  b ("fifthDown", "Quinta abajo", false);
    b ("mono", "Salida mono", false);
    i ("ensemble", "Ensemble (cantantes)", 1, 48, 16);
    f ("dry", "Voz principal", 0.0f, 1.5f, 1.0f);
    f ("choir", "Nivel del coro", 0.0f, 1.5f, 0.8f);
    b ("hostSync", "Sincronizar con el DAW", false);

    // Capas
    const bool  on[kNumLayers]  = { true, true, true, false, false, false, false, false, false };
    const float pan[kNumLayers] = { -0.5f, 0.45f, -0.2f, 0.15f, 0.0f, 0.0f, 0.0f, -0.35f, 0.35f };
    const int   oct[kNumLayers] = { 0, 0, 0, -1, -1, 0, 1, 0, 0 };
    for (int l = 0; l < kNumLayers; ++l)
    {
        const String n = kLayerNames[l];
        b (layerId (l, "on"), n + " activa", on[l]);
        f (layerId (l, "vol"), n + " volumen", 0.0f, 1.5f, 1.0f);
        f (layerId (l, "pan"), n + " panorama", -1.0f, 1.0f, pan[l]);
        f (layerId (l, "tune"), n + " afinacion", -100.0f, 100.0f, 0.0f, "cent");
        i (layerId (l, "oct"), n + " octava", -2, 2, oct[l]);
        f (layerId (l, "detune"), n + " desafinacion", 0.0f, 50.0f, 9.0f, "cent");
        f (layerId (l, "mix"), n + " mezcla", 0.0f, 1.0f, 1.0f);
    }

    // Vocales y formantes
    c ("vowelA", "Vocal A", vowelNames(), 0);
    c ("vowelB", "Vocal B", vowelNames(), 3);
    f ("vowelMorph", "Morphing vocal", 0.0f, 1.0f, 0.0f);
    f ("formant", "Formantes", -12.0f, 12.0f, 0.0f, "st");
    f ("vowelAmount", "Vocal en modo voz", 0.0f, 1.0f, 0.0f);
    f ("breath", "Aire de la voz sintetica", 0.0f, 1.0f, 0.2f);

    // ADSR
    f ("attack", "Attack", 0.001f, 5.0f, 0.12f, "s", 0.5f);
    f ("decay", "Decay", 0.001f, 5.0f, 0.4f, "s", 0.5f);
    f ("sustain", "Sustain", 0.0f, 1.0f, 0.85f);
    f ("release", "Release", 0.005f, 8.0f, 0.6f, "s", 1.0f);

    // Filtros
    b ("hpOn", "High pass", true);  f ("hpFreq", "High pass frecuencia", 20.0f, 1000.0f, 70.0f, "Hz", 150.0f);
    b ("lpOn", "Low pass", true);   f ("cutoff", "Cutoff", 200.0f, 20000.0f, 16000.0f, "Hz", 2500.0f);
    f ("reso", "Resonance", 0.5f, 8.0f, 0.707f, {}, 1.5f);
    f ("air", "Air", -12.0f, 12.0f, 0.0f, "dB");
    f ("presence", "Presence", -12.0f, 12.0f, 0.0f, "dB");

    // Modulacion y humanizacion
    f ("vibRate", "Vibrato rate", 0.1f, 10.0f, 5.4f, "Hz");
    f ("vibDepth", "Vibrato depth", 0.0f, 100.0f, 14.0f, "cent");
    f ("humanize", "Humanize", 0.0f, 1.0f, 0.5f);
    f ("drift", "Pitch drift", 0.0f, 50.0f, 7.0f, "cent");
    f ("volVar", "Volume variation", 0.0f, 1.0f, 0.25f);
    f ("lfoRate", "LFO rate", 0.02f, 15.0f, 0.3f, "Hz", 1.0f);
    f ("lfoDepth", "LFO depth (filtro)", 0.0f, 1.0f, 0.0f);
    f ("formantMod", "Formant modulation", 0.0f, 1.0f, 0.0f);

    // Efectos
    b ("revOn", "Reverb", true);  c ("revType", "Reverb tipo", reverbTypeNames(), 0);
    f ("revSize", "Reverb size", 0.0f, 1.0f, 0.6f);
    f ("revDecay", "Reverb decay", 0.2f, 12.0f, 2.4f, "s", 2.5f);
    f ("revDamp", "Reverb damping", 0.0f, 1.0f, 0.4f);
    f ("revMix", "Reverb mix", 0.0f, 1.0f, 0.22f);
    b ("dlyOn", "Delay", false);
    f ("dlyTime", "Delay time", 20.0f, 2000.0f, 350.0f, "ms", 400.0f);
    b ("dlySync", "Delay sync BPM", true);
    c ("dlyDiv", "Delay division", divisionNames(), 2);
    f ("dlyFb", "Delay feedback", 0.0f, 0.92f, 0.3f);
    f ("dlyMix", "Delay mix", 0.0f, 1.0f, 0.2f);
    b ("choOn", "Chorus", false);
    f ("choRate", "Chorus rate", 0.05f, 8.0f, 0.8f, "Hz", 1.0f);
    f ("choDepth", "Chorus depth", 0.0f, 1.0f, 0.4f);
    f ("choWidth", "Chorus width", 0.0f, 1.0f, 0.8f);
    f ("choMix", "Chorus mix", 0.0f, 1.0f, 0.35f);
    b ("satOn", "Saturation", false);
    f ("satDrive", "Drive", 0.0f, 24.0f, 6.0f, "dB");
    f ("satWarm", "Warmth", 0.0f, 1.0f, 0.4f);
    f ("satOut", "Saturation output", -24.0f, 12.0f, 0.0f, "dB");

    // Interpretacion y salida
    f ("bend", "Pitch bend", -1.0f, 1.0f, 0.0f);
    i ("bendRange", "Rango pitch bend", 1, 12, 2);
    f ("modWheel", "Mod wheel", 0.0f, 1.0f, 0.0f);
    i ("polyphony", "Polyphony", 1, 16, 8);
    b ("monoVoice", "Mono (una nota)", false);
    b ("legato", "Legato", false);
    b ("porta", "Portamento", false);
    f ("glide", "Glide", 0.005f, 2.0f, 0.08f, "s", 0.2f);
    f ("pan", "Pan", -1.0f, 1.0f, 0.0f);
    f ("width", "Stereo width", 0.0f, 2.0f, 1.0f);
    f ("master", "Master volume", -48.0f, 12.0f, 0.0f, "dB");
    b ("limiter", "Limiter", true);
    b ("clipper", "Soft clipper", false);

    return { p.begin(), p.end() };
}
}
