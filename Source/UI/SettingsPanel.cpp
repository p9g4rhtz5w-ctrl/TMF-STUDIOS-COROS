#include "SettingsPanel.h"

namespace tmf
{
namespace
{
using Apvts = juce::AudioProcessorValueTreeState;

// Etiqueta + control adecuado al tipo de parametro
class Control : public juce::Component
{
public:
    Control (Apvts& s, const juce::String& id, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (uiFont (21.0f));
        addAndMakeVisible (label);
        auto* p = s.getParameter (id);
        jassert (p != nullptr);
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p))
        {
            combo.addItemList (choice->choices, 1);
            addAndMakeVisible (combo);
            comboLink = std::make_unique<Apvts::ComboBoxAttachment> (s, id, combo);
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr)
        {
            toggle.setClickingTogglesState (true);
            toggle.getProperties().set ("font", 20.0f);
            toggle.onStateChange = [this] { toggle.setButtonText (toggle.getToggleState() ? "ON" : "OFF"); };
            toggle.setButtonText ("OFF");
            addAndMakeVisible (toggle);
            buttonLink = std::make_unique<Apvts::ButtonAttachment> (s, id, toggle);
        }
        else
        {
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 88, 34);
            addAndMakeVisible (slider);
            sliderLink = std::make_unique<Apvts::SliderAttachment> (s, id, slider);
        }
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (4, 3);
        label.setBounds (r.removeFromLeft (juce::jmin (190, r.getWidth() * 2 / 5)));
        slider.setBounds (r); combo.setBounds (r.reduced (0, 3)); toggle.setBounds (r.removeFromLeft (90));
    }
private:
    juce::Label label;
    juce::Slider slider; juce::ComboBox combo; juce::TextButton toggle;
    std::unique_ptr<Apvts::SliderAttachment> sliderLink;
    std::unique_ptr<Apvts::ComboBoxAttachment> comboLink;
    std::unique_ptr<Apvts::ButtonAttachment> buttonLink;
};

class EnvelopeGraph : public juce::Component, private juce::Timer
{
public:
    explicit EnvelopeGraph (Apvts& s) : state (s) { startTimerHz (15); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (6);
        g.setColour (col::black); g.fillRoundedRectangle (r, 10);
        r = r.reduced (14);
        auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
        const float a = v ("attack"), d = v ("decay"), s = v ("sustain"), rel = v ("release");
        const float total = a + d + rel + 1.0f, sx = r.getWidth() / total;
        const float ys = r.getBottom() - s * r.getHeight();
        juce::Path p;
        p.startNewSubPath (r.getX(), r.getBottom());
        p.lineTo (r.getX() + a * sx, r.getY());
        p.lineTo (r.getX() + (a + d) * sx, ys);
        p.lineTo (r.getX() + (a + d + 1.0f) * sx, ys);
        p.lineTo (r.getRight(), r.getBottom());
        g.setColour (col::red); g.strokePath (p, juce::PathStrokeType (4.0f));
    }
private:
    void timerCallback() override { repaint(); }
    Apvts& state;
};

// Pagina con encabezados y controles en una o dos columnas, desplazable
class Page : public juce::Component
{
public:
    void header (const juce::String& text)
    {
        auto* l = new juce::Label ({}, text);
        l->setFont (uiFont (25.0f, true));
        l->setColour (juce::Label::textColourId, col::yellow);
        add (l, 46, true);
    }
    void add (juce::Component* c, int height = 50, bool fullWidth = false)
    {
        items.add (c); heights.add (height); full.add (fullWidth); addAndMakeVisible (c);
    }
    int layout (int width)
    {
        int y = 8, column = 0, rowHeight = 0;
        for (int i = 0; i < items.size(); ++i)
        {
            if (full[i] && column == 1) { y += rowHeight; column = 0; }
            const int w = full[i] ? width - 16 : (width - 16) / 2;
            items[i]->setBounds (8 + column * w, y, w, heights[i]);
            rowHeight = heights[i];
            if (full[i] || column == 1) { y += rowHeight; column = 0; } else column = 1;
        }
        return y + (column == 1 ? rowHeight : 0) + 10;
    }
private:
    juce::OwnedArray<juce::Component> items;
    juce::Array<int> heights; juce::Array<bool> full;
};

class Scroller : public juce::Viewport
{
public:
    explicit Scroller (std::unique_ptr<Page> p) : page (std::move (p)) { setViewedComponent (page.get(), false); setScrollBarsShown (true, false); setScrollBarThickness (16); }
    void resized() override
    {
        juce::Viewport::resized();
        const int w = getWidth() - getScrollBarThickness();
        page->setSize (w, page->layout (w));
    }
private:
    std::unique_ptr<Page> page;
};

class PresetBrowser : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetBrowser (TMFProcessor& p) : proc (p)
    {
        category.addItem ("TODAS LAS CATEGORIAS", 1);
        category.addItemList (PresetManager::categories(), 2);
        category.setSelectedId (1, juce::dontSendNotification);
        category.onChange = [this] { refill(); };
        addAndMakeVisible (category);
        list.setModel (this); list.setRowHeight (44);
        addAndMakeVisible (list);
        for (auto* b : { &prev, &next, &save, &load, &remove, &reset, &exportWav })
        { b->getProperties().set ("font", 21.0f); addAndMakeVisible (b); }
        prev.onClick = [this] { proc.presets.next (-1); sync(); };
        next.onClick = [this] { proc.presets.next (1); sync(); };
        reset.onClick = [this] { proc.presets.resetToDefaults(); sync(); };
        save.onClick = [this] { askName(); };
        load.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Cargar preset", PresetManager::userFolder(), "*.tmfpreset");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
            {
                if (fc.getResult().existsAsFile() && ! proc.presets.loadFromFile (fc.getResult())) proc.setStatus ("Preset no valido");
                refill();
            });
        };
        remove.onClick = [this] { if (! proc.presets.removeCurrent()) message.setText ("Solo se pueden eliminar presets propios", juce::dontSendNotification); refill(); };
        exportWav.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Exportar coro", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                                             .getChildFile ("Coro.wav"), "*.wav");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& fc)
            {
                if (fc.getResult() == juce::File()) return;
                juce::String error;
                proc.renderChoir (fc.getResult().withFileExtension ("wav"), error);
                message.setText (error.isEmpty() ? "WAV exportado" : error, juce::dontSendNotification);
            });
        };
        message.setFont (uiFont (21.0f));
        addAndMakeVisible (message);
        refill();
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        category.setBounds (r.removeFromTop (48));
        auto bottom = r.removeFromBottom (170);
        list.setBounds (r.reduced (0, 10));
        auto a = bottom.removeFromTop (58), b = bottom.removeFromTop (58);
        const int wa = a.getWidth() / 4, wb = b.getWidth() / 3;
        for (auto* x : { &prev, &next, &save, &load }) x->setBounds (a.removeFromLeft (wa).reduced (4));
        for (auto* x : { &remove, &reset, &exportWav }) x->setBounds (b.removeFromLeft (wb).reduced (4));
        message.setBounds (bottom);
    }
    void visibilityChanged() override { if (isVisible()) refill(); }

private:
    void refill()
    {
        rows.clear();
        const auto& all = proc.presets.all();
        for (int i = 0; i < (int) all.size(); ++i)
            if (category.getSelectedId() <= 1 || all[(size_t) i].category == category.getText()) rows.add (i);
        list.updateContent();
        sync();
    }
    void sync()
    {
        list.selectRow (rows.indexOf (proc.presets.currentIndex()), false, true);
        message.setText ("Preset actual: " + proc.presets.currentName(), juce::dontSendNotification);
        list.repaint();
    }
    int getNumRows() override { return rows.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row >= rows.size()) return;
        const auto& p = proc.presets.all()[(size_t) rows[row]];
        if (selected) g.fillAll (col::red.darker (0.2f));
        g.setColour (juce::Colours::white); g.setFont (uiFont (23.0f));
        g.drawText (p.name, 14, 0, w - 320, h, juce::Justification::centredLeft);
        g.setColour (col::cyan); g.setFont (uiFont (17.0f));
        g.drawText (p.category + (p.file == juce::File() ? "" : "  (propio)"), w - 300, 0, 290, h, juce::Justification::centredRight);
    }
    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        if (row >= 0 && row < rows.size()) { proc.presets.apply (rows[row]); sync(); }
    }
    void askName()
    {
        alert = std::make_unique<juce::AlertWindow> ("Guardar preset", "Nombre del preset", juce::MessageBoxIconType::NoIcon, this);
        alert->addTextEditor ("name", "Mi coro");
        alert->addComboBox ("cat", PresetManager::categories(), utf ("Categor\xc3\xad" "a"));
        alert->addButton ("Guardar", 1);
        alert->addButton ("Cancelar", 0);
        addAndMakeVisible (*alert);
        alert->centreWithSize (alert->getWidth(), alert->getHeight());
        alert->enterModalState (true, juce::ModalCallbackFunction::create ([this] (int result)
        {
            if (result == 1 && ! proc.presets.save (alert->getTextEditorContents ("name"), alert->getComboBoxComponent ("cat")->getText()))
                proc.setStatus ("No se pudo guardar (nombre vacio o de fabrica)");
            alert.reset();
            refill();
        }), false);
    }

    TMFProcessor& proc;
    juce::ComboBox category;
    juce::ListBox list;
    juce::Array<int> rows;
    juce::TextButton prev { "< Anterior" }, next { "Siguiente >" }, save { "Guardar" }, load { "Cargar" },
                     remove { "Eliminar" }, reset { "Restablecer" }, exportWav { "Exportar WAV" };
    juce::Label message;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::AlertWindow> alert;
};
}

SettingsPanel::SettingsPanel (TMFProcessor& p)
{
    auto& s = p.apvts;
    auto page = [] { return std::make_unique<Page>(); };
    auto ctl = [&s] (Page& pg, const char* id, const char* text) { pg.add (new Control (s, id, utf (text))); };
    auto addTab = [this] (const juce::String& name, std::unique_ptr<Page> pg)
    { tabs.addTab (name, col::tealDark, new Scroller (std::move (pg)), true); };

    auto layers = page();
    ctl (*layers, "ensemble", "ENSEMBLE"); ctl (*layers, "choir", "Nivel del coro");
    ctl (*layers, "dry", "Voz principal"); ctl (*layers, "hostSync", "Sincronizar DAW");
    for (int l = 0; l < kNumLayers; ++l)
    {
        layers->header (kLayerNames[l]);
        const char* ids[] = { "on", "vol", "pan", "tune", "oct", "detune", "mix" };
        const char* names[] = { "Activa", "Volumen", "Panorama", "Afinaci\xc3\xb3n", "Octava", "Desafinaci\xc3\xb3n", "Mezcla" };
        for (int i = 0; i < 7; ++i) layers->add (new Control (s, layerId (l, ids[i]), utf (names[i])));
    }
    addTab ("CAPAS", std::move (layers));

    auto vox = page();
    vox->header ("VOCALES Y FORMANTES");
    ctl (*vox, "vowelA", "Vocal A"); ctl (*vox, "vowelB", "Vocal B");
    ctl (*vox, "vowelMorph", "Morphing A-B"); ctl (*vox, "formant", "Formantes");
    ctl (*vox, "vowelAmount", "Vocal en modo voz"); ctl (*vox, "breath", "Aire (MIDI)");
    vox->header ("ENVOLVENTE ADSR");
    ctl (*vox, "attack", "Attack"); ctl (*vox, "decay", "Decay");
    ctl (*vox, "sustain", "Sustain"); ctl (*vox, "release", "Release");
    vox->add (new EnvelopeGraph (s), 190, true);
    vox->header ("FILTROS");
    ctl (*vox, "hpOn", "High pass"); ctl (*vox, "hpFreq", "Frecuencia HP");
    ctl (*vox, "lpOn", "Low pass"); ctl (*vox, "cutoff", "Cutoff");
    ctl (*vox, "reso", "Resonance"); ctl (*vox, "air", "Air");
    ctl (*vox, "presence", "Presence");
    addTab ("VOCES", std::move (vox));

    auto mod = page();
    mod->header (utf ("MODULACI\xc3\x93N Y HUMANIZACI\xc3\x93N"));
    ctl (*mod, "vibRate", "Vibrato rate"); ctl (*mod, "vibDepth", "Vibrato depth");
    ctl (*mod, "humanize", "Humanize"); ctl (*mod, "drift", "Pitch drift");
    ctl (*mod, "volVar", "Volume variation"); ctl (*mod, "formantMod", "Formant mod");
    ctl (*mod, "lfoRate", "LFO rate"); ctl (*mod, "lfoDepth", "LFO depth");
    mod->header (utf ("INTERPRETACI\xc3\x93N (MIDI)"));
    ctl (*mod, "polyphony", "Polyphony"); ctl (*mod, "monoVoice", "Mono (1 nota)");
    ctl (*mod, "legato", "Legato"); ctl (*mod, "porta", "Portamento");
    ctl (*mod, "glide", "Glide"); ctl (*mod, "bendRange", "Rango bend");
    ctl (*mod, "bend", "Pitch bend"); ctl (*mod, "modWheel", "Mod wheel");
    auto* keys = new juce::MidiKeyboardComponent (p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard);
    keys->setKeyWidth (42.0f); keys->setLowestVisibleKey (48);
    mod->add (keys, 130, true);
    mod->header ("SALIDA");
    ctl (*mod, "pan", "Pan"); ctl (*mod, "width", "Stereo width");
    ctl (*mod, "master", "Master volume"); ctl (*mod, "limiter", "Limiter");
    ctl (*mod, "clipper", "Soft clipper");
    addTab (utf ("INTERPRETACI\xc3\x93N"), std::move (mod));

    auto fx = page();
    fx->header ("REVERB");
    ctl (*fx, "revOn", "Activa"); ctl (*fx, "revType", "Tipo"); ctl (*fx, "revSize", "Size");
    ctl (*fx, "revDecay", "Decay"); ctl (*fx, "revDamp", "Damping"); ctl (*fx, "revMix", "Mix");
    fx->header ("DELAY");
    ctl (*fx, "dlyOn", "Activo"); ctl (*fx, "dlySync", "Sync BPM"); ctl (*fx, "dlyTime", "Time (libre)");
    ctl (*fx, "dlyDiv", "Divisi\xc3\xb3n"); ctl (*fx, "dlyFb", "Feedback"); ctl (*fx, "dlyMix", "Mix");
    fx->header ("CHORUS / DIMENSION");
    ctl (*fx, "choOn", "Activo"); ctl (*fx, "choRate", "Rate"); ctl (*fx, "choDepth", "Depth");
    ctl (*fx, "choWidth", "Width"); ctl (*fx, "choMix", "Mix");
    fx->header ("SATURATION / WARMTH");
    ctl (*fx, "satOn", "Activa"); ctl (*fx, "satDrive", "Drive"); ctl (*fx, "satWarm", "Warmth"); ctl (*fx, "satOut", "Output");
    addTab ("EFECTOS", std::move (fx));

    tabs.addTab ("PRESETS", col::tealDark, new PresetBrowser (p), true);
    tabs.setTabBarDepth (56);
    addAndMakeVisible (tabs);
    close.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (close);
}

void SettingsPanel::paint (juce::Graphics& g) { g.fillAll (col::tealDark); }

void SettingsPanel::resized()
{
    auto r = getLocalBounds().reduced (8);
    close.setBounds (r.removeFromBottom (66).reduced (300, 4));
    tabs.setBounds (r);
}
}
