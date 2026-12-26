#pragma once
#include "PluginProcessor.h"
#include "UI/SettingsPanel.h"

namespace tmf
{
// Pantalla principal. Se dibuja en las coordenadas de la imagen de referencia (990 x 1589) y se escala.
class MainView : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    static constexpr int kWidth = 990, kHeight = 1589;
    explicit MainView (TMFProcessor&);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();
    void showSettings (bool, int tab = 0);

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragging = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override            { dragging = false; repaint(); }

private:
    void setValue (const juce::String& id, float value);
    int value (const char* id) const;
    void step (const char* id, int delta);
    void popup (const char* id, juce::Component& target);
    void browse();

    TMFProcessor& proc;
    juce::Image title, signature;
    juce::TextButton reset { "Reiniciar" }, gear, play, listen, remove, examine { "Examinar archivos" },
                     chordPrev, chordNext, micPrev, micNext, chordName, micName, info,
                     octUp { "Octava Arriba" }, octDown { "Octava Abajo" }, keyButton, scaleButton,
                     thirdUp { "Arriba" }, thirdDown { "Abajo" }, fifthUp { "Arriba" }, fifthDown { "Abajo" },
                     stereoSwitch, create { "Crear Voces" };
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> links;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<SettingsPanel> settings;
    juce::String lastStatus;
    bool dragging = false;
};

class TMFEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TMFEditor (TMFProcessor&);
    ~TMFEditor() override;
    void resized() override;
    MainView& mainView() { return view; }

private:
    void timerCallback() override { view.refresh(); }
    Theme theme;
    MainView view;
    juce::TooltipWindow tooltips { this };
};
}
