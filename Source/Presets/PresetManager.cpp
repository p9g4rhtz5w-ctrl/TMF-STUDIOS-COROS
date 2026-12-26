#include "PresetManager.h"
#include "../Parameters.h"

namespace tmf
{
namespace
{
using Values = std::vector<std::pair<juce::String, float>>;

// capas activas como mascara de bits: SOP=1 ALT=2 TEN=4 BAS=8 LOW=16 MID=32 HIGH=64 MALE=128 FEM=256
Preset make (const char* name, const char* category, int layers, int chord, Values v)
{
    for (int l = 0; l < kNumLayers; ++l) v.push_back ({ layerId (l, "on"), (layers >> l) & 1 ? 1.0f : 0.0f });
    v.push_back ({ "chord", (float) chord });
    return { juce::String::fromUTF8 (name), category, v, {} };
}

std::vector<Preset> factory()
{
    return {
    make ("Inicial", "MIXED CHOIR", 7, 0, {}),
    make ("Domingo de Gloria", "GOSPEL", 7 | 256, 0, { {"ensemble",24}, {"vibDepth",26}, {"vibRate",5.8f}, {"vowelB",7}, {"vowelMorph",0.5f}, {"attack",0.06f}, {"release",0.5f}, {"presence",2.5f}, {"revType",2}, {"revDecay",1.8f}, {"revMix",0.2f}, {"satOn",1}, {"satDrive",4} }),
    make ("Muralla Heroica", "EPIC CHOIR", 1|2|4|8, 2, { {"ensemble",48}, {"humanize",0.7f}, {"attack",0.25f}, {"release",1.8f}, {"air",2}, {"revType",1}, {"revSize",0.9f}, {"revDecay",5.5f}, {"revMix",0.35f}, {"width",1.4f} }),
    make ("Horizonte de Pelicula", "CINEMATIC", 1|2|4|16, 2, { {"ensemble",40}, {"attack",0.9f}, {"release",2.8f}, {"vowelA",3}, {"vowelB",0}, {"lfoRate",0.12f}, {"lfoDepth",0.18f}, {"cutoff",9000}, {"revType",0}, {"revDecay",6}, {"revMix",0.38f}, {"dlyOn",1}, {"dlyDiv",1}, {"dlyMix",0.14f} }),
    make ("Susurro Calido", "SOFT CHOIR", 2|4|32, 1, { {"ensemble",12}, {"attack",0.5f}, {"release",1.2f}, {"vowelA",6}, {"breath",0.5f}, {"cutoff",6500}, {"vibDepth",8}, {"revType",2}, {"revMix",0.26f} }),
    make ("Catedral Sombria", "DARK CHOIR", 4|8|16, 2, { {"ensemble",32}, {"formant",-3}, {"vowelA",4}, {"vowelB",5}, {"vowelMorph",0.3f}, {"cutoff",3200}, {"reso",1.2f}, {"attack",0.7f}, {"release",3}, {"revType",1}, {"revDamp",0.7f}, {"revDecay",7}, {"revMix",0.4f} }),
    make ("Niebla Suspendida", "ETHEREAL", 1|64|256, 2, { {"ensemble",32}, {"attack",1.4f}, {"release",4}, {"vowelA",6}, {"vowelB",4}, {"vowelMorph",0.5f}, {"formantMod",0.3f}, {"lfoRate",0.2f}, {"breath",0.55f}, {"hpFreq",220}, {"air",5}, {"choOn",1}, {"choMix",0.45f}, {"dlyOn",1}, {"dlyDiv",4}, {"dlyFb",0.5f}, {"revDecay",8}, {"revMix",0.45f} }),
    make ("Luz Celestial", "ANGELIC", 1|64|256, 1, { {"ensemble",28}, {"octUp",1}, {"formant",2}, {"attack",0.6f}, {"release",2.5f}, {"air",4}, {"hpFreq",180}, {"mic",1}, {"revType",3}, {"revDecay",4.5f}, {"revMix",0.36f} }),
    make ("Hombres de Roble", "MALE CHOIR", 4|8|128, 1, { {"ensemble",24}, {"formant",-1.5f}, {"vowelA",3}, {"mic",2}, {"cutoff",7500}, {"attack",0.15f}, {"release",0.9f}, {"revType",2}, {"revMix",0.24f} }),
    make ("Voces de Seda", "FEMALE CHOIR", 1|2|256, 1, { {"ensemble",24}, {"formant",1}, {"vowelA",7}, {"mic",1}, {"attack",0.2f}, {"release",1.1f}, {"air",2.5f}, {"revType",3}, {"revMix",0.28f} }),
    make ("Gran Ensamble", "MIXED CHOIR", 1|2|4|8, 0, { {"ensemble",36}, {"humanize",0.6f}, {"release",1.3f}, {"revDecay",3.2f}, {"revMix",0.27f}, {"width",1.25f} }),
    make ("Golpe Coral", "CHOIR STABS", 1|2|4, 2, { {"ensemble",24}, {"attack",0.005f}, {"decay",0.22f}, {"sustain",0}, {"release",0.12f}, {"vowelA",7}, {"humanize",0.2f}, {"presence",4}, {"satOn",1}, {"satDrive",9}, {"revType",3}, {"revDecay",1.4f}, {"revMix",0.18f} }),
    make ("Pulso Coral", "RHYTHMIC CHOIR", 2|4|32, 1, { {"ensemble",18}, {"attack",0.01f}, {"decay",0.18f}, {"sustain",0.35f}, {"release",0.1f}, {"humanize",0.25f}, {"dlyOn",1}, {"dlyDiv",5}, {"dlyFb",0.42f}, {"dlyMix",0.3f}, {"revDecay",1.2f}, {"revMix",0.14f} }),
    make ("Brillo Pop", "POP CHOIR", 1|2|256, 1, { {"ensemble",12}, {"humanize",0.3f}, {"vibDepth",8}, {"hpFreq",140}, {"air",3}, {"presence",2}, {"choOn",1}, {"choMix",0.3f}, {"revType",3}, {"revDecay",1.6f}, {"revMix",0.18f} }),
    make ("Calle Nocturna", "URBAN CHOIR", 2|4|128, 4, { {"ensemble",10}, {"formant",-1}, {"cutoff",8000}, {"satOn",1}, {"satDrive",8}, {"satWarm",0.7f}, {"mic",3}, {"dlyOn",1}, {"dlyDiv",2}, {"dlyMix",0.18f}, {"revDecay",1.5f}, {"revMix",0.15f} }),
    make ("Fiesta del Barrio", "LATIN CHOIR", 1|4|128|256, 3, { {"ensemble",16}, {"humanize",0.65f}, {"vowelA",7}, {"attack",0.02f}, {"release",0.25f}, {"presence",3}, {"vibDepth",16}, {"revType",2}, {"revDecay",1.3f}, {"revMix",0.18f} }) };
}

// parametros que un preset no toca
bool isGlobal (const juce::String& id) { return id == "hostSync" || id == "bend" || id == "modWheel" || id == "key" || id == "scale"; }
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : state (s) { refresh(); }

juce::StringArray PresetManager::categories()
{
    return { "GOSPEL", "EPIC CHOIR", "CINEMATIC", "SOFT CHOIR", "DARK CHOIR", "ETHEREAL", "ANGELIC", "MALE CHOIR",
             "FEMALE CHOIR", "MIXED CHOIR", "CHOIR STABS", "RHYTHMIC CHOIR", "POP CHOIR", "URBAN CHOIR", "LATIN CHOIR" };
}

juce::File PresetManager::userFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("TMF STUDIOS COROS").getChildFile ("Presets");
}

void PresetManager::refresh()
{
    presets = factory();
    auto files = userFolder().findChildFiles (juce::File::findFiles, false, "*.tmfpreset");
    files.sort();
    for (auto& f : files)
    {
        Preset p;
        if (readFile (f, p)) presets.push_back (std::move (p));
    }
}

int PresetManager::currentIndex() const
{
    for (size_t i = 0; i < presets.size(); ++i)
        if (presets[i].name == name) return (int) i;
    return 0;
}

void PresetManager::set (const juce::String& id, float value)
{
    if (auto* p = state.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void PresetManager::resetToDefaults()
{
    for (auto* p : state.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (r->paramID != "hostSync") r->setValueNotifyingHost (r->getDefaultValue());
    name = "Inicial";
}

bool PresetManager::apply (int index)
{
    if (index < 0 || index >= (int) presets.size()) return false;
    const auto p = presets[(size_t) index];
    for (auto* param : state.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (! isGlobal (r->paramID)) r->setValueNotifyingHost (r->getDefaultValue());
    for (auto& [id, value] : p.values) set (id, value);
    name = p.name;
    return true;
}

void PresetManager::next (int step)
{
    const int n = (int) presets.size();
    apply (((currentIndex() + step) % n + n) % n);
}

bool PresetManager::writeFile (const Preset& p, const juce::File& file) const
{
    juce::XmlElement xml ("TMFPRESET");
    xml.setAttribute ("name", p.name);
    xml.setAttribute ("category", p.category);
    for (auto& [id, value] : p.values)
    {
        auto* e = xml.createNewChildElement ("PARAM");
        e->setAttribute ("id", id);
        e->setAttribute ("value", (double) value);
    }
    file.getParentDirectory().createDirectory();
    return xml.writeTo (file);
}

bool PresetManager::readFile (const juce::File& file, Preset& p)
{
    auto xml = juce::parseXML (file);
    if (xml == nullptr || ! xml->hasTagName ("TMFPRESET")) return false;
    p.name = xml->getStringAttribute ("name", file.getFileNameWithoutExtension());
    p.category = xml->getStringAttribute ("category", "MIXED CHOIR");
    p.file = file;
    for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        p.values.push_back ({ e->getStringAttribute ("id"), (float) e->getDoubleAttribute ("value") });
    return true;
}

bool PresetManager::save (const juce::String& presetName, const juce::String& category, const juce::File& folder)
{
    const auto clean = presetName.trim();
    const auto legal = juce::File::createLegalFileName (clean);
    if (legal.isEmpty()) return false;
    for (auto& existing : presets)
        if (existing.file == juce::File() && existing.name.equalsIgnoreCase (clean)) return false;   // nombre de fabrica
    Preset p { clean, category, {}, {} };
    for (auto* param : state.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (r->paramID != "hostSync" && r->paramID != "bend" && r->paramID != "modWheel")
                p.values.push_back ({ r->paramID, r->convertFrom0to1 (r->getValue()) });
    if (! writeFile (p, folder.getChildFile (legal + ".tmfpreset"))) return false;
    refresh();
    name = clean;
    return true;
}

bool PresetManager::loadFromFile (const juce::File& file)
{
    Preset p;
    if (! readFile (file, p)) return false;
    presets.push_back (p);
    apply ((int) presets.size() - 1);
    return true;
}

bool PresetManager::removeCurrent()
{
    const int i = currentIndex();
    const auto file = presets[(size_t) i].file;
    if (presets[(size_t) i].name != name || file == juce::File()) return false;
    if (! file.deleteFile()) return false;
    refresh();
    apply (0);
    return true;
}
}
