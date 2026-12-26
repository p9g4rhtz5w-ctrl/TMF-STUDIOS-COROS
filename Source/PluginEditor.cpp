#include "PluginEditor.h"
#include <BinaryData.h>

namespace tmf
{
namespace
{
const juce::Rectangle<int> kWave (110, 180, 846, 128);
const char* const kChordInfo[] = {
    "G\xc3\xb3spel: un\xc3\xadsono, 3\xc2\xaa y 5\xc2\xaa arriba y 4\xc2\xaa abajo, dentro de la escala.",
    "Pop: un\xc3\xadsono y 3\xc2\xaa arriba.",
    "\xc3\x89pico: un\xc3\xadsono, 5\xc2\xaa arriba y octavas arriba y abajo.",
    "Latino: un\xc3\xadsono, 3\xc2\xaa arriba y 6\xc2\xaa abajo.",
    "Urbano: un\xc3\xadsono, 3\xc2\xaa arriba y octava abajo.",
        "Un\xc3\xadsono: todos cantan la melod\xc3\xad" "a.",
    "Manual: un\xc3\xadsono m\xc3\xa1s los intervalos que actives." };

// Iconos dibujados sobre los botones
void drawIcon (juce::Graphics& g, juce::Rectangle<float> r, int type, bool active)
{
    g.setColour (active ? col::yellow : juce::Colours::white);
    const auto c = r.getCentre();
    juce::Path p;
    if (type == 0) { p.addTriangle (c.x - 9, c.y - 13, c.x - 9, c.y + 13, c.x + 14, c.y); g.fillPath (p); }
    if (type == 1) { g.fillRect (c.x - 11, c.y - 11, 8.0f, 22.0f); g.fillRect (c.x + 3, c.y - 11, 8.0f, 22.0f); }
    if (type == 2) { const float h[] = { 8, 18, 28, 14, 22, 10 };
                     for (int i = 0; i < 6; ++i) g.fillRoundedRectangle (c.x - 16 + i * 6.0f, c.y - h[i] / 2, 3.5f, h[i], 1.5f); }
    if (type == 3 || type == 4) { const float d = type == 3 ? -1.0f : 1.0f;
                     p.startNewSubPath (c.x - 6 * d, c.y - 15); p.lineTo (c.x + 8 * d, c.y); p.lineTo (c.x - 6 * d, c.y + 15);
                     g.strokePath (p, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
}

class Overlay : public juce::Component   // dibuja iconos encima de un boton sin capturar el raton
{
public:
    Overlay (std::function<void (juce::Graphics&, juce::Rectangle<float>)> f) : draw (std::move (f)) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override { draw (g, getLocalBounds().toFloat()); }
    std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw;
};
}

MainView::MainView (TMFProcessor& p) : proc (p)
{
    title = juce::ImageCache::getFromMemory (BinaryData::titulo_png, BinaryData::titulo_pngSize);
    signature = juce::ImageCache::getFromMemory (BinaryData::firma_png, BinaryData::firma_pngSize);
    setSize (kWidth, kHeight);

    auto place = [this] (juce::TextButton& b, int x, int y, int w, int h, float font)
    { b.setBounds (x, y, w, h); b.getProperties().set ("font", font); addAndMakeVisible (b); };

    place (reset, 24, 32, 206, 80, 38);
    place (play, 32, 180, 66, 62, 0);      place (listen, 32, 250, 66, 60, 0);
    place (remove, 906, 184, 46, 42, 28);
    place (examine, 354, 510, 282, 70, 31);
    place (chordPrev, 346, 706, 96, 100, 0); place (chordName, 458, 706, 400, 100, 36); place (chordNext, 872, 706, 96, 100, 0);
    place (micPrev, 346, 820, 96, 100, 0);   place (micName, 458, 820, 400, 100, 36);   place (micNext, 872, 820, 96, 100, 0);
    place (info, 790, 732, 48, 48, 30);
    place (octUp, 344, 954, 310, 82, 30);    place (octDown, 668, 954, 302, 82, 30);
    place (keyButton, 344, 1046, 264, 102, 34); place (scaleButton, 620, 1046, 350, 102, 34);
    place (thirdUp, 620, 1160, 170, 80, 30); place (thirdDown, 802, 1160, 168, 80, 30);
    place (fifthUp, 620, 1248, 170, 80, 30); place (fifthDown, 802, 1248, 168, 80, 30);
    place (create, 584, 1388, 386, 144, 46);

    stereoSwitch.setBounds (342, 1432, 114, 68);
    stereoSwitch.setAlpha (0.0f);                  // el interruptor se dibuja en paint()
    addAndMakeVisible (stereoSwitch);
    addAndMakeVisible (gear);
    gear.setBounds (902, 34, 62, 62);
    gear.setAlpha (0.0f);

    for (auto* b : { &chordName, &micName, &keyButton, &scaleButton }) b->getProperties().set ("red", true);

    auto toggle = [this] (juce::TextButton& b, const char* id)
    {
        b.setClickingTogglesState (true);
        links.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, b));
    };
    toggle (octUp, "octUp"); toggle (octDown, "octDown");
    toggle (thirdUp, "thirdUp"); toggle (thirdDown, "thirdDown");
    toggle (fifthUp, "fifthUp"); toggle (fifthDown, "fifthDown");
    toggle (stereoSwitch, "mono");

    auto icon = [this] (juce::Button& b, int type)
    {
        auto* o = new Overlay ([&b, type] (juce::Graphics& g, juce::Rectangle<float> r)
        { drawIcon (g, r, type == 0 && b.getToggleState() ? 1 : type, type == 2 && b.getToggleState()); });
        o->setBounds (b.getLocalBounds()); b.addAndMakeVisible (o);
    };
    icon (play, 0); icon (listen, 2);
    icon (chordPrev, 3); icon (chordNext, 4); icon (micPrev, 3); icon (micNext, 4);

    reset.onClick = [this] { proc.resetAll(); };
    gear.onClick = [this] { showSettings (true); };
    play.onClick = [this] { proc.setPlaying (! proc.isPlaying()); };
    listen.setTooltip (utf ("Escuchar solo la voz principal"));
    listen.onClick = [this] { proc.soloDry = ! proc.soloDry.load(); refresh(); };
    remove.setButtonText ({});
    remove.setAlpha (0.0f);                       // la X se dibuja en paint()
    remove.onClick = [this] { proc.clearFile(); };
    examine.onClick = [this] { browse(); };
    chordPrev.onClick = [this] { step ("chord", -1); };  chordNext.onClick = [this] { step ("chord", 1); };
    micPrev.onClick = [this] { step ("mic", -1); };      micNext.onClick = [this] { step ("mic", 1); };
    chordName.onClick = [this] { popup ("chord", chordName); };
    micName.onClick = [this] { popup ("mic", micName); };
    keyButton.onClick = [this] { popup ("key", keyButton); };
    scaleButton.onClick = [this] { popup ("scale", scaleButton); };
    info.setAlpha (0.0f);
    info.onClick = [this] { proc.setStatus (utf (kChordInfo[value ("chord")])); refresh(); };
    create.onClick = [this] { proc.createVoicesAsync(); };
    refresh();
}

int MainView::value (const char* id) const { return (int) std::lround (proc.apvts.getRawParameterValue (id)->load()); }

void MainView::setValue (const juce::String& id, float v)
{
    auto* p = proc.apvts.getParameter (id);
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (v));
    p->endChangeGesture();
    refresh();
}

void MainView::step (const char* id, int delta)
{
    auto* p = static_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id));
    const int n = p->choices.size();
    setValue (id, (float) ((value (id) + delta + n) % n));
}

void MainView::popup (const char* id, juce::Component& target)
{
    auto* p = static_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id));
    juce::PopupMenu menu;
    for (int i = 0; i < p->choices.size(); ++i) menu.addItem (i + 1, p->choices[i], true, i == value (id));
    const juce::String name (id);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target).withParentComponent (this),
                        [safe = juce::Component::SafePointer<MainView> (this), name] (int r) { if (safe != nullptr && r > 0) safe->setValue (name, (float) (r - 1)); });
}

void MainView::browse()
{
    chooser = std::make_unique<juce::FileChooser> ("Importar voz principal", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) proc.loadFileAsync (fc.getResult()); });
}

void MainView::mouseDown (const juce::MouseEvent& e)
{
    if (kWave.contains (e.getPosition()) && proc.getClip() == nullptr) browse();
}

bool MainView::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() > 0 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3");
}

void MainView::filesDropped (const juce::StringArray& files, int, int)
{
    dragging = false;
    if (isInterestedInFileDrag (files)) proc.loadFileAsync (juce::File (files[0]));
    repaint();
}

void MainView::showSettings (bool show, int tab)
{
    if (! show)
    {
        if (settings != nullptr) settings->setVisible (false);
        return;
    }
    if (settings == nullptr)
    {
        settings = std::make_unique<SettingsPanel> (proc);
        settings->onClose = [this] { showSettings (false); };
        addChildComponent (*settings);
        settings->setBounds (8, 144, kWidth - 16, kHeight - 156);
    }
    settings->showTab (tab);
    settings->setVisible (true);
    settings->toFront (true);
}

void MainView::paintOverChildren (juce::Graphics& g)
{
    if (settings != nullptr && settings->isVisible()) return;
    g.setColour (col::yellow);
    g.drawEllipse (792, 733, 45, 45, 3.0f);
    g.setFont (uiFont (34.0f, true));
    g.drawText ("i", 792, 733, 45, 45, juce::Justification::centred);
    for (auto* b : { &keyButton, &scaleButton })
    {
        const auto font = uiFont (34.0f);
        const auto text = b->getButtonText();
        const float total = juce::GlyphArrangement::getStringWidth (font, text);
        const float before = juce::GlyphArrangement::getStringWidth (font, text.upToFirstOccurrenceOf (utf ("\xe2\x80\xa2"), false, false));
        const float x = b->getBounds().getCentreX() - total * 0.5f + before + juce::GlyphArrangement::getStringWidth (font, utf ("\xe2\x80\xa2")) * 0.5f;
        g.fillEllipse (x - 8.0f, b->getBounds().getCentreY() - 8.0f, 16.0f, 16.0f);
    }
}

void MainView::refresh()
{
    auto choice = [this] (const char* id) { return static_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))->getCurrentChoiceName(); };
    chordName.setButtonText (choice ("chord"));
    micName.setButtonText (choice ("mic"));
    const auto dot = utf ("  \xe2\x80\xa2  ");
    keyButton.setButtonText ("Tono" + dot + choice ("key"));
    scaleButton.setButtonText ("Escala" + dot + choice ("scale"));
    play.setToggleState (proc.isPlaying(), juce::dontSendNotification);
    listen.setToggleState (proc.soloDry.load(), juce::dontSendNotification);
    create.setEnabled (! proc.busy.load());
    remove.setVisible (proc.getClip() != nullptr);
    repaint();
}

void MainView::paint (juce::Graphics& g)
{
    // fondo y secciones
    g.fillAll (col::black);
    auto section = [&g] (int y0, int y1, juce::Colour top, juce::Colour bottom)
    {
        g.setGradientFill ({ top, 0, (float) y0, bottom, 0, (float) y1, false });
        g.fillRoundedRectangle (6.0f, (float) y0, 978.0f, (float) (y1 - y0), 6.0f);
    };
    section (6, 135, juce::Colour (0xff02a29b), juce::Colour (0xff008a86));
    section (146, 397, juce::Colour (0xff00847c), juce::Colour (0xff008c84));
    section (401, 681, juce::Colour (0xff009a90), juce::Colour (0xff009088));
    section (692, 932, juce::Colour (0xff009a90), juce::Colour (0xff009289));
    section (942, 1362, juce::Colour (0xff009a92), juce::Colour (0xff008f88));
    section (1372, 1562, juce::Colour (0xff009289), juce::Colour (0xff007f79));

    g.drawImage (title, juce::Rectangle<float> (312, 16, 366, 118));
    g.drawImage (signature, juce::Rectangle<float> (736, 40, 162, 102));

    // engranaje
    g.setColour (juce::Colours::white);
    g.drawEllipse (906, 38, 54, 54, 3.0f);
    juce::Path gearPath;
    gearPath.addStar ({ 933, 65 }, 8, 14.0f, 19.0f);
    g.fillPath (gearPath);
    g.setColour (col::tealDark); g.fillEllipse (926, 58, 14, 14);

    // forma de onda
    Theme::panel (g, kWave.toFloat(), true, false);
    const auto clip = proc.getClip();
    if (clip != nullptr)
    {
        g.setColour (col::yellow);
        const int n = (int) clip->peaks.size();
        float maxPeak = 0.01f;
        for (auto v : clip->peaks) maxPeak = std::max (maxPeak, v);
        for (float centre : { 214.0f, 278.0f })
            for (int i = 0; i < n; ++i)
            {
                const float x = 118.0f + i * 828.0f / n, h = 0.7f + 17.0f * clip->peaks[(size_t) i] / maxPeak;
                g.fillRect (x, centre - h, 0.8f, h * 2.0f);
            }
        if (proc.isPlaying())
        {
            g.setColour (juce::Colours::white);
            g.fillRect ((float) (118.0 + 828.0 * proc.playPosition()), 188.0f, 2.0f, 112.0f);
        }
    }
    else
    {
        g.setColour (col::yellow); g.setFont (uiFont (28.0f));
        g.drawText ("Sin voz cargada", kWave, juce::Justification::centred);
    }

    if (clip != nullptr)
    {
        g.setColour (juce::Colours::white);
        g.drawLine (917, 193, 940, 216, 4.5f);
        g.drawLine (940, 193, 917, 216, 4.5f);
    }

    // nombre de archivo, con icono de hoja de audio
    g.setColour (juce::Colours::white);
    juce::Path sheet;
    sheet.startNewSubPath (50, 326); sheet.lineTo (68, 326); sheet.lineTo (78, 336);
    sheet.lineTo (78, 362); sheet.lineTo (50, 362); sheet.closeSubPath();
    g.strokePath (sheet, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved));
    g.fillEllipse (56, 349, 8, 7); g.fillRect (62, 338, 3, 15); g.fillRect (62, 338, 10, 4);
    g.setFont (uiFont (38.0f));
    g.drawText (clip != nullptr ? clip->file.getFileName() : juce::String ("Voz principal"), 110, 320, 640, 48, juce::Justification::centredLeft);
    const float hz = proc.detectedHz.load();
    if (hz > 0)
    {
        const int midi = (int) std::lround (69 + 12 * std::log2 (hz / 440.0f));
        g.setColour (col::cyan); g.setFont (uiFont (26.0f));
        g.drawText ("Nota: " + keyNames()[((midi % 12) + 12) % 12] + juce::String (midi / 12 - 1), 760, 320, 196, 48, juce::Justification::centredRight);
    }

    // zona de arrastre
    juce::Path border, dashed;
    border.addRoundedRectangle (20.0f, 420.0f, 950.0f, 188.0f, 10.0f);
    const float dashes[] = { 17.0f, 11.0f };
    juce::PathStrokeType (4.0f).createDashedStroke (dashed, border, dashes, 2);
    if (dragging) { g.setColour (col::cyan.withAlpha (0.2f)); g.fillPath (border); }
    g.setColour (col::cyan); g.fillPath (dashed);
    g.setColour (juce::Colours::white); g.setFont (uiFont (33.0f));
    g.drawText (utf ("Suelta archivos aqu\xc3\xad"), 0, 455, kWidth, 44, juce::Justification::centred);

    const auto status = proc.takeStatus();
    if (status.isNotEmpty())
    {
        g.setColour (col::yellow); g.setFont (uiFont (23.0f));
        g.drawFittedText (status, 28, 615, 934, 62, juce::Justification::centred, 2);
    }

    // etiquetas con sus lineas
    g.setFont (uiFont (38.0f));
    auto label = [&g] (const juce::String& text, int y, int lineFrom)
    {
        g.setColour (juce::Colours::white);
        g.drawText (text, 18, y - 24, 320, 48, juce::Justification::centredLeft);
        if (lineFrom > 0) { g.setColour (col::cyan.withAlpha (0.7f)); g.fillRect (lineFrom, y, 334 - lineFrom, 2); }
    };
    label ("Modelo de Acordes", 754, 316);
    label (utf ("Micr\xc3\xb3" "fono"), 868, 196);
    label (utf ("A\xc3\xb1" "adir Octavas"), 996, 256);
    label (utf ("A\xc3\xb1" "adir Armon\xc3\xad" "as"), 1095, 280);
    g.setColour (juce::Colours::white);
    g.drawText ("Tercera", 400, 1176, 206, 48, juce::Justification::centredRight);
    g.drawText ("Quintas", 400, 1264, 206, 48, juce::Justification::centredRight);
    g.drawText ("Generar Coros", 18, 1396, 320, 48, juce::Justification::centredLeft);

    // selector stereo / mono
    const bool mono = value ("mono") != 0;
    g.setFont (uiFont (30.0f, true)); g.setColour (col::cyan);
    g.drawText ("STEREO", 200, 1446, 136, 40, juce::Justification::centredRight);
    g.drawText ("MONO", 466, 1446, 110, 40, juce::Justification::centredLeft);
    g.setColour (col::black); g.fillRoundedRectangle (346, 1435, 108, 62, 31);
    const float knob = mono ? 394.0f : 350.0f;
    g.setColour (juce::Colours::white); g.fillEllipse (knob, 1439, 54, 54);
    g.setColour (col::tealDark); g.fillRoundedRectangle (knob + 24, 1454, 6, 24, 3);
}

TMFEditor::TMFEditor (TMFProcessor& p) : AudioProcessorEditor (p), view (p)
{
    setLookAndFeel (&theme);
    addAndMakeVisible (view);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) MainView::kWidth / MainView::kHeight);
    setResizeLimits (396, 636, 990, 1589);
    setSize (495, 795);
    startTimerHz (20);
}

TMFEditor::~TMFEditor() { stopTimer(); setLookAndFeel (nullptr); }

void TMFEditor::resized()
{
    view.setTransform (juce::AffineTransform::scale ((float) getWidth() / MainView::kWidth));
}
}
