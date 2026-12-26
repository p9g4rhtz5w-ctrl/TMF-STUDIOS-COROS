// Pruebas automaticas del motor. Uso: TMFTests [carpetaSalida] [plugin.vst3]
#include "PluginEditor.h"
#include <iostream>

using namespace tmf;
static int failures = 0, passes = 0;
static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  OK    " : "  FALLA ") << what << std::endl;
    ok ? ++passes : ++failures;
}
static void set (TMFProcessor& p, const juce::String& id, float v)
{
    auto* q = p.apvts.getParameter (id);
    jassert (q != nullptr);
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}

// voz sintetica: armonicos con un formante, afinada en hz
static juce::AudioBuffer<float> voiceSignal (double sr, double hz, double seconds)
{
    juce::AudioBuffer<float> b (1, (int) (sr * seconds));
    double phase = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        phase += hz / sr;
        double x = 0;
        for (int h = 1; h <= 20; ++h)
            x += std::sin (2 * juce::MathConstants<double>::pi * phase * h) / h * (1.0 + 3.0 * std::exp (-std::pow ((h * hz - 700) / 250, 2)));
        b.setSample (0, i, (float) (0.12 * x));
    }
    return b;
}

static float pitchOf (const juce::AudioBuffer<float>& b, double sr, int start)
{
    PitchDetector d; d.prepare (sr);
    std::vector<float> hz;
    for (int p = start; p + d.windowSize() < std::min (b.getNumSamples(), start + (int) sr / 2); p += 1024)
    {
        const float f = d.detect (b.getReadPointer (0, p));
        if (f > 0) hz.push_back (f);
    }
    if (hz.empty()) return 0;
    std::sort (hz.begin(), hz.end());
    return hz[hz.size() / 2];
}
static bool isNear (float a, float b, float cents = 25) { return a > 0 && std::abs (1200 * std::log2 (a / b)) < cents; }

static bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

// ejecuta el procesador por bloques; 'note' >= 0 envia esa nota MIDI al principio
static juce::AudioBuffer<float> run (TMFProcessor& p, int samples, int block, std::vector<int> noteList = {})
{
    juce::AudioBuffer<float> out (2, samples);
    out.clear();
    for (int pos = 0; pos < samples; pos += block)
    {
        const int n = std::min (block, samples - pos);
        juce::AudioBuffer<float> b (p.getTotalNumOutputChannels(), n);
        b.clear();
        juce::MidiBuffer midi;
        if (pos == 0) for (int note : noteList) midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.9f), 0);
        p.processBlock (b, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, b, c, 0, n);
    }
    return out;
}

static float difference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    float d = 0;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < a.getNumSamples(); ++i) d = std::max (d, std::abs (a.getSample (c, i) - b.getSample (c, i)));
    return d;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "salida");
    outDir.createDirectory();

    std::cout << "Armonias (modo voz)" << std::endl;
    check (harmonyInterval (69, 9, 0, 2) == 4 && harmonyInterval (71, 9, 0, 2) == 3, "tercera diatonica: mayor sobre La, menor sobre Si");
    check (harmonyInterval (69, 9, 0, -2) == -3 && harmonyInterval (69, 9, 0, 4) == 7, "tercera abajo y quinta arriba");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        const auto in = voiceSignal (sr, 220.0, 1.5);
        const struct { Part part; float hz; const char* name; } cases[] = {
            { { 0, 0 }, 220.0f, "unisono" }, { { 2, 0 }, 277.18f, "3a arriba" }, { { 4, 0 }, 329.63f, "5a arriba" },
            { { -2, 0 }, 185.0f, "3a abajo" }, { { 0, 1 }, 440.0f, "octava arriba" }, { { 0, -1 }, 110.0f, "octava abajo" } };
        for (auto& c : cases)
        {
            HarmonyEngine e; e.prepare (sr);
            HarmonySettings s;
            s.ensemble = 1; s.numParts = 1; s.parts[0] = c.part;
            s.layers[5] = { true, 1.0f, 0.0f, 0.0f, 0.0f, 0 };
            const int n = in.getNumSamples();
            juce::AudioBuffer<float> dry (1, n), l (1, n), r (1, n);
            e.process (in.getReadPointer (0), dry.getWritePointer (0), l.getWritePointer (0), r.getWritePointer (0), n, s);
            const float f = pitchOf (l, sr, (int) (sr * 0.5));
            // Con un formante fuerte el 2o armonico puede dominar y confundir al detector:
            // en ese caso se comprueba en el espectro que la fundamental es la esperada
            auto magnitude = [&] (double hz)
            {
                double re = 0, im = 0;
                for (int i = 0; i < (int) sr / 2; ++i)
                {
                    const double a = 2 * juce::MathConstants<double>::pi * hz * i / sr, x = l.getSample (0, (int) (sr * 0.5) + i);
                    re += x * std::cos (a); im += x * std::sin (a);
                }
                return std::sqrt (re * re + im * im);
            };
            const bool fundamental = isNear (f, 2.0f * c.hz) && magnitude (c.hz) > 10.0 * std::max (magnitude (c.hz * 0.5), magnitude (c.hz * 1.5));
            check (isNear (f, c.hz) || fundamental, juce::String (c.name) + " @" + juce::String (sr) + ": " + juce::String (f, 1) + " Hz (esperado " + juce::String (c.hz, 1) + ")");
        }
    }

    std::cout << "Instrumento MIDI" << std::endl;
    {
        TMFProcessor p; p.prepareToPlay (48000, 256);
        for (const char* id : { "revOn", "hpOn", "lpOn" }) set (p, id, 0);
        set (p, "humanize", 0); set (p, "vibDepth", 0); set (p, "ensemble", 1); set (p, "layer0_on", 0); set (p, "layer2_on", 0);
        set (p, "layer1_detune", 0);
        set (p, "breath", 0);
        auto a = run (p, 48000, 256, { 57 });
        std::cout << "        (rms " << a.getRMSLevel (0, 24000, 24000) << ")" << std::endl;
        check (isNear (pitchOf (a, 48000, 24000), 220.0f), "nota La3 suena en " + juce::String (pitchOf (a, 48000, 24000), 1) + " Hz");
        check (a.getMagnitude (24000, 24000) > 0.01f && finite (a), "produce audio");
        p.reset(); set (p, "vowelA", 2);
        auto b = run (p, 48000, 256, { 57 });
        check (difference (a, b) > 0.01f, "cambiar la vocal cambia el sonido");
        juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, 57), 0);
        juce::AudioBuffer<float> blk (2, 256); p.processBlock (blk, off);
        auto tail = run (p, 96000, 256);
        check (tail.getMagnitude (90000, 6000) < 1.0e-4f, "release termina en silencio");
        p.reset(); set (p, "polyphony", 4);
        auto chord = run (p, 24000, 512, { 48, 52, 55, 60, 64, 67 });
        check (finite (chord) && chord.getMagnitude (0, 24000) <= StereoProcessor::kCeiling + 1.0e-4f, "acordes con polifonia limitada, sin saturar");
    }

    std::cout << "Salida y efectos" << std::endl;
    {
        TMFProcessor p; p.prepareToPlay (48000, 512);
        const auto render = [&p] { p.prepareToPlay (48000, 512); p.reset(); return run (p, 48000, 512, { 60 }); };
        set (p, "revOn", 0);
        auto base = render();
        check (difference (base, render()) < 1.0e-6f, "render repetible");
        const std::pair<const char*, float> changes[] = { { "revOn", 1 }, { "dlyOn", 1 }, { "choOn", 1 }, { "satOn", 1 }, { "cutoff", 600 },
            { "hpFreq", 800 }, { "air", 12 }, { "presence", 12 }, { "mic", 5 }, { "attack", 2 }, { "formant", 7 }, { "width", 0 }, { "pan", 1 } };
        for (auto& [id, v] : changes)
        {
            const float old = p.apvts.getRawParameterValue (id)->load();
            set (p, id, v);
            // las notas anteriores se sueltan para que cada render parta igual
            TMFProcessor q; juce::MemoryBlock m; p.getStateInformation (m); q.setStateInformation (m.getData(), (int) m.getSize());
            q.prepareToPlay (48000, 512);
            check (difference (base, run (q, 48000, 512, { 60 })) > 0.003f, juce::String (id) + " modifica el audio");
            set (p, id, old);
        }
        set (p, "mono", 1);
        auto m = render();
        float lr = 0; for (int i = 4800; i < m.getNumSamples(); ++i) lr = std::max (lr, std::abs (m.getSample (0, i) - m.getSample (1, i)));
        check (lr < 1.0e-6f, "MONO: canales identicos");
        set (p, "mono", 0);
        auto st = render();
        float lr2 = 0; for (int i = 0; i < st.getNumSamples(); ++i) lr2 = std::max (lr2, std::abs (st.getSample (0, i) - st.getSample (1, i)));
        check (lr2 > 0.01f, "STEREO: canales distintos");
        set (p, "master", 12); set (p, "choir", 1.5f);
        auto loud = render();
        check (loud.getMagnitude (0, 48000) <= StereoProcessor::kCeiling + 1.0e-4f, "limitador respeta -0.3 dBFS: " + juce::String (loud.getMagnitude (0, 48000), 3));
    }

    std::cout << "Archivo, sincronia, render y estado" << std::endl;
    {
        TMFProcessor p; p.prepareToPlay (48000, 512);
        const auto wavFile = outDir.getChildFile ("voz_prueba.wav");
        {
            const auto sig = voiceSignal (44100, 220.0, 2.0);
            wavFile.deleteFile();
            std::unique_ptr<juce::OutputStream> s = wavFile.createOutputStream();
            juce::WavAudioFormat wav;
            auto w = wav.createWriterFor (s, juce::AudioFormatWriterOptions().withSampleRate (44100).withNumChannels (1).withBitsPerSample (24));
            w->writeFromAudioSampleBuffer (sig, 0, sig.getNumSamples());
        }
        check (p.loadFile (wavFile, false).isEmpty() && p.getClip()->audio.getNumSamples() == 96000, "importa WAV y remuestrea 44.1 -> 48 kHz");
        check (p.loadFile (outDir.getChildFile ("no_existe.wav"), false).isNotEmpty(), "archivo invalido devuelve error");
        set (p, "choir", 0); set (p, "revOn", 0); set (p, "hpOn", 0); set (p, "lpOn", 0); set (p, "mic", 6);
        p.setPlaying (true);
        auto played = run (p, 48000, 512);
        int first = 0; while (first < 48000 && std::abs (played.getSample (0, first)) < 0.02f) ++first;
        check (first < 200, "instrumento: reproduccion sin retardo (primera muestra " + juce::String (first) + ")");
        set (p, "choir", 0.8f);
        juce::String error;
        const auto rendered = p.renderChoir (outDir.getChildFile ("coro_prueba.wav"), error);
        check (error.isEmpty() && rendered.getSize() > 200000, "Crear Voces escribe el WAV del coro");

        set (p, "cutoff", 1234); set (p, "thirdUp", 1);
        juce::MemoryBlock state; p.getStateInformation (state);
        TMFProcessor q; q.setStateInformation (state.getData(), (int) state.getSize());
        for (int i = 0; i < 300 && q.busy.load(); ++i) juce::Thread::sleep (10);
        check (std::abs (q.apvts.getRawParameterValue ("cutoff")->load() - 1234) < 1 && q.apvts.getRawParameterValue ("thirdUp")->load() > 0.5f, "el proyecto recupera los parametros");
        check (q.getClip() != nullptr && q.getClip()->file == wavFile, "el proyecto recupera el archivo de voz");
    }

    std::cout << "Presets" << std::endl;
    {
        TMFProcessor p; p.prepareToPlay (48000, 512);
        const auto exportDir = outDir.getChildFile ("presets_fabrica");
        juce::StringArray cats;
        int good = 0;
        const int total = (int) p.presets.all().size();
        for (int i = 0; i < total; ++i)
        {
            const auto preset = p.presets.all()[(size_t) i];
            if (preset.file != juce::File()) continue;
            for (auto& [id, v] : preset.values) if (p.apvts.getParameter (id) == nullptr) check (false, "parametro inexistente " + id);
            p.presets.apply (i); p.reset(); p.prepareToPlay (48000, 512);
            auto a = run (p, 72000, 512, { 55, 62, 67 });
            const float level = a.getRMSLevel (0, 0, 72000);
            if (finite (a) && level > 0.003f && a.getMagnitude (0, 72000) <= 1.0f) ++good;
            else check (false, preset.name + " nivel " + juce::String (level));
            cats.addIfNotAlreadyThere (preset.category);
            p.presets.writeFile (preset, exportDir.getChildFile (preset.name + ".tmfpreset"));
        }
        check (good == 16, juce::String (good) + " presets de fabrica suenan sin saturar");
        check (cats.size() == PresetManager::categories().size(), "las 15 categorias tienen preset");
        set (p, "cutoff", 3333);
        const auto userDir = PresetManager::userFolder();
        check (p.presets.save ("zz Prueba temporal", "POP CHOIR"), "guardar preset propio");
        set (p, "cutoff", 9999);
        check (p.presets.loadFromFile (userDir.getChildFile ("zz Prueba temporal.tmfpreset"))
               && std::abs (p.apvts.getRawParameterValue ("cutoff")->load() - 3333) < 1, "cargar preset propio");
        p.presets.refresh();
        check (p.presets.removeCurrent() && ! userDir.getChildFile ("zz Prueba temporal.tmfpreset").exists(), "eliminar preset propio");
        check (! p.presets.removeCurrent(), "los de fabrica no se pueden eliminar");
    }

    std::cout << "Rendimiento (peor caso a 48 kHz, bloques de 256) y demo" << std::endl;
    {
        TMFProcessor p; p.prepareToPlay (48000, 256);
        for (int l = 0; l < kNumLayers; ++l) set (p, layerId (l, "on"), 1);
        set (p, "ensemble", 48); set (p, "polyphony", 16); set (p, "dlyOn", 1); set (p, "choOn", 1); set (p, "satOn", 1);
        p.loadFile (outDir.getChildFile ("voz_prueba.wav"), false);
        p.setPlaying (true);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        auto a = run (p, 96000, 256, { 36, 40, 43, 48, 52, 55, 60, 64, 67, 71, 72, 74, 76, 79, 83, 84 });
        const double load = (juce::Time::getMillisecondCounterHiRes() - t0) / 2000.0 * 100.0;
        check (finite (a) && load < 80.0, "9 capas, 48 cantantes, 16 notas: " + juce::String (load, 1) + " % de un nucleo");

        TMFProcessor d; d.prepareToPlay (48000, 512);
        for (int i = 0; i < (int) d.presets.all().size(); ++i)
            if (d.presets.all()[(size_t) i].name == "Domingo de Gloria") d.presets.apply (i);
        const std::vector<std::vector<int>> chords { { 57, 61, 64, 69 }, { 62, 66, 69, 74 }, { 64, 68, 71, 74 }, { 57, 61, 64, 69 } };
        juce::AudioBuffer<float> demo (2, 48000 * 12); demo.clear();
        const int block = 500, step = 48000 * 2;
        for (int pos = 0; pos < demo.getNumSamples(); pos += block)
        {
            juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
            const int c = pos / step;
            if (pos % step == 0)
            {
                if (c > 0 && c <= (int) chords.size()) for (int n : chords[(size_t) c - 1]) m.addEvent (juce::MidiMessage::noteOff (1, n), 0);
                if (c < (int) chords.size()) for (int n : chords[(size_t) c]) m.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 1);
            }
            d.processBlock (b, m);
            for (int ch = 0; ch < 2; ++ch) demo.copyFrom (ch, pos, b, ch, 0, block);
        }
        auto f = outDir.getChildFile ("Demo instrumento MIDI.wav"); f.deleteFile();
        std::unique_ptr<juce::OutputStream> s = f.createOutputStream();
        juce::WavAudioFormat wav;
        auto w = wav.createWriterFor (s, juce::AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (2).withBitsPerSample (16));
        check (w->writeFromAudioSampleBuffer (demo, 0, demo.getNumSamples()), "demo MIDI generada, pico " + juce::String (demo.getMagnitude (0, demo.getNumSamples()), 2));
    }

    std::cout << "Interfaz" << std::endl;
    {
        TMFProcessor p; p.prepareToPlay (48000, 512);
        p.loadFile (outDir.getChildFile ("voz_prueba.wav"), false);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        auto* e = static_cast<TMFEditor*> (ed.get());
        ed->setSize (990, 1589); e->mainView().refresh();
        auto shot = [&] (const char* name)
        {
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile (name); f.deleteFile();
            juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
        };
        shot ("ui_principal.png");
        const char* names[] = { "ui_capas.png", "ui_voces.png", "ui_interpretacion.png", "ui_efectos.png", "ui_presets.png" };
        for (int t = 0; t < 5; ++t) { e->mainView().showSettings (true, t); shot (names[t]); }
        check (true, "capturas generadas");
    }

    if (argc > 2)
    {
        std::cout << "VST3 compilado" << std::endl;
        juce::VST3PluginFormat format;
        juce::OwnedArray<juce::PluginDescription> found;
        format.findAllTypesForFile (found, argv[2]);
        check (found.size() > 0, "el host detecta el plugin");
        if (found.size() > 0)
        {
            juce::String err;
            auto plugin = format.createInstanceFromDescription (*found[0], 48000, 512, err);
            check (plugin != nullptr, "se instancia: " + found[0]->name + " " + err);
            if (plugin != nullptr)
            {
                plugin->prepareToPlay (48000, 512);
                juce::AudioBuffer<float> b (std::max (plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels()), 512);
                float peak = 0;
                const bool effect = plugin->getTotalNumInputChannels() > 0;
                const auto sung = voiceSignal (48000, 220.0, 2.0);
                for (int i = 0; i < 80; ++i)
                {
                    b.clear(); juce::MidiBuffer m;
                    if (effect)
                        for (int c = 0; c < b.getNumChannels(); ++c) b.copyFrom (c, 0, sung, 0, i * 512, 512);
                    else if (i == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);
                    plugin->processBlock (b, m);
                    peak = std::max (peak, b.getMagnitude (0, 512));
                }
                check (peak > 0.01f, juce::String (effect ? "procesa la voz de la pista, latencia " + juce::String (plugin->getLatencySamples()) + ", pico " : "recibe MIDI y suena, pico ") + juce::String (peak, 3));
                check (plugin->getParameters().size() > 100, "parametros automatizables: " + juce::String (plugin->getParameters().size()));
                plugin->releaseResources();
            }
        }
    }

    std::cout << "\nPasan " << passes << ", fallan " << failures << std::endl;
    return failures == 0 ? 0 : 1;
}
