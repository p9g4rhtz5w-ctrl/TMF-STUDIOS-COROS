#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace tmf
{
namespace col
{
    const juce::Colour teal (0xff009a90), tealDark (0xff007870), cyan (0xff1ef0f5), black (0xff0a1214),
                       button (0xff202a2d), red (0xfff20505), redDark (0xff6e0303), yellow (0xffffe566);
}
inline juce::Font uiFont (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}
inline juce::String utf (const char* s) { return juce::String::fromUTF8 (s); }

// Botones negros con relieve; rojos brillantes cuando estan seleccionados
class Theme : public juce::LookAndFeel_V4
{
public:
    Theme()
    {
        setColour (juce::PopupMenu::backgroundColourId, col::button);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::red);
        setColour (juce::ComboBox::backgroundColourId, col::button);
        setColour (juce::ComboBox::outlineColourId, col::black);
        setColour (juce::Slider::thumbColourId, juce::Colours::white);
        setColour (juce::Slider::trackColourId, col::cyan);
        setColour (juce::Slider::backgroundColourId, col::black);
        setColour (juce::Slider::textBoxOutlineColourId, col::black);
        setColour (juce::Slider::textBoxBackgroundColourId, col::button);
        setColour (juce::ToggleButton::tickColourId, col::cyan);
        setColour (juce::AlertWindow::backgroundColourId, col::button);
        setColour (juce::ListBox::backgroundColourId, col::black);
    }

    static void panel (juce::Graphics& g, juce::Rectangle<float> r, bool red, bool down)
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (r.translated (0, 3), 11.0f);
        g.setColour (col::black);
        g.fillRoundedRectangle (r, 11.0f);
        auto in = r.reduced (4.0f);
        if (red)
        {
            juce::ColourGradient grad (col::red, in.getCentreX(), in.getCentreY(), col::redDark, in.getX(), in.getY(), true);
            grad.addColour (0.55, col::red.darker (0.1f));
            g.setGradientFill (grad);
        }
        else
            g.setGradientFill ({ down ? col::black : col::button.brighter (0.15f), 0, in.getY(),
                                 col::button.darker (0.35f), 0, in.getBottom(), false });
        g.fillRoundedRectangle (in, 7.0f);
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.drawLine (in.getX() + 6, in.getY() + 1, in.getRight() - 6, in.getY() + 1, 1.5f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.0f, 2.0f);
        panel (g, r, b.getToggleState() || (bool) b.getProperties()["red"], down);
        if (over) { g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (r.reduced (4), 7); }
    }
    juce::Font getTextButtonFont (juce::TextButton& b, int h) override
    {
        const float size = (float) b.getProperties().getWithDefault ("font", 0.0f);
        return uiFont (size > 0 ? size : juce::jmin (30.0f, h * 0.5f));
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont (24.0f); }
    juce::Font getPopupMenuFont() override { return uiFont (20.0f); }
};
}
