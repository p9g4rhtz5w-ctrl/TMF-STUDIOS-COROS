#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Audio/ChoirEngine.h"
#include "Audio/HarmonyEngine.h"
#include "DSP/ChorusProcessor.h"
#include "DSP/DelayProcessor.h"
#include "DSP/FilterProcessor.h"
#include "DSP/ReverbProcessor.h"
#include "DSP/SaturationProcessor.h"
#include "DSP/StereoProcessor.h"
#include "Presets/PresetManager.h"

#define TMF_PARAMS(X) \
    X(key) X(scale) X(chord) X(mic) X(octUp) X(octDown) X(thirdUp) X(thirdDown) X(fifthUp) X(fifthDown) \
    X(mono) X(ensemble) X(dry) X(choir) X(hostSync) \
    X(vowelA) X(vowelB) X(vowelMorph) X(formant) X(vowelAmount) X(breath) \
    X(attack) X(decay) X(sustain) X(release) \
    X(hpOn) X(hpFreq) X(lpOn) X(cutoff) X(reso) X(air) X(presence) \
    X(vibRate) X(vibDepth) X(humanize) X(drift) X(volVar) X(lfoRate) X(lfoDepth) X(formantMod) \
    X(revOn) X(revType) X(revSize) X(revDecay) X(revDamp) X(revMix) \
    X(dlyOn) X(dlyTime) X(dlySync) X(dlyDiv) X(dlyFb) X(dlyMix) \
    X(choOn) X(choRate) X(choDepth) X(choWidth) X(choMix) \
    X(satOn) X(satDrive) X(satWarm) X(satOut) \
    X(bend) X(bendRange) X(modWheel) X(polyphony) X(monoVoice) X(legato) X(porta) X(glide) \
    X(pan) X(width) X(master) X(limiter) X(clipper)

namespace tmf
{
struct ParamPointers
{
   #define TMF_DECLARE(n) std::atomic<float>* n = nullptr;
    TMF_PARAMS (TMF_DECLARE)
   #undef TMF_DECLARE
    LayerPointerArray layers {};
};

HarmonySettings makeHarmonySettings (const ParamPointers&, float midiBend, float midiWheel, float lfo);
ChoirSettings makeChoirSettings (const ParamPointers&, float midiBend, float midiWheel, float lfo);

// Filtros y efectos comunes a los dos modos
struct FxRack
{
    FilterProcessor filters; SaturationProcessor saturation; ChorusProcessor chorus;
    DelayProcessor delay; ReverbProcessor reverb;
    void prepare (double sr, int maxBlock);
    void process (float* l, float* r, int n, const ParamPointers&, double bpm, float lfo);
};

// Modo A: voz -> armonias, compuerta ADSR y color vocal
struct VoicePath
{
    static constexpr int kChunk = 256;
    HarmonyEngine harmony; ADSRProcessor gate; FormantBank vowels;
    float level = 0, levelCoef = 0; int hold = 0; double sr = 48000.0;
    void prepare (double sampleRate);
    void reset();
    // n <= kChunk
    void process (const float* in, float* dry, float* l, float* r, int n, const HarmonySettings&, const ParamPointers&);
};

// Archivo importado (mono)
struct Clip
{
    juce::AudioBuffer<float> original, audio;   // frecuencia original / del proyecto
    double originalRate = 48000.0, rate = 48000.0;
    juce::File file;
    std::vector<float> peaks;
    int detectedKey = -1, detectedScale = 0;
};
using ClipPtr = std::shared_ptr<const Clip>;

class TMFProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    TMFProcessor();
    ~TMFProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Archivo de voz
    void loadFileAsync (const juce::File&, bool detectKey = true);
    juce::String loadFile (const juce::File&, bool detectKey);      // devuelve error o vacio
    void clearFile();
    ClipPtr getClip() const;
    void setPlaying (bool);
    bool isPlaying() const { return playing.load(); }
    double playPosition() const;
    void createVoicesAsync();
    juce::File renderChoir (const juce::File& destination, juce::String& error);

    juce::String takeStatus();
    void setStatus (const juce::String&);
    void resetAll();

    std::atomic<bool> soloDry { false }, busy { false };
    std::atomic<float> detectedHz { 0.0f };

    juce::AudioProcessorValueTreeState apvts;
    ParamPointers params;
    PresetManager presets { apvts };
    juce::MidiKeyboardState keyboard;

private:
    void handleAsyncUpdate() override;
    void handleMidi (const juce::MidiMessage&);
    void renderSegment (float* l, float* r, const float* input, int n, double bpm);
    static void resample (Clip&, double rate);
    void publish (std::shared_ptr<Clip>);

    static constexpr int kChunk = VoicePath::kChunk;
    double sr = 48000.0;
    float midiBend = 0, midiWheel = 0, lfoValue = 0;
    LFO lfo;
    ChoirEngine choir;
    VoicePath voice;
    FxRack rack;
    StereoProcessor output;
    juce::SmoothedValue<float> dryGain, choirGain;

    mutable juce::SpinLock clipLock;
    std::shared_ptr<Clip> clip, audioClip;
    std::vector<std::shared_ptr<Clip>> retired;
    juce::CriticalSection loadLock, statusLock;
    juce::String status;
    std::atomic<bool> playing { false }, restart { false };
    std::atomic<long long> position { 0 };
    long long feed = 0;
    const Clip* lastClip = nullptr;
    std::atomic<int> pendingKey { -1 }, pendingScale { 0 };
    juce::AudioBuffer<float> inputCopy;
    juce::ThreadPool pool { 1 };
};
}
