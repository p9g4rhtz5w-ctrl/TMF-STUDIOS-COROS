#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace tmf
{
static float v (const std::atomic<float>* p) { return p->load(); }
static int   vi (const std::atomic<float>* p) { return (int) std::lround (p->load()); }
static bool  vb (const std::atomic<float>* p) { return p->load() > 0.5f; }

HarmonySettings makeHarmonySettings (const ParamPointers& p, float midiBend, float midiWheel, float lfo)
{
    HarmonySettings s;
    s.key = vi (p.key); s.scale = vi (p.scale); s.ensemble = vi (p.ensemble);
    s.numParts = 0;
    auto add = [&s] (int degree, int octave)
    {
        for (int i = 0; i < s.numParts; ++i)
            if (s.parts[(size_t) i].degree == degree && s.parts[(size_t) i].octave == octave) return;
        if (s.numParts < (int) s.parts.size()) s.parts[(size_t) s.numParts++] = { degree, octave };
    };
    add (0, 0);                                   // unisono: dobla la voz principal
    switch (vi (p.chord))                         // voicing base de cada modelo (grados de la escala)
    {
        case 0: add (2, 0); add (4, 0); add (-3, 0); break;   // Gospel
        case 1: add (2, 0); break;                           // Pop
        case 2: add (0, -1); add (4, 0); add (0, 1); break;   // Epico
        case 3: add (2, 0); add (-5, 0); break;              // Latino
        case 4: add (0, -1); add (2, 0); break;              // Urbano
        default: break;                                      // Unisono / Manual
    }
    if (vb (p.octUp))     add (0, 1);
    if (vb (p.octDown))   add (0, -1);
    if (vb (p.thirdUp))   add (2, 0);
    if (vb (p.thirdDown)) add (-2, 0);
    if (vb (p.fifthUp))   add (4, 0);
    if (vb (p.fifthDown)) add (-4, 0);

    const float wheel = juce::jlimit (0.0f, 1.0f, v (p.modWheel) + midiWheel);
    s.layers = readLayers (p.layers);
    s.formantSemis = v (p.formant);
    s.vibRate = v (p.vibRate);
    s.vibDepth = v (p.vibDepth) + 45.0f * wheel;
    s.humanize = v (p.humanize);
    s.drift = v (p.drift) * v (p.humanize) * 2.0f;
    s.volVar = v (p.volVar);
    s.bendSemis = juce::jlimit (-1.0f, 1.0f, v (p.bend) + midiBend) * v (p.bendRange);
    s.formantMod = v (p.formantMod) * lfo;
    return s;
}

ChoirSettings makeChoirSettings (const ParamPointers& p, float midiBend, float midiWheel, float lfo)
{
    const auto h = makeHarmonySettings (p, midiBend, midiWheel, lfo);
    ChoirSettings s;
    s.layers = h.layers; s.ensemble = h.ensemble;
    s.polyphony = vi (p.polyphony);
    s.vowelA = vi (p.vowelA); s.vowelB = vi (p.vowelB); s.morph = v (p.vowelMorph);
    s.monoVoice = vb (p.monoVoice); s.legato = vb (p.legato); s.porta = vb (p.porta);
    s.formantSemis = h.formantSemis; s.breath = v (p.breath);
    s.vibRate = h.vibRate; s.vibDepth = h.vibDepth; s.humanize = h.humanize; s.drift = h.drift;
    s.volVar = h.volVar; s.bendSemis = h.bendSemis; s.formantMod = h.formantMod;
    s.glide = v (p.glide);
    s.adsr = { v (p.attack), v (p.decay), v (p.sustain), v (p.release) };
    return s;
}

void FxRack::prepare (double sampleRate, int maxBlock)
{
    filters.prepare (sampleRate); saturation.prepare (sampleRate, maxBlock); chorus.prepare (sampleRate);
    delay.prepare (sampleRate); reverb.prepare (sampleRate);
}

void FxRack::process (float* l, float* r, int n, const ParamPointers& p, double bpm, float lfo)
{
    const float cut = juce::jlimit (100.0f, 20000.0f, v (p.cutoff) * std::pow (2.0f, 2.0f * lfo * v (p.lfoDepth)));
    filters.process (l, r, n, { vb (p.hpOn), vb (p.lpOn), v (p.hpFreq), cut, v (p.reso), v (p.air), v (p.presence), vi (p.mic) });
    saturation.process (l, r, n, { vb (p.satOn), v (p.satDrive), v (p.satWarm), v (p.satOut) });
    chorus.process (l, r, n, { vb (p.choOn), v (p.choRate), v (p.choDepth), v (p.choWidth), v (p.choMix) });
    delay.process (l, r, n, { vb (p.dlyOn), vb (p.dlySync), v (p.dlyTime), v (p.dlyFb), v (p.dlyMix), vi (p.dlyDiv) }, bpm);
    reverb.process (l, r, n, { vb (p.revOn), vi (p.revType), v (p.revSize), v (p.revDecay), v (p.revDamp), v (p.revMix) });
}

void VoicePath::prepare (double sampleRate)
{
    sr = sampleRate;
    harmony.prepare (sr);
    gate.prepare (sr);
    vowels.prepare (sr);
    levelCoef = (float) std::exp (-1.0 / (0.02 * sr));
    reset();
}

void VoicePath::reset() { harmony.reset(); gate.reset(); gate.gate (false); vowels.reset(); level = 0; hold = 0; }

void VoicePath::process (const float* in, float* dry, float* l, float* r, int n,
                         const HarmonySettings& s, const ParamPointers& p)
{
    harmony.process (in, dry, l, r, n, s);
    gate.setParameters ({ v (p.attack), v (p.decay), v (p.sustain), v (p.release) });
    const float amount = v (p.vowelAmount);
    if (amount > 0.0f)
        vowels.set (vi (p.vowelA), vi (p.vowelB), v (p.vowelMorph), std::pow (2.0f, s.formantSemis / 12.0f), 1.0f);
    for (int i = 0; i < n; ++i)
    {
        // la compuerta sigue a la voz ya retrasada, para quedar alineada con el coro
        level = std::max (std::abs (dry[i]), level * levelCoef);
        if (level > 0.008f) hold = (int) (0.15 * sr); else if (hold > 0) --hold;
        gate.gate (hold > 0);
        const float e = gate.next();
        if (amount > 0.0f)
        {
            float a = l[i], b = r[i];
            vowels.process (a, b);
            l[i] += (a * 2.5f - l[i]) * amount;
            r[i] += (b * 2.5f - r[i]) * amount;
        }
        l[i] *= e; r[i] *= e;
    }
}

TMFProcessor::TMFProcessor()
    : AudioProcessor (TMF_IS_INSTRUMENT ? BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                                        : BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TMFCOROS", createParameterLayout())
{
   #define TMF_FIND(n) params.n = apvts.getRawParameterValue (#n); jassert (params.n != nullptr);
    TMF_PARAMS (TMF_FIND)
   #undef TMF_FIND
    params.layers = findLayers (apvts);
    prepareToPlay (48000.0, 512);
}

TMFProcessor::~TMFProcessor()
{
    pool.removeAllJobs (true, 60000);
    cancelPendingUpdate();
}

bool TMFProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    if (TMF_IS_INSTRUMENT) return true;
    const auto in = l.getMainInputChannelSet();
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void TMFProcessor::prepareToPlay (double sampleRate, int maxBlock)
{
    sr = sampleRate;
    choir.prepare (sr);
    voice.prepare (sr);
    rack.prepare (sr, kChunk);
    output.prepare (sr);
    dryGain.reset (sr, 0.03); choirGain.reset (sr, 0.03);
    inputCopy.setSize (1, juce::jmax (maxBlock, 8192));
    lfo.reset();
    restart = true;
    // El instrumento no tiene latencia; el efecto si (el armonizador necesita mirar adelante)
    setLatencySamples (TMF_IS_INSTRUMENT ? 0 : voice.harmony.latencySamples());

    std::shared_ptr<Clip> current;
    { const juce::SpinLock::ScopedLockType sl (clipLock); current = clip; }
    if (current != nullptr && current->rate != sr)
    {
        auto copy = std::make_shared<Clip> (*current);
        resample (*copy, sr);
        publish (copy);
    }
}

void TMFProcessor::reset() { choir.reset(); voice.reset(); lfo.reset(); midiBend = midiWheel = lfoValue = 0; restart = true; }

void TMFProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())            choir.noteOn (m.getNoteNumber(), m.getFloatVelocity(), makeChoirSettings (params, midiBend, midiWheel, lfoValue));
    else if (m.isNoteOff())      choir.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())   midiBend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
    else if (m.isControllerOfType (1))  midiWheel = (float) m.getControllerValue() / 127.0f;
    else if (m.isControllerOfType (64)) choir.setSustainPedal (m.getControllerValue() >= 64);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) choir.allNotesOff();
}

void TMFProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0) return;

    // copia mono de la entrada antes de sobrescribir el buffer
    const int inputs = getTotalNumInputChannels();
    if (inputCopy.getNumSamples() < n) inputCopy.setSize (1, n, false, false, true);
    inputCopy.clear();
    for (int c = 0; c < std::min (inputs, buffer.getNumChannels()); ++c)
        inputCopy.addFrom (0, 0, buffer, c, 0, n, 1.0f / (float) inputs);

    double bpm = 120.0;
    long long hostSample = -1;
    bool hostPlaying = false;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto t = pos->getBpm()) bpm = *t;
            if (auto t = pos->getTimeInSamples()) hostSample = *t;
            hostPlaying = pos->getIsPlaying();
        }
    if (vb (params.hostSync) && hostSample >= 0 && audioClip != nullptr)
    {
        if (std::llabs (hostSample - position.load()) > 2) { position = hostSample; restart = true; }
        playing = hostPlaying;
    }

    keyboard.processNextMidiBuffer (midi, 0, n, true);

    buffer.clear();
    float tmpL[kChunk], tmpR[kChunk];
    auto it = midi.cbegin();
    for (int start = 0; start < n;)
    {
        while (it != midi.cend() && (*it).samplePosition <= start) { handleMidi ((*it).getMessage()); ++it; }
        int len = std::min (kChunk, n - start);
        if (it != midi.cend()) len = std::min (len, std::max (1, (*it).samplePosition - start));
        renderSegment (tmpL, tmpR, inputCopy.getReadPointer (0, start), len, bpm);
        if (buffer.getNumChannels() > 1)
        {
            buffer.copyFrom (0, start, tmpL, len);
            buffer.copyFrom (1, start, tmpR, len);
        }
        else
            for (int i = 0; i < len; ++i) buffer.setSample (0, start + i, 0.5f * (tmpL[i] + tmpR[i]));
        start += len;
    }
    while (it != midi.cend()) { handleMidi ((*it).getMessage()); ++it; }
    midi.clear();
}

void TMFProcessor::renderSegment (float* l, float* r, const float* input, int n, double bpm)
{
    lfoValue = lfo.advance ((float) n / (float) sr, v (params.lfoRate));

    // --- Modo B: instrumento MIDI ---
    choir.render (l, r, n, makeChoirSettings (params, midiBend, midiWheel, lfoValue));

    // --- Modo A: voz (archivo o entrada de la pista) ---
    float in[kChunk], dry[kChunk], vl[kChunk], vr[kChunk];
    const auto hs = makeHarmonySettings (params, midiBend, midiWheel, lfoValue);
    // si el cerrojo esta ocupado se sigue con el clip anterior; 'retired' evita liberar aqui
    { const juce::SpinLock::ScopedTryLockType sl (clipLock); if (sl.isLocked()) audioClip = clip; }
    const auto& current = audioClip;
    const bool fromFile = playing.load() && current != nullptr;

    if (current.get() != lastClip) { lastClip = current.get(); restart = true; }
    if (restart.exchange (false))
    {
        voice.reset();
        feed = position.load();
        if (fromFile && TMF_IS_INSTRUMENT)          // adelanta la lectura: sin retardo audible
        {
            const int length = current->audio.getNumSamples();
            for (int left = voice.harmony.latencySamples(); left > 0;)
            {
                const int len = std::min (left, kChunk);
                for (int i = 0; i < len; ++i, ++feed)
                    in[i] = feed >= 0 && feed < length ? current->audio.getSample (0, (int) feed) : 0.0f;
                voice.process (in, dry, vl, vr, len, hs, params);
                left -= len;
            }
        }
    }

    if (fromFile)
    {
        const int length = current->audio.getNumSamples();
        for (int i = 0; i < n; ++i, ++feed)
            in[i] = feed >= 0 && feed < length ? current->audio.getSample (0, (int) feed) : 0.0f;
        position += n;
        if (position.load() >= length + (TMF_IS_INSTRUMENT ? 0 : voice.harmony.latencySamples()) && ! vb (params.hostSync))
        {
            playing = false; position = 0; restart = true;
        }
    }
    else
        std::copy (input, input + n, in);

    voice.process (in, dry, vl, vr, n, hs, params);
    detectedHz = voice.harmony.detectedHz();

    choirGain.setTargetValue (v (params.choir));
    dryGain.setTargetValue (v (params.dry));
    const bool solo = soloDry.load();
    for (int i = 0; i < n; ++i)
    {
        const float g = choirGain.getNextValue() * (solo ? 0.0f : 1.0f);
        l[i] = l[i] * v (params.choir) + vl[i] * g;
        r[i] = r[i] * v (params.choir) + vr[i] * g;
    }

    rack.process (l, r, n, params, bpm, lfoValue);

    for (int i = 0; i < n; ++i)
    {
        const float d = dry[i] * dryGain.getNextValue() * 0.707f;
        l[i] += d; r[i] += d;
    }
    output.process (l, r, n, { v (params.width), v (params.pan), v (params.master),
                               vb (params.mono), vb (params.limiter), vb (params.clipper) });
}

// ---------------- Archivo ----------------
void TMFProcessor::resample (Clip& c, double rate)
{
    const double ratio = c.originalRate / rate;
    const int length = (int) (c.original.getNumSamples() / ratio);
    c.audio.setSize (1, juce::jmax (1, length));
    if (std::abs (ratio - 1.0) < 1.0e-9)
        c.audio.makeCopyOf (c.original);
    else
    {
        juce::LagrangeInterpolator interp;
        interp.process (ratio, c.original.getReadPointer (0), c.audio.getWritePointer (0), length,
                        c.original.getNumSamples(), 0);
    }
    c.rate = rate;
}

static void detectKey (Clip& c)
{
    PitchDetector det; det.prepare (c.originalRate);
    const int w = det.windowSize(), total = c.original.getNumSamples();
    double hist[12] = {};
    int voiced = 0;
    for (int pos = 0; pos + w < total; pos += w / 2)
    {
        const float f = det.detect (c.original.getReadPointer (0, pos));
        if (f > 0) { hist[((int) std::lround (69 + 12 * std::log2 (f / 440.0))) % 12] += 1; ++voiced; }
    }
    if (voiced < 8) return;
    // perfiles de Krumhansl-Schmuckler
    const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    const double min[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    double best = -2;
    for (int m = 0; m < 2; ++m)
        for (int k = 0; k < 12; ++k)
        {
            const double* prof = m == 0 ? maj : min;
            double mh = 0, mp = 0;
            for (int i = 0; i < 12; ++i) { mh += hist[i] / 12; mp += prof[i] / 12; }
            double xy = 0, xx = 0, yy = 0;
            for (int i = 0; i < 12; ++i)
            {
                const double a = hist[(i + k) % 12] - mh, b = prof[i] - mp;
                xy += a * b; xx += a * a; yy += b * b;
            }
            const double corr = xy / std::sqrt (xx * yy + 1.0e-12);
            if (corr > best) { best = corr; c.detectedKey = k; c.detectedScale = m; }
        }
}

juce::String TMFProcessor::loadFile (const juce::File& file, bool detect)
{
    const juce::ScopedLock load (loadLock);
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr) return "No se pudo leer el archivo: " + file.getFileName();
    if (reader->lengthInSamples <= 0 || reader->sampleRate <= 0) return juce::String ("El archivo no contiene audio.");
    if ((double) reader->lengthInSamples / reader->sampleRate > 600.0) return juce::String ("El archivo supera 10 minutos.");

    const int length = (int) reader->lengthInSamples, channels = (int) reader->numChannels;
    juce::AudioBuffer<float> all (channels, length);
    reader->read (&all, 0, length, 0, true, true);

    auto c = std::make_shared<Clip>();
    c->original.setSize (1, length);
    c->original.clear();
    for (int ch = 0; ch < channels; ++ch) c->original.addFrom (0, 0, all, ch, 0, length, 1.0f / (float) channels);
    c->originalRate = reader->sampleRate;
    c->file = file;
    c->peaks.resize (800);
    for (int i = 0; i < 800; ++i)
    {
        const int a = (int) ((juce::int64) i * length / 800), b = (int) ((juce::int64) (i + 1) * length / 800);
        c->peaks[(size_t) i] = c->original.getMagnitude (0, a, juce::jmax (0, b - a));
    }
    resample (*c, sr);
    if (detect) detectKey (*c);

    playing = false; position = 0;
    publish (c);
    if (detect && c->detectedKey >= 0)
    {
        pendingScale = c->detectedScale;
        pendingKey = c->detectedKey;
        triggerAsyncUpdate();
    }
    return {};
}

void TMFProcessor::publish (std::shared_ptr<Clip> c)
{
    const juce::ScopedLock load (loadLock);
    std::shared_ptr<Clip> old;
    { const juce::SpinLock::ScopedLockType sl (clipLock); old = clip; clip = c; }
    // los clips viejos se liberan aqui y no en el hilo de audio
    retired.erase (std::remove_if (retired.begin(), retired.end(), [] (const auto& p) { return p.use_count() == 1; }), retired.end());
    if (old != nullptr) retired.push_back (std::move (old));
    restart = true;
}

void TMFProcessor::handleAsyncUpdate()
{
    const int k = pendingKey.exchange (-1);
    if (k < 0) return;
    auto set = [this] (const char* id, int value)
    {
        auto* p = apvts.getParameter (id);
        p->setValueNotifyingHost (p->convertTo0to1 ((float) value));
    };
    set ("key", k);
    set ("scale", pendingScale.load());
}

void TMFProcessor::loadFileAsync (const juce::File& file, bool detect)
{
    busy = true;
    setStatus ("Analizando " + file.getFileName() + "...");
    pool.addJob ([this, file, detect]
    {
        const auto error = loadFile (file, detect);
        setStatus (error.isNotEmpty() ? error : juce::String());
        busy = false;
    });
}

void TMFProcessor::clearFile()
{
    playing = false; position = 0;
    publish (nullptr);
}

ClipPtr TMFProcessor::getClip() const
{
    const juce::SpinLock::ScopedLockType sl (clipLock);
    return clip;
}

void TMFProcessor::setPlaying (bool p)
{
    if (p && ! playing.load()) restart = true;
    playing = p;
}

double TMFProcessor::playPosition() const
{
    auto c = getClip();
    return c == nullptr ? 0.0 : juce::jlimit (0.0, 1.0, (double) position.load() / c->audio.getNumSamples());
}

// Render fuera de tiempo real con los ajustes actuales
juce::File TMFProcessor::renderChoir (const juce::File& destination, juce::String& error)
{
    auto c = getClip();
    if (c == nullptr) { error = "Primero importa una voz principal."; return {}; }
    const double rate = c->rate;
    auto vp = std::make_unique<VoicePath>(); vp->prepare (rate);
    auto fx = std::make_unique<FxRack>();    fx->prepare (rate, kChunk);
    auto out = std::make_unique<StereoProcessor>(); out->prepare (rate);

    const int latency = vp->harmony.latencySamples();
    const int length = c->audio.getNumSamples() + (int) (rate * (v (params.release) + (vb (params.revOn) ? v (params.revDecay) : 0.0f)
                                                                 + (vb (params.dlyOn) ? 2.0f : 0.0f)));
    juce::AudioBuffer<float> result (2, length);
    float in[kChunk], dry[kChunk], l[kChunk], r[kChunk];
    LFO mod;
    for (int pos = 0; pos < length + latency; pos += kChunk)
    {
        for (int i = 0; i < kChunk; ++i)
            in[i] = pos + i < c->audio.getNumSamples() ? c->audio.getSample (0, pos + i) : 0.0f;
        const float m = mod.advance ((float) (kChunk / rate), v (params.lfoRate));
        vp->process (in, dry, l, r, kChunk, makeHarmonySettings (params, 0, 0, m), params);
        for (int i = 0; i < kChunk; ++i) { l[i] *= v (params.choir); r[i] *= v (params.choir); }
        fx->process (l, r, kChunk, params, 120.0, m);
        for (int i = 0; i < kChunk; ++i) { const float d = dry[i] * v (params.dry) * 0.707f; l[i] += d; r[i] += d; }
        out->process (l, r, kChunk, { v (params.width), v (params.pan), v (params.master),
                                      vb (params.mono), vb (params.limiter), vb (params.clipper) });
        for (int i = 0; i < kChunk; ++i)
        {
            const int t = pos + i - latency;
            if (t >= 0 && t < length) { result.setSample (0, t, l[i]); result.setSample (1, t, r[i]); }
        }
    }

    destination.getParentDirectory().createDirectory();
    destination.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = destination.createOutputStream();
    juce::WavAudioFormat wav;
    if (stream == nullptr) { error = "No se pudo crear " + destination.getFullPathName(); return {}; }
    auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (rate)
                                                  .withNumChannels (2).withBitsPerSample (24));
    if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (result, 0, length))
    { error = "No se pudo escribir el WAV."; return {}; }
    return destination;
}

void TMFProcessor::createVoicesAsync()
{
    auto c = getClip();
    if (c == nullptr) { setStatus ("Primero importa una voz principal."); return; }
    if (busy.exchange (true)) return;
    setStatus ("Creando voces...");
    const auto dest = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                          .getChildFile ("TMF STUDIOS COROS").getChildFile ("Renders")
                          .getNonexistentChildFile (c->file.getFileNameWithoutExtension() + " - Coro", ".wav", false);
    pool.addJob ([this, dest]
    {
        juce::String error;
        renderChoir (dest, error);
        setStatus (error.isNotEmpty() ? error : "Coro guardado: " + dest.getFullPathName());
        busy = false;
    });
}

juce::String TMFProcessor::takeStatus() { const juce::ScopedLock sl (statusLock); return status; }
void TMFProcessor::setStatus (const juce::String& s) { const juce::ScopedLock sl (statusLock); status = s; }

void TMFProcessor::resetAll()
{
    presets.resetToDefaults();
    clearFile();
    soloDry = false;
    setStatus ({});
    keyboard.allNotesOff (0);
}

// ---------------- Estado ----------------
void TMFProcessor::getStateInformation (juce::MemoryBlock& data)
{
    auto state = apvts.copyState();
    auto c = getClip();
    state.setProperty ("file", c != nullptr ? c->file.getFullPathName() : juce::String(), nullptr);
    state.setProperty ("preset", presets.currentName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, data);
}

void TMFProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    presets.setCurrentName (state.getProperty ("preset").toString());
    const auto path = state.getProperty ("file").toString();
    apvts.replaceState (state);
    if (path.isNotEmpty() && juce::File (path).existsAsFile())
        loadFileAsync (juce::File (path), false);
    else
    {
        clearFile();
        if (path.isNotEmpty()) setStatus ("No se encuentra el archivo de voz: " + path);
    }
}

juce::AudioProcessorEditor* TMFProcessor::createEditor() { return new TMFEditor (*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new tmf::TMFProcessor(); }
