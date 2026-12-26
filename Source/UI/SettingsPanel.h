#pragma once
#include "Theme.h"
#include "../PluginProcessor.h"

namespace tmf
{
// Panel que abre el engranaje: todos los controles que no estan en la pantalla principal
class SettingsPanel : public juce::Component
{
public:
    explicit SettingsPanel (TMFProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void showTab (int index) { tabs.setCurrentTabIndex (index); }
    std::function<void()> onClose;

private:
    juce::TextButton close { "Volver" };
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
};
}
